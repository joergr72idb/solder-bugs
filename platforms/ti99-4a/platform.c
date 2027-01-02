/* The TI-99/4A's machine layer: the rp_ calls of retro_platform.h. The screen is the video chip's Graphics I,
 * the 32 columns that TI BASIC uses too. There every character has one picture, and eight characters that follow
 * each other share one colour. So the characters 32-127 stay the ordinary ones, white, and 128-255 are lent out:
 * the first time a character is shown in another colour, or as a picture of rp_shape, it gets one of these codes,
 * in a group of eight with that colour. 128 different ones fit on the screen at a time; when more are wanted, the
 * ones that are no longer on the screen are taken back.
 *
 * Video memory: names >0000, sprites >0300 (none), colours >0380, pictures >0800.
 *
 * The console's interrupt routine runs 50 or 60 times a second and calls rp_tick. It also reads the video chip's
 * status, which spoils an address being set just then: vaddr() keeps it out for those two bytes. */
#include <string.h>
#include <vdp.h>
#include <kscan.h>
#include <sound.h>
#include "retro_platform.h"

#define V_NAMES    0x0000
#define V_SPRITES  0x0300
#define V_COLOURS  0x0380
#define V_PICTURES 0x0800

#define SHAPED     96                   /* characters 32-127 */
#define LENT       128                  /* codes 128-255, in 16 groups */
#define WHITE_ON_BLACK 0xF1
#define NO_GROUP   255
#define FRAME_LIMIT 870                 /* frame_length(): 795 on an NTSC console, 953 on a PAL one */

static unsigned char crow, ccol;        /* rp_print's cursor */
static unsigned char colour;            /* rp_colour's */
static unsigned char line[RP_COLS], in_line;    /* characters on their way to the screen */
static const unsigned char *shape[SHAPED];      /* the pictures of rp_shape */
static unsigned char code_of[6][SHAPED];        /* the code of a character in a colour, 0 = none yet */
static unsigned char lent[LENT];        /* which character has the code, 0 = free */
static unsigned char group[LENT / 8];   /* the colour of the eight, or NO_GROUP */
static unsigned char collected;         /* in this rp_text already */

/* ---- video memory ---------------------------------------------------------------------------- */

static void vaddr(unsigned int a)       /* the next bytes are written from here on */
{
    VDP_INT_DISABLE;
    VDP_SET_ADDRESS_WRITE(a);
    VDP_INT_ENABLE;
}

static void vfill(unsigned int a, unsigned char c, int n)
{
    vaddr(a);
    raw_vdpmemset(c, n);
}

static void vcopy(unsigned int a, const unsigned char *p, int n)
{
    vaddr(a);
    raw_vdpmemcpy(p, n);
}

static void vread(unsigned int a, unsigned char *p, int n)
{
    VDP_INT_DISABLE;
    VDP_SET_ADDRESS(a);
    VDP_INT_ENABLE;
    while (n--)
        *p++ = VDPRD();
}

/* ---- the clock --------------------------------------------------------------------------------- */

/* The console's interrupt routine calls this, in its own registers. On a PAL console rp_every is 5: every fifth
   tick counts twice, so that there are 60 in a second there too. */
volatile unsigned int rp_ticks, rp_left;
unsigned int rp_every;
void rp_tick(void);
__asm__("\tpseg\n\teven\n\tdef rp_tick\nrp_tick\n\tinc @rp_ticks\n\tdec @rp_left\n\tjne rp_tick_end\n"
        "\tinc @rp_ticks\n\tmov @rp_every,@rp_left\nrp_tick_end\n\tb *r11\n");

unsigned int rp_clock(void)
{
    return rp_ticks;
}

/* how often a short loop runs from one interrupt to the next: the processor is as fast on both consoles */
static unsigned int frame_length(void)
{
    unsigned int n = 0, t = rp_ticks;

    while (rp_ticks == t)
        ;
    t = rp_ticks;
    __asm__ volatile("\nrp_frame_loop\n\tinc %0\n\tc @rp_ticks,%1\n\tjeq rp_frame_loop" : "+r"(n) : "r"(t) : "cc");
    return n;
}

/* ---- start and end ------------------------------------------------------------------------------- */

static unsigned char scan(void);

unsigned char rp_init(void)
{
    static const unsigned char regs[8] = { 0x00, 0xE0, V_NAMES >> 10, V_COLOURS >> 6, V_PICTURES >> 11,
                                           V_SPRITES >> 7, 0x00, 0x11 };
    unsigned char i;

    VDP_INT_DISABLE;
    VDP_SET_REGISTER(1, 0x80);          /* the screen stays dark while it is set up */
    gPattern = V_PICTURES;
    charsetlc();                        /* the console's characters, with small letters */
    vfill(V_PICTURES + 32 * 8, 0, 8);
    vfill(V_COLOURS, WHITE_ON_BLACK, 32);
    vfill(V_SPRITES, 0xD0, 1);          /* no sprites */
    rp_clear();
    MUTE_SOUND();
    /* no sprites and sound lists by the console; its QUIT key (FCTN and =) works */
    VDP_INT_CTRL = VDP_INT_CTRL_DISABLE_SPRITES | VDP_INT_CTRL_DISABLE_SOUND;
    VDP_SCREEN_TIMEOUT = 1;             /* odd: the console never switches the screen off */
    VDP_INT_HOOK = (volatile void *)rp_tick;
    VDP_INT_DISABLE;
    for (i = 0; i < 8; ++i)
        VDP_SET_REGISTER(i, regs[i]);
    VDP_REG1_KSCAN_MIRROR = regs[1];
    VDP_INT_ENABLE;
    if (frame_length() > FRAME_LIMIT)
        rp_every = rp_left = 5;
    scan();                             /* the key that chose the program in the menu */
    return RP_OK | RP_NO_NETWORK;       /* rp_net.h looks for the TIPI itself */
}

/* Returning from main starts the console again, and its title screen comes: first a key. */
void rp_exit(void)
{
    rp_tone(0);
    rp_wait_key();
}

/* ---- lending out the codes 128-255 --------------------------------------------------------------- */

static void clear_codes(void)
{
    unsigned char i;

    memset(code_of, 0, sizeof code_of);
    memset(lent, 0, sizeof lent);
    memset(group, NO_GROUP, sizeof group);
    for (i = 0; i < SHAPED; ++i)
        if (!shape[i])
            code_of[RP_WHITE][i] = i + 32;
}

static void load_picture(unsigned char code, unsigned char ch)
{
    unsigned char bits[8];
    const unsigned char *p = shape[ch - 32];

    if (!p) {
        vread(V_PICTURES + ((unsigned int)ch << 3), bits, 8);
        p = bits;
    }
    vcopy(V_PICTURES + ((unsigned int)code << 3), p, 8);
}

/* takes back the codes that are neither on the screen nor in line[] */
static void collect(void)
{
    static unsigned char used[LENT];
    unsigned char buf[RP_COLS], r, c, i;

    memset(used, 0, sizeof used);
    for (r = 0; r <= RP_ROWS; ++r) {
        if (r < RP_ROWS)
            vread(V_NAMES + ((unsigned int)r << 5), buf, RP_COLS);
        else
            memcpy(buf, line, in_line);
        for (c = 0; c < (r < RP_ROWS ? RP_COLS : in_line); ++c)
            if (buf[c] >= 128)
                used[buf[c] - 128] = 1;
    }
    for (i = 0; i < LENT; ++i)
        if (lent[i] && !used[i]) {
            code_of[group[i >> 3]][lent[i] - 32] = 0;
            lent[i] = 0;
        }
    for (i = 0; i < LENT; i += 8) {
        for (c = 0; c < 8 && !lent[i + c]; ++c)
            ;
        if (c == 8)
            group[i >> 3] = NO_GROUP;
    }
}

static unsigned char free_code(void)    /* in a group of our colour, else in a new one; 0 = there is none */
{
    static const unsigned char inks[6] = { 0xF1, 0x91, 0x31, 0xB1, 0x71, 0xD1 };
    unsigned char g, i;

    for (g = 0; g < LENT / 8; ++g)
        if (group[g] == colour)
            for (i = g << 3; i < (unsigned char)((g << 3) + 8); ++i)
                if (!lent[i])
                    return i + 128;
    for (g = 0; g < LENT / 8; ++g)
        if (group[g] == NO_GROUP) {
            group[g] = colour;
            vfill(V_COLOURS + 16 + g, inks[colour], 1);
            return (g << 3) + 128;
        }
    return 0;
}

static unsigned char new_code(unsigned char ch)
{
    unsigned char code = free_code();

    if (!code && !collected) {          /* it takes a while: once per text */
        collected = 1;
        collect();
        code = free_code();
    }
    if (!code)
        return ch;                      /* more than 128 different ones: an ordinary white one */
    lent[code - 128] = ch;
    code_of[colour][ch - 32] = code;
    load_picture(code, ch);
    return code;
}

/* ---- text ------------------------------------------------------------------------------------------- */

void rp_clear(void)
{
    vfill(V_NAMES, ' ', RP_COLS * RP_ROWS);
    clear_codes();
    crow = ccol = 0;
}

static void new_line(void)
{
    unsigned char buf[RP_COLS];
    unsigned int a;

    ccol = 0;
    if (++crow < RP_ROWS)
        return;
    crow = RP_ROWS - 1;
    for (a = V_NAMES; a < V_NAMES + RP_COLS * (RP_ROWS - 1); a += RP_COLS) {
        vread(a + RP_COLS, buf, RP_COLS);
        vcopy(a, buf, RP_COLS);
    }
    vfill(a, ' ', RP_COLS);
}

void rp_print(const char *s)
{
    unsigned char n, c;

    while (*s) {
        if (*s == '\n') {
            ++s;
            new_line();
            continue;
        }
        if (ccol == RP_COLS)            /* a full line goes on in the next one */
            new_line();
        for (n = 0; *s && *s != '\n' && ccol + n < RP_COLS; ++s) {
            c = *s;
            line[n++] = c >= 32 && c < 127 ? c : ' ';
        }
        vcopy(V_NAMES + ((unsigned int)crow << 5) + ccol, line, n);
        ccol += n;
    }
}

void rp_colour(unsigned char c)
{
    colour = c < 6 ? c : RP_WHITE;
}

void rp_text(unsigned char row, unsigned char col, const char *s, unsigned char width)
{
    unsigned char c, code;

    if (row >= RP_ROWS || col >= RP_COLS)
        return;
    if (width > RP_COLS - col)
        width = RP_COLS - col;
    collected = 0;
    for (in_line = 0; in_line < width; ) {
        c = *s ? *s++ : ' ';
        if (c < 32 || c > 126)
            c = ' ';
        if (c == ' ' && !shape[0])
            code = ' ';
        else if (!(code = code_of[colour][c - 32]))
            code = new_code(c);
        line[in_line++] = code;
    }
    vcopy(V_NAMES + ((unsigned int)row << 5) + col, line, width);
    in_line = 0;
}

void rp_shape(char code, const unsigned char *bits)
{
    unsigned char ch = code, i;

    if (ch < 32 || ch > 126)
        return;
    if (!shape[ch - 32])                /* white, too, needs a code of its own now: rp_print goes on */
        code_of[RP_WHITE][ch - 32] = 0; /* with the ordinary character */
    shape[ch - 32] = bits;
    for (i = 0; i < LENT; ++i)          /* where it is on the screen already it changes at once */
        if (lent[i] == ch)
            load_picture(i + 128, ch);
}

/* ---- sound --------------------------------------------------------------------------------------------- */

/* The sound chip: 111861 Hz through a divider of at most 1023 is 109 Hz, the A of the lowest octave but one. The
   notes below it come from the noise generator: as "periodic noise" it gives a 15th of generator 3's pitch. */
void rp_tone(unsigned char note)
{
    static const unsigned int dividers[12] = {          /* C2 to B2, from 65.41 Hz on */
        1710, 1614, 1523, 1438, 1357, 1281, 1209, 1141, 1077, 1017, 960, 906 };
    static const unsigned char low[9] = { 114, 108, 102, 96, 90, 85, 81, 76, 72 };      /* a 15th of them */
    static unsigned char sounds;
    unsigned int d;
    unsigned char octave = 0;

    if (note == sounds)
        return;                         /* it goes on by itself, and writing it again would click */
    sounds = note;
    SOUND(TONE1_VOL | 15);
    SOUND(NOISE_VOL | 15);
    if (note == RP_NOISE) {
        SOUND(NOISE_MODE | 5);          /* white noise, the middle pitch */
        SOUND(NOISE_VOL | 2);
    } else if (note >= RP_TONE_LOW && note < 45) {
        d = low[note - RP_TONE_LOW];
        SOUND(TONE3_FREQ | (d & 15));
        SOUND(d >> 4);
        SOUND(NOISE_MODE | 3);
        SOUND(NOISE_VOL | 0);
    } else if (note >= 45) {
        if (note > RP_TONE_HIGH)
            note = RP_TONE_HIGH;
        for (note -= RP_TONE_LOW; note >= 12; note -= 12)
            ++octave;
        d = (dividers[note] + (1 << octave >> 1)) >> octave;
        SOUND(TONE1_FREQ | (d & 15));
        SOUND(d >> 4);
        SOUND(TONE1_VOL | 2);
    }
}

/* ---- keyboard --------------------------------------------------------------------------------------------- */

/* the console's keyboard routine, 1 = a new key. It uses the interrupt routine's registers: keep that out. */
static unsigned char scan(void)
{
    VDP_INT_DISABLE;
    kscan(KSCAN_MODE_BASIC);
    VDP_INT_ENABLE;
    return KSCAN_STATUS & KSCAN_MASK;
}

unsigned char rp_key(void)
{
    unsigned char k;

    if (!scan())
        return RP_KEY_NONE;
    k = KSCAN_KEY;
    switch (k) {
    case KEY_UP:     return RP_KEY_UP;      /* FCTN and E, X, S, D */
    case KEY_DOWN:   return RP_KEY_DOWN;
    case KEY_LEFT:   return RP_KEY_LEFT;
    case KEY_RIGHT:  return RP_KEY_RIGHT;
    case KEY_DELETE: return RP_KEY_DEL;     /* FCTN and 1 */
    case KEY_BACK:   return RP_KEY_ESC;     /* FCTN and 9 */
    case KEY_ENTER:  return RP_KEY_ENTER;
    }
    if (k >= 'a' && k <= 'z')
        return k - 32;
    return k >= 32 && k < 127 ? k : RP_KEY_NONE;
}

unsigned char rp_wait_key(void)
{
    unsigned char k;

    while (!(k = rp_key()))
        ;
    return k;
}

/* ---- joystick 1 --------------------------------------------------------------------------------------------- */

/* read from the keyboard's wiring, where it is column 6: bits 0-4 = fire, left, right, down, up.
   On a real TI-99/4A ALPHA LOCK has to be up: pressed, it blocks the joystick's "up". */
static unsigned char joystick(void)
{
    unsigned char k;

    VDP_INT_DISABLE;                    /* the interrupt routine looks at a column itself (QUIT) */
    __asm__ volatile("li r12,>0024\n\tldcr %1,3\n\tsrc r12,7\n\tli r12,>0006\n\tstcr %0,8"
                     : "=r"(k) : "r"((unsigned char)6) : "r12", "cc");
    VDP_INT_ENABLE;
    return ~k;
}

unsigned char rp_stick(void)
{
    unsigned char k = joystick();

    if (k & 0x10) return RP_KEY_UP;
    if (k & 0x08) return RP_KEY_DOWN;
    if (k & 0x02) return RP_KEY_LEFT;
    if (k & 0x04) return RP_KEY_RIGHT;
    return 0;
}

unsigned char rp_fire(void)
{
    return joystick() & 1;
}
