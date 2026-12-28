/* The CPC's machine layer: the rp_ calls of retro_platform.h, through the firmware (the kit's
 * lib/cpc). The firmware's text output scrolls by itself. */
#include "cpc.h"
#include "retro_platform.h"

static unsigned char read_char(void) __naked    /* KM READ CHAR: a key, or 0 - no waiting */
{
    __asm
        call    0xBB09              ; carry set: a character in A
        jr      c, 00001$
        xor     a, a
00001$:
        ld      l, a                ; for both SDCC calling conventions
        ret
    __endasm;
}

static void copy_font(void);

unsigned char rp_init(void)
{
    copy_font();
    cpc_print("\x04\x01"                /* mode 1 (40 columns, 4 colours) */
              "\x1c\x10\x20\x20"        /* INK 0: black. The firmware takes the pen's low 4 bits and the */
              "\x1c\x01\x1a\x1a"        /* ink's low 5, so 16 and 32 stand for 0. INK 1: white */
              "\x1c\x02\x12\x12"        /* INK 2: bright green */
              "\x1c\x03\x0f\x0f"        /* INK 3: orange */
              "\x1d\x20\x20\x0c");       /* BORDER black; clear the screen */
    return RP_OK | RP_NO_NETWORK;       /* no network calls in this start; fujinet-network-cpc adds them */
}

void rp_exit(void)
{
    /* A binary started with RUN"NAME" restarts the CPC when it returns (the firmware was reset
       for it): wait for a key first, so that the last screen stays readable. */
    cpc_print("\r\n(A KEY RESTARTS THE CPC)");
    cpc_getkey();
}

void rp_clear(void)
{
    cpc_print("\x0c");
}

void rp_print(const char *s)
{
    cpc_print(s);                       /* TXT OUTPUT; '\n' becomes CR LF */
}

/* the firmware's codes -> the codes of retro_platform.h. From the normal key translation table
   in the 6128 OS ROM (at &1EEF in the ROM file): cursor up &F0, down &F1, left &F2, right &F3,
   DEL &7F, ESC &FC. Joystick 0 types &0B/&0A/&08/&09 (up, down, left, right): 0 here, so that a
   waiting program never takes a stick move for a key. Its fire buttons type X and Z, the same as
   the letter keys. */
static unsigned char key_code(unsigned char c)
{
    switch (c) {
    case 0xF0: return RP_KEY_UP;        /* the cursor keys */
    case 0xF1: return RP_KEY_DOWN;
    case 0xF2: return RP_KEY_LEFT;
    case 0xF3: return RP_KEY_RIGHT;
    case 0x7F: return RP_KEY_DEL;
    case 0xFC: return RP_KEY_ESC;
    case 0x08: case 0x09: case 0x0A: case 0x0B: return RP_KEY_NONE;
    }
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    return c;                           /* RETURN is 13 already */
}

unsigned char rp_key(void)
{
    unsigned char c = read_char();
    return c ? key_code(c) : RP_KEY_NONE;
}

unsigned char rp_wait_key(void)
{
    unsigned char k;

    do
        k = key_code(cpc_getkey());
    while (k == RP_KEY_NONE);
    return k;
}

/* Text at a fixed place, straight into the screen memory: the kit's layer moves the firmware's cursor
 * there and back and prints, too slow for a game. Mode 1: a character is 2 bytes wide, the left and the
 * right 4 pixels. A byte's high nibble alone is pen 1, the low one pen 2, both pen 3. The next
 * pixel line is &800 on. The firmware scrolls by moving the screen's start (SCR GET LOCATION &BC0B). */
static unsigned char font[96][8];       /* the characters from the blank on, copied from the ROM */
static unsigned char *to;               /* for the assembler routines */
static unsigned char *from;
static unsigned char base;
static unsigned int offset;
static unsigned char mask = 0xF0;       /* the pen: $F0, $0F or $FF */

void rp_colour(unsigned char c)
{
    static const unsigned char masks[6] = { 0xF0, 0xFF, 0x0F, 0xFF, 0x0F, 0xFF };

    mask = masks[c];
}

static void copy_font(void) __naked     /* 96 characters of the lower ROM's font */
{
    __asm
        ld      a, #32
        call    0xBBA5              ; TXT GET MATRIX: HL = address
        push    hl
        call    0xB906              ; KL L ROM ENABLE: A = the state before
        pop     hl
        push    af
        ld      de, #_font
        ld      bc, #768
        ldir
        pop     af
        jp      0xB90C              ; KL ROM RESTORE
    __endasm;
}

static void get_location(void) __naked
{
    __asm
        call    0xBC0B              ; SCR GET LOCATION: A = high byte, HL = offset
        ld      (_base), a
        ld      (_offset), hl
        ret
    __endasm;
}

static void draw_char(void) __naked     /* the 8 bytes at from to the screen at to */
{
    __asm
        ld      hl, (_to)
        ld      de, (_from)
        ld      a, (_mask)
        ld      c, a
        ld      b, #8
00001$:
        push    bc
        ld      a, (de)
        and     a, #0xF0
        ld      b, a
        rrca
        rrca
        rrca
        rrca
        or      a, b                ; the left 4 pixels in both nibbles
        and     a, c                ; the pen takes its own
        ld      (hl), a
        ld      a, (de)
        and     a, #0x0F
        ld      b, a
        rlca
        rlca
        rlca
        rlca
        or      a, b
        and     a, c
        pop     bc
        inc     hl                  ; stays in the line: characters start at even addresses
        ld      (hl), a             ; the right 4
        dec     hl
        inc     de
        ld      a, h
        add     a, #8
        ld      h, a
        djnz    00001$
        ret
    __endasm;
}

void rp_shape(char code, const unsigned char *bits)
{
    unsigned char i, *f = font[code - 32];

    for (i = 0; i < 8; ++i)
        f[i] = bits[i];
}

void rp_text(unsigned char row, unsigned char col, const char *s, unsigned char width)
{
    unsigned int at;
    unsigned char c;

    if (row >= RP_ROWS || col >= RP_COLS)
        return;
    if (width > RP_COLS - col)
        width = RP_COLS - col;
    get_location();
    at = offset + row * 80 + col * 2;
    for (; width; --width) {
        c = *s ? *s++ : ' ';
        from = font[(unsigned char)(c - 32) < 96 ? c - 32 : 0];
        to = (unsigned char *)(((unsigned int)base << 8) + (at & 0x7FF));
        draw_char();
        at += 2;
    }
}

static unsigned int period(unsigned char note)  /* an octave up is half of it */
{
    static const unsigned int periods[12] = {   /* C2 to B2 */
        956, 902, 851, 804, 758, 716, 676, 638, 602, 568, 536, 506 };
    unsigned char octave = 0;

    for (note -= RP_TONE_LOW; note >= 12; note -= 12)
        ++octave;
    return periods[note] >> octave;
}

static unsigned char sound_register, sound_value;

static void set_sound(void) __naked
{
    __asm
        ld      a, (_sound_value)
        ld      c, a
        ld      a, (_sound_register)
        jp      0xBD34              ; MC SOUND REGISTER: A = register, C = value
    __endasm;
}

static void sound(unsigned char r, unsigned char v)
{
    sound_register = r;
    sound_value = v;
    set_sound();
}

/* the sound chip's channel A */
void rp_tone(unsigned char note)
{
    static unsigned char playing;
    unsigned int p;

    if (note == playing)
        return;
    playing = note;
    if (note == RP_NOISE) {
        sound(6, 12);                   /* the noise's pitch */
        sound(7, 0x37);                 /* only noise on A; bit 6 stays 0: the keyboard is read through it */
    } else if (note) {
        p = period(note);
        sound(0, p & 0xFF);
        sound(1, p >> 8);
        sound(7, 0x3E);                 /* only the tone on A */
    }
    sound(8, note ? 12 : 0);            /* the volume */
}

static unsigned long ticks;             /* 300 a second */

static void get_time(void) __naked
{
    __asm
        call    0xBD0D              ; KL TIME PLEASE: DE = high word, HL = low word
        ld      (_ticks), hl
        ld      (_ticks + 2), de
        ret
    __endasm;
}

unsigned int rp_clock(void)
{
    get_time();
    return (unsigned int)(ticks / 6);
}

static unsigned char joystick(void) __naked     /* KM GET JOYSTICK: H = joystick 0 */
{
    __asm
        call    0xBB24
        ld      l, h                ; for both SDCC calling conventions
        ld      a, h
        ret
    __endasm;
}

unsigned char rp_stick(void)
{
    unsigned char j = joystick();

    if (j & 1) return RP_KEY_UP;
    if (j & 2) return RP_KEY_DOWN;
    if (j & 4) return RP_KEY_LEFT;
    if (j & 8) return RP_KEY_RIGHT;
    return 0;
}

unsigned char rp_fire(void)
{
    return (joystick() & 0x30) != 0;    /* both fire buttons */
}
