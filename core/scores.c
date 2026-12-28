/* The online high score list: one HTTP request to server/scores.py over the machine's network, with the
 * calls of fujinet-lib (every kit has them). The address comes from `make SCORES=address`, which writes it into
 * build/scores_host.h; without it this file is empty and the game needs no network. */
#include "retro_platform.h"
#include "scores.h"
#include "scores_host.h"

#ifndef SCORES_HOST

const unsigned char online = 0;

void online_scores(unsigned int score)
{
    (void)score;
}

#else

#include <stdlib.h>
#include "fujinet-network.h"

const unsigned char online = 1;

#define LEFT     ((RP_COLS - 30) / 2)
#define TIMEOUT  10                     /* seconds for the answer */
#define ANSWER   450                    /* header 60, "PLACE 1000", 10 lines of up to 31 */

static char spec[80], request[120], answer[ANSWER + 1];
static char name[4] = "AAA";            /* stays for the next game */

#ifdef RP_PETSCII                       /* the wire is ASCII, cc65's text on the C64 is PETSCII */
static char to_wire(char c)
{
    unsigned char u = c;

    if (u >= 0xC1 && u <= 0xDA) return u - 0x80;
    if (u >= 0x41 && u <= 0x5A) return u + 0x20;
    return c;
}
static char from_wire(char c)           /* the answer is in capitals */
{
    unsigned char u = c;

    return u >= 0x41 && u <= 0x5A ? u + 0x80 : c;
}
#else
#define to_wire(c)   (c)
#define from_wire(c) (c)
#endif

static char *add(char *to, const char *s)       /* '|' becomes CR LF, as numbers: cc65 translates \r and \n */
{
    for (; *s; ++s)
        if (*s == '|') {
            *to++ = 13;
            *to++ = 10;
        } else
            *to++ = to_wire(*s);
    *to = 0;
    return to;
}

/* sends the score; the text after the header, or 0 */
static char *exchange(unsigned int score)
{
    static unsigned char ready;
    char digits[7], *p;
    uint16_t waiting;
    uint8_t connected, err;
    unsigned int len = 0, start, i;
    int r;

    if (!ready) {
        if (network_init() != FN_ERR_OK)
            return 0;
        ready = 1;
#ifdef NET_SHUTDOWN                     /* Amiga, Atari ST: gives the network back at the end */
        atexit(network_shutdown);
#endif
    }
    p = digits + 6;
    *p = 0;
    *--p = '0';                         /* the score counts in tens */
    do {
        *--p = '0' + score % 10;
        score /= 10;
    } while (score);

    add(spec, "N:TCP://" SCORES_HOST "/");
    if (network_open(spec, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK) {
        network_close(spec);
        return 0;
    }
    p = add(add(add(add(request, "GET /add?n="), name), "&s="), p);
    p = add(p, "&m=" RP_MACHINE " HTTP/1.0||");
    network_write(spec, (unsigned char *)request, p - request);

    start = rp_clock();
    while (network_status(spec, &waiting, &connected, &err) == FN_ERR_OK) {
        if (waiting) {
            if (waiting > ANSWER - len)
                waiting = ANSWER - len;
            r = network_read_nb(spec, (unsigned char *)answer + len, waiting);
            if (r > 0)
                len += r;
            if (len >= ANSWER)
                break;
        } else if (!connected)
            break;                      /* the server closed: that is all */
        if ((unsigned int)(rp_clock() - start) > TIMEOUT * RP_HZ)
            break;
    }
    network_close(spec);
    answer[len] = 0;
    if (len < 12 || answer[9] != '2')   /* "HTTP/1.0 200 OK" */
        return 0;
    for (i = 0; i + 3 < len; ++i)
        if (answer[i] == 13 && answer[i + 1] == 10 && answer[i + 2] == 13 && answer[i + 3] == 10)
            return answer + i + 4;
    return 0;
}

static void show_name(unsigned char at)
{
    static char letter[2];
    unsigned char i;

    for (i = 0; i < 3; ++i) {
        letter[0] = name[i];
        rp_colour(i == at ? RP_YELLOW : RP_WHITE);
        rp_text(9, LEFT + 13 + 2 * i, letter, 1);
        letter[0] = i == at ? '-' : ' ';        /* a colour alone is not seen on every machine */
        rp_text(10, LEFT + 13 + 2 * i, letter, 1);
    }
}

static unsigned char held(void)         /* the stick as a key; fire = Enter */
{
    return rp_fire() ? RP_KEY_ENTER : rp_stick();
}

/* three letters: stick up and down turn a letter, right or fire takes it; or typed. 0 = Esc */
static unsigned char ask_name(void)
{
    unsigned char at = 0, k, s, old = held();   /* still held from the game: does not count */
    unsigned char repeats = 0;
    unsigned int turned = rp_clock(), since;

    while (rp_key() != RP_KEY_NONE)
        ;                               /* keys from the game */
    show_name(0);
    while (at < 3) {
        k = s = held();
        if (!s)
            k = rp_key();
        else {
            while (rp_key() != RP_KEY_NONE)
                ;                       /* on some machines the stick types too */
            since = rp_clock() - turned;
            if (s != old) {             /* a new press; at once after the last one: the contact bounced */
                repeats = 0;
                if (since < RP_HZ / 10)
                    k = RP_KEY_NONE;
            } else if ((s != RP_KEY_UP && s != RP_KEY_DOWN) || since < (repeats ? RP_HZ / 6 : RP_HZ * 2 / 5))
                k = RP_KEY_NONE;        /* once per press; up and down go on while held */
            else
                repeats = 1;
        }
        old = s;
        if (k == RP_KEY_NONE) {
            rp_clock();
            continue;
        }
        turned = rp_clock();
        if (k == RP_KEY_ESC)
            return 0;
        if (k == RP_KEY_UP)
            name[at] = name[at] == 'Z' ? 'A' : name[at] + 1;
        else if (k == RP_KEY_DOWN)
            name[at] = name[at] == 'A' ? 'Z' : name[at] - 1;
        else if (k == RP_KEY_LEFT || k == RP_KEY_DEL) {
            if (at)
                --at;
        } else if (k == RP_KEY_RIGHT || k == RP_KEY_ENTER)
            ++at;
        else if (k >= 'A' && k <= 'Z')
            name[at++] = k;
        show_name(at);
    }
    return 1;
}

void online_scores(unsigned int score)
{
    char line[32], *p;
    unsigned char row = 4, i;

    if (!score)
        return;
    rp_tone(0);
    rp_clear();
    rp_colour(RP_RED);
    rp_text(2, LEFT + 9, "SOLDER BUGS", 11);
    rp_colour(RP_WHITE);
    rp_text(6, LEFT + 6, "YOUR NAME FOR THE LIST", 22);
    rp_text(14, LEFT, "STICK UP OR DOWN, THEN FIRE,", 28);
    rp_text(15, LEFT, "OR TYPE IT. ESC: NOT SENDING", 28);
    if (!ask_name())
        return;
    rp_text(18, LEFT + 10, "SENDING...", 10);
    p = exchange(score);
    if (!p) {
        rp_text(18, LEFT + 4, "THE SERVER DOES NOT ANSWER", 26);
        return;
    }
    rp_clear();
    rp_colour(RP_RED);
    rp_text(2, LEFT + 11, "TOP TEN", 7);
    while (*p && row < 16) {            /* "PLACE 3", then the list */
        for (i = 0; *p && *p != 10; ++p)
            if (i < 30 && *p >= ' ')
                line[i++] = from_wire(*p);
        line[i] = 0;
        if (*p)
            ++p;
        rp_colour(row == 4 ? RP_YELLOW : RP_WHITE);
        if (row == 4) {
            rp_text(18, LEFT + 6, "YOUR", 4);
            rp_text(18, LEFT + 11, line, 11);
            row = 5;
        } else
            rp_text(row++, LEFT + 3, line, 27);
    }
}

#endif
