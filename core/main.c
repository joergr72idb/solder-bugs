/* SOLDER BUGS - a small shooter for nine machines. Bugs fall onto the workbench; the soldering iron
 * at the bottom shoots drops of solder at them. A bug that gets through costs a life.
 *
 * Only the calls of retro_platform.h. Everything moves in character cells on a
 * field of 30 x 24, in the middle of wider screens.
 *
 *   row 0        score, bugs per level, lives
 *   rows 1-20    the bugs fall here
 *   rows 21, 22  the iron: tip and handle
 *   row 23       the workbench
 */
#include "retro_platform.h"
#include "scores.h"

#define WIDTH     30
#define LEFT      ((RP_COLS - WIDTH) / 2)
#define TIP_ROW   21
#define BENCH     23

#define STEP      (RP_HZ / 9)           /* clock counts per game step: about 10 steps a second */
#define BUGS      6
#define DROPS     2
#define PER_LEVEL 8                     /* so many bugs hit: one level up */

/* The pictures, 8 x 8 each: the bugs are three characters wide. Characters that no other text of the game
   uses, and that look a little like the picture where a machine cannot change them. */
struct shape { char code; unsigned char colour; unsigned char bits[8]; };
#define SHAPES 14
static const struct shape shapes[SHAPES] = {
    { '<', RP_GREEN, { 0x30, 0x0C, 0x03, 0xF3, 0x0F, 0xF3, 0x0C, 0x30 } },
    { '%', RP_GREEN, { 0x00, 0xFF, 0xFF, 0x3C, 0xFF, 0xFF, 0xFF, 0x00 } },
    { '>', RP_GREEN, { 0x0C, 0x30, 0xC0, 0xCF, 0xF0, 0xCF, 0x30, 0x0C } },
    { ')', RP_MAGENTA, { 0xC3, 0x30, 0x0F, 0xF3, 0x03, 0x0F, 0x30, 0xC3 } },
    { '#', RP_MAGENTA, { 0x00, 0xFF, 0xFF, 0x3C, 0xFF, 0xFF, 0xFF, 0x00 } },
    { '(', RP_MAGENTA, { 0xC3, 0x0C, 0xF0, 0xCF, 0xC0, 0xF0, 0x0C, 0xC3 } },
    { '[', RP_CYAN, { 0x00, 0x3F, 0xFF, 0xFF, 0x3F, 0x0F, 0x0C, 0x30 } },
    { '*', RP_CYAN, { 0xFF, 0xFF, 0x3C, 0xFF, 0x3C, 0xFF, 0x3C, 0x00 } },
    { ']', RP_CYAN, { 0x00, 0xFC, 0xFF, 0xFF, 0xFC, 0xF0, 0x30, 0x0C } },
    { '\'', RP_YELLOW, { 0x18, 0x18, 0x3C, 0x3C, 0x7E, 0x7E, 0x3C, 0x00 } },
    { '^', RP_RED, { 0x18, 0x18, 0x18, 0x18, 0x3C, 0x3C, 0x7E, 0x7E } },
    { '+', RP_CYAN, { 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00 } },
    { '&', RP_CYAN, { 0xFF, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0xFF, 0x3C } },
    { '=', RP_WHITE, { 0xFF, 0xFF, 0x00, 0xF3, 0xFF, 0x00, 0xCF, 0xFF } }
};

/* The sounds: note, length in 1/50 s, ... 0. RP_NOISE or a note: 60 is the C in the middle of a piano, one
   more is a semitone higher. */
static const unsigned char snd_start[] = { 60, 5, 64, 5, 67, 5, 72, 10, 0 };
static const unsigned char snd_shot[] = { 83, 2, 79, 1, 74, 1, 67, 1, 0 };
static const unsigned char snd_hit[] = { RP_NOISE, 4, 60, 2, 72, 3, 0 };
static const unsigned char snd_level[] = { 72, 4, 76, 4, 79, 4, 84, 8, 0 };
static const unsigned char snd_lost[] = { RP_NOISE, 8, 52, 7, 48, 7, 45, 12, 0 };
static const unsigned char snd_over[] = { 67, 12, 64, 12, 60, 12, 55, 6, 57, 6, 55, 24, 0 };

static const char *const looks[3] = { "<%>", ")#(", "[*]" };
static const unsigned char colours[3] = { RP_GREEN, RP_MAGENTA, RP_CYAN };
static const unsigned char fall_steps[8] = { 6, 5, 5, 4, 4, 3, 3, 2 };   /* steps per row, by level */

static unsigned char bug_row[BUGS], bug_col[BUGS], bug_look[BUGS];       /* row 0: no bug */
static unsigned char drop_row[DROPS], drop_col[DROPS];                   /* row 0: no drop */
static unsigned char iron, lives, level, hits;
static unsigned int score, best;                                         /* in tens */
static unsigned char stick_used;        /* a joystick was moved: from then on no keys (some machines
                                           type the joystick's moves as keys, too) */
static unsigned char move, fire, quit;  /* what the player wants in this step */
static unsigned int seed;
static unsigned int last;               /* the clock at the last step */

static const unsigned char *tune;       /* the sound's next note */
static unsigned char note;              /* the one that sounds; 0 = silence */
static unsigned int note_start, note_length, heard, rest;

static void sound(const unsigned char *s)       /* hear() plays it from now on */
{
    tune = s;
    note = RP_NOISE;                    /* not 0; it is over at once */
    note_length = rest = 0;
    note_start = rp_clock();
    heard = note_start - 1;
}

static void hear(void)                  /* the program calls this whenever it waits */
{
    unsigned int now = rp_clock();

    if (!note || now == heard)
        return;
    heard = now;
    if ((unsigned int)(now - note_start) >= note_length) {
        note_start = now;
        do {
            note = *tune;
            if (!note)
                break;
            rest += tune[1] * (unsigned int)RP_HZ;      /* 1/50 s to clock counts */
            note_length = rest / 50;
            rest %= 50;
            tune += 2;
        } while (!note_length);
    }
    rp_tone(note);
}

static unsigned char chance(unsigned int n)     /* 0 .. n-1; not a char: C68 (QL) then divides
                                                   by a word at an odd address */
{
    unsigned char i;

    for (i = 0; i < 5; ++i) {                           /* a 16-bit shift register */
        if (seed & 1)
            seed = (seed >> 1) ^ 0xB400;
        else
            seed >>= 1;
    }
    return (unsigned char)((seed & 0xFF) % n);
}

static void put(unsigned char row, unsigned char col, const char *s, unsigned char width)
{
    rp_text(row, LEFT + col, s, width);
}

static void number(unsigned char row, unsigned char col, unsigned int n)   /* 4 digits, then "0" */
{
    static char d[6] = "00000";
    unsigned char i = 4;

    while (i) {
        d[--i] = '0' + n % 10;
        n /= 10;
    }
    put(row, col, d, 5);
}

static void status(void)
{
    static char d[2] = "0";

    rp_colour(RP_WHITE);
    number(0, 6, score);
    d[0] = '1' + level;
    put(0, 20, d, 1);
    d[0] = '0' + lives;
    put(0, 29, d, 1);
}

static void show_iron(void)             /* one blank on each side wipes the old place */
{
    static char tip[] = "  ^  ", grip[] = " +&+ ";
    unsigned char from = iron ? 0 : 1, width = 5 - from;

    if (iron == WIDTH - 3)
        --width;
    rp_colour(RP_RED);                  /* hot */
    put(TIP_ROW, iron + from - 1, tip + from, width);
    rp_colour(RP_CYAN);
    put(TIP_ROW + 1, iron + from - 1, grip + from, width);
}

/* What the player wants in the next step. step = 0: called in every frame of the waiting time, so that a tap
   between two steps is not lost; only a new press counts there, so that one tap is not two moves. */
static void read_player(unsigned char step)
{
    static unsigned char old_stick, old_fire;
    unsigned char k, s = old_stick, f = rp_fire();

    if (step || !note)                  /* Apple II: the stick takes too long next to a sound */
        s = rp_stick();
    if (s || f)
        stick_used = 1;
    if (f && (step || !old_fire))
        fire = 1;
    if ((s == RP_KEY_LEFT || s == RP_KEY_RIGHT) && (step || s != old_stick))
        move = s;
    old_stick = s;
    old_fire = f;
    while ((k = rp_key()) != RP_KEY_NONE) {
        if (k == RP_KEY_ESC)
            quit = 1;
        if (stick_used)
            continue;
        if (k == RP_KEY_LEFT || k == 'A')
            move = RP_KEY_LEFT;
        else if (k == RP_KEY_RIGHT || k == 'D')
            move = RP_KEY_RIGHT;
        else if (k == ' ')
            fire = 1;
    }
}

static void next_step(void)             /* waits until the next step is due */
{
    static unsigned int seen;

    while ((unsigned int)(rp_clock() - last) < STEP) {
        hear();
        if (rp_clock() != seen) {
            seen = rp_clock();
            read_player(0);
        }
    }
    last += STEP;
    if ((unsigned int)(rp_clock() - last) >= 2 * STEP)
        last = rp_clock();              /* too slow, or somebody paused: don't race to catch up */
}

static void pause(unsigned char steps)
{
    last = rp_clock();
    while (steps--)
        next_step();
    move = fire = 0;                    /* pressed too early */
}

static void wait_start(void)            /* fire, SPACE or RETURN; ESC quits */
{
    unsigned char k;

    while (rp_fire())
        hear();
    while (rp_key() != RP_KEY_NONE)
        ;
    for (;;) {
        hear();
        seed += rp_clock() + 1;
        k = rp_key();
        if (k == RP_KEY_ESC)
            quit = 1;
        if (quit || k == ' ' || k == RP_KEY_ENTER || rp_fire())
            break;
    }
    if (!seed)
        seed = 1;
}

static void show_bug(unsigned char i)
{
    rp_colour(colours[bug_look[i]]);
    put(bug_row[i], bug_col[i], looks[bug_look[i]], 3);
}

static void new_bug(void)
{
    unsigned char i;

    for (i = 0; i < BUGS; ++i)
        if (!bug_row[i]) {
            bug_row[i] = 1;
            bug_col[i] = chance(WIDTH - 2);
            bug_look[i] = chance(3);
            show_bug(i);
            return;
        }
}

static void remove_bug(unsigned char i)
{
    put(bug_row[i], bug_col[i], "", 3);
    bug_row[i] = 0;
}

static void lose_life(void)
{
    unsigned char i;

    rp_colour(RP_RED);
    put(BENCH, 0, "!!!! A BUG IN THE WORKS ! !!!!", WIDTH);
    --lives;
    sound(snd_lost);
    status();
    pause(8);
    for (i = 0; i < BUGS; ++i)
        if (bug_row[i])
            remove_bug(i);
    rp_colour(RP_WHITE);
    put(BENCH, 0, "==============================", WIDTH);
    show_iron();
}

static unsigned char hit(unsigned char d)       /* does drop d touch a bug? */
{
    unsigned char i;

    for (i = 0; i < BUGS; ++i)
        if (bug_row[i] == drop_row[d] && (unsigned char)(drop_col[d] - bug_col[i]) < 3) {
            remove_bug(i);
            drop_row[d] = 0;
            ++score;
            sound(snd_hit);
            if (++hits == PER_LEVEL) {
                hits = 0;
                if (level < 7) {
                    ++level;
                    sound(snd_level);
                }
            }
            status();
            return 1;
        }
    return 0;
}

static void move_drops(void)            /* two rows a step, and no bug is jumped over */
{
    unsigned char d, n;

    for (d = 0; d < DROPS; ++d) {
        if (!drop_row[d])
            continue;
        if (drop_row[d] != TIP_ROW)
            put(drop_row[d], drop_col[d], "", 1);
        for (n = 0; n < 2 && drop_row[d]; ++n) {
            --drop_row[d];
            if (drop_row[d] && hit(d))
                break;
        }
        if (drop_row[d]) {
            rp_colour(RP_YELLOW);
            put(drop_row[d], drop_col[d], "'", 1);
        }
    }
}

static void move_bugs(void)
{
    unsigned char i, d;

    for (i = 0; i < BUGS; ++i) {
        if (!bug_row[i])
            continue;
        put(bug_row[i], bug_col[i], "", 3);
        if (++bug_row[i] == TIP_ROW) {
            bug_row[i] = 0;
            lose_life();
            return;
        }
        show_bug(i);
        for (d = 0; d < DROPS; ++d)
            if (drop_row[d] == bug_row[i] && hit(d))
                break;
    }
}

static void play(void)
{
    unsigned char i, fall = 0, rows = 0, cool = 0;

    for (i = 0; i < BUGS; ++i)
        bug_row[i] = 0;
    for (i = 0; i < DROPS; ++i)
        drop_row[i] = 0;
    score = 0;
    lives = 3;
    level = hits = 0;
    iron = WIDTH / 2 - 1;
    rp_clear();
    rp_colour(RP_WHITE);
    put(0, 0, "SCORE         LEVEL    LIVES", 28);
    put(BENCH, 0, "==============================", WIDTH);
    status();
    show_iron();
    new_bug();
    sound(snd_start);
    move = fire = 0;
    last = rp_clock();
    while (lives && !quit) {
        next_step();
        read_player(1);
        if (move == RP_KEY_LEFT && iron) {
            --iron;
            show_iron();
        } else if (move == RP_KEY_RIGHT && iron < WIDTH - 3) {
            ++iron;
            show_iron();
        }
        move_drops();
        if (cool)
            --cool;
        if (fire && !cool)
            for (i = 0; i < DROPS; ++i)
                if (!drop_row[i]) {
                    drop_row[i] = TIP_ROW;
                    drop_col[i] = iron + 1;
                    cool = 3;
                    if (!note)          /* a hit is worth more */
                        sound(snd_shot);
                    break;
                }
        move = fire = 0;
        if (++fall >= fall_steps[level]) {
            fall = 0;
            move_bugs();
            if (++rows >= 4) {          /* a new bug every four rows */
                rows = 0;
                new_bug();
            }
        }
    }
}

int main(void)
{
    unsigned char i;

    rp_init();
    for (i = 0; i < SHAPES; ++i) {
        rp_colour(shapes[i].colour);
        rp_shape(shapes[i].code, shapes[i].bits);
    }
    rp_clear();
    rp_colour(RP_RED);
    put(2, 9, "SOLDER BUGS", 11);
    rp_colour(RP_WHITE);
    put(5, 3, "BUGS FALL ON YOUR WORKBENCH.", 28);
    put(6, 3, "SHOOT THEM WITH HOT SOLDER!", 27);
    for (i = 0; i < 3; ++i) {
        rp_colour(colours[i]);
        put(9 + i, 8 + 5 * i, looks[i], 3);
    }
    rp_colour(RP_YELLOW);
    put(13, 14, "'", 1);
    rp_colour(RP_RED);
    put(14, 13, " ^ ", 3);
    rp_colour(RP_CYAN);
    put(15, 13, "+&+", 3);
    rp_colour(RP_WHITE);
    put(17, 3, "JOYSTICK, OR LEFT AND RIGHT", 27);
    put(18, 3, "OR A AND D, AND SPACE", 21);
    put(21, 3, "FIRE OR SPACE STARTS", 20);
    for (;;) {
        wait_start();
        if (quit)
            break;
        play();
        if (!quit)
            sound(snd_over);
        if (score > best)
            best = score;
        put(9, 8, "              ", 14);
        rp_colour(RP_RED);
        put(10, 8, "  GAME  OVER  ", 14);
        rp_colour(RP_WHITE);
        put(11, 8, "              ", 14);
        put(12, 8, " BEST ", 14);
        number(12, 15, best);
        put(13, 8, "              ", 14);
        if (quit)
            break;
        pause(10);                      /* a held fire button must not start the next game */
        if (online && score) {
            while (note)                /* the tune first: the network takes all the time */
                hear();
            online_scores(score);
            rp_colour(RP_WHITE);
            pause(10);                  /* the last press again */
        }
        put(BENCH, 0, "FIRE OR SPACE: AGAIN  ESC: END", WIDTH);
    }
    rp_tone(0);
    rp_exit();
    return 0;
}
