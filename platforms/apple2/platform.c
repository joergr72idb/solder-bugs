/* The Apple //e's machine layer (cc65's 40-column text console): the rp_ calls of
 * retro_platform.h. */
#include <apple2enh.h>
#include <conio.h>
#include <joystick.h>
#include <string.h>
#include "retro_platform.h"

static unsigned char have_joystick;

unsigned char rp_init(void)
{
    unsigned char j;

    /* cc65's joystick driver; without a joystick both paddles read as far right and far down */
    if (joy_install(a2e_stdjoy_joy) == JOY_ERR_OK) {
        j = joy_read(JOY_1);
        have_joystick = !(JOY_DOWN(j) && JOY_RIGHT(j));
    }
    videomode(VIDEOMODE_40COL);
    clrscr();
    cursor(0);
    return RP_OK | RP_NO_NETWORK;       /* no network calls in this start; fujinet-lib adds them */
}

void rp_exit(void)
{
    /* At its end a ProDOS SYS program goes back to ProDOS, which clears the screen for its own
       program selector: wait for a key first, so that the last screen stays readable. */
    cputs("\r\n(A KEY ENDS THE PROGRAM)");
    cgetc();
}

void rp_clear(void)
{
    clrscr();
}

/* cc65's console does not scroll: past the last line it goes back to the top line (libsrc/apple2/
   cputc.s, newline). The lines are moved by hand. Text page 1 is not linear: row y starts at
   $400 + (y & 7) * $80 + (y / 8) * $28 (Apple IIe Technical Reference Manual p.66); a space in
   normal text is $A0. */
static unsigned char *text_line(unsigned char y)
{
    return (unsigned char *)(0x400 + (y & 7) * 0x80 + (y >> 3) * 0x28);
}

static void scroll_up(void)
{
    unsigned char y;

    for (y = 0; y < 23; ++y)
        memcpy(text_line(y), text_line(y + 1), 40);
    memset(text_line(23), 0xA0, 40);
}

static void next_line(void)
{
    if (wherey() >= 23) {
        scroll_up();
        gotoxy(0, 23);
    } else
        gotoxy(0, wherey() + 1);
}

void rp_print(const char *s)
{
    for (; *s; ++s) {
        if (*s == '\n')
            next_line();
        else if (wherex() == 39 && wherey() >= 23) {
            cputc(*s);                  /* the last cell: print it, then scroll, not wrap */
            scroll_up();
            gotoxy(0, 23);
        } else
            cputc(*s);
    }
}

/* the keyboard's codes -> the codes of retro_platform.h */
static unsigned char key_code(unsigned char c)
{
    switch (c) {
    case CH_CURS_UP:    return RP_KEY_UP;
    case CH_CURS_DOWN:  return RP_KEY_DOWN;
    case CH_CURS_LEFT:  return RP_KEY_LEFT;
    case CH_CURS_RIGHT: return RP_KEY_RIGHT;
    case CH_DEL:        return RP_KEY_DEL;
    case CH_ENTER:      return RP_KEY_ENTER;
    case CH_ESC:        return RP_KEY_ESC;
    }
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    return c;
}

unsigned char rp_key(void)
{
    return kbhit() ? key_code(cgetc()) : RP_KEY_NONE;
}

unsigned char rp_wait_key(void)
{
    return key_code(cgetc());           /* the Apple's joystick (paddles) does not type keys */
}

static unsigned char inverse;

void rp_colour(unsigned char c)         /* the text screen has no colours */
{
    inverse = c == RP_RED || c == RP_MAGENTA;
}

void rp_shape(char code, const unsigned char *bits)     /* the characters are in a ROM */
{
    (void)code;
    (void)bits;
}

void rp_text(unsigned char row, unsigned char col, const char *s, unsigned char width)
{
    unsigned char x = wherex(), y = wherey();

    if (row < RP_ROWS) {
        gotoxy(col, row);
        for (; width && col < RP_COLS; --width, ++col)
            if (*s) {                   /* after the last cell cc65's cursor wraps, nothing scrolls */
                revers(inverse && *s != ' ');   /* blanks stay normal: they wipe */
                cputc(*s++);
            } else {
                revers(0);
                cputc(' ');
            }
        revers(0);
        gotoxy(x, y);
    }
}

static unsigned int period(unsigned char note)  /* an octave up is half of it */
{
    static const unsigned int periods[12] = {   /* C2 to B2 */
        1560, 1473, 1390, 1312, 1238, 1169, 1103, 1041, 983, 928, 876, 826 };
    unsigned char octave = 0;

    for (note -= RP_TONE_LOW; note >= 12; note -= 12)
        ++octave;
    return periods[note] >> octave;
}

/* Reading $C030 moves the loudspeaker (Apple IIe Technical Reference Manual p.72). Half a wave is
   5 cycles x count, and about 40 for the rest of the loop. */
void rp_tone(unsigned char note)
{
    static unsigned char lo, hi, halves;
    static unsigned int random = 1;
    unsigned int count;

    if (!note)
        return;
    if (note == RP_NOISE) {
        for (halves = 60; halves; --halves) {
            __asm__("bit $C030");
            random = random * 5 + 1;
            lo = (random >> 8) & 63;
            __asm__("ldx %v", lo);
pause:
            __asm__("dex");
            __asm__("bpl %g", pause);
        }
        return;
    }
    if (note < 60)
        note += 12;                     /* too few waves in 12 ms: an octave higher */
    count = period(note) - 8;
    halves = 2400 / count + 1;          /* 12 ms, so that rp_clock still sees every frame */
    lo = count;
    hi = ((count - 1) >> 8) + 1;
    do {
        __asm__("bit $C030");
        __asm__("ldx %v", lo);
        __asm__("ldy %v", hi);
wait:
        __asm__("dex");
        __asm__("bne %g", wait);
        __asm__("dey");
        __asm__("bne %g", wait);
    } while (--halves);
}

/* The Apple II has no timer: count the starts of the vertical blank ($C019 bit 7) whenever someone
   asks. A program that is busy for longer than a frame misses some: the clock runs slow then. */
unsigned int rp_clock(void)
{
    static unsigned int frames;
    static unsigned char was = 0x80;
    unsigned char now = *(volatile unsigned char *)0xC019 & 0x80;

    if (!now && was)
        ++frames;
    was = now;
    return frames;
}

unsigned char rp_stick(void)
{
    unsigned char j = have_joystick ? joy_read(JOY_1) : 0;

    if (JOY_UP(j)) return RP_KEY_UP;
    if (JOY_DOWN(j)) return RP_KEY_DOWN;
    if (JOY_LEFT(j)) return RP_KEY_LEFT;
    if (JOY_RIGHT(j)) return RP_KEY_RIGHT;
    return 0;
}

/* button 0, on the //e also the Open Apple key: read directly, the paddles take milliseconds */
unsigned char rp_fire(void)
{
    return (*(volatile unsigned char *)0xC061 & 0x80) != 0;
}
