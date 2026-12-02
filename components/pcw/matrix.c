/*
 * The dot-matrix printer's controller (8256, 8512, 9256), from John
 * Elliott's "PCW Hardware" (6.1): enough of the printer for the software
 * to find it there and moving; what it prints goes nowhere.
 *
 * IN (FCh) is the controller's error number (F8h: none), IN (FDh) the
 * printer's state: bit 7 the bail bar in, 6 the command finished, 4 the
 * head away from the left margin, 2 paper, 1 clear: ready, 0 a fault.
 * Commands go to FCh while the printer is being reset, to FDh otherwise,
 * in two-byte pieces; the head's place is all that's kept:
 *   00,00          initialise
 *   A4,nn          a line feed of nn/360"
 *   A8-AB,nn ...   a line: bit 0 the head moves right, nn ticks before the
 *                  first column (the driver allows 9 for the motor); then
 *                  columns (0xxx: bits 11-9 the spacing, 5-12 ticks) and
 *                  moves (8xxx-9xxx: bits 12-0, low byte 0 adds 256),
 *                  ended by C0,00 (11 more ticks)
 *   AC,nn ... C0,00  a line feed of nn/360" (8xxx words: more)
 *   B8,00          the head back to the left margin
 * LocoScript's start sends 00,00 A4,01 A9,C0 C0,00: a head that doesn't
 * move from the margin is "Printer absent".
 */
#include <string.h>
#include "pcw_internal.h"

#define PRINTER_OK      0xF8    /* IN (FCh): no error */

static struct {
    uint8_t first;              /* a piece's first byte */
    bool have_first;
    bool in_line;               /* between A8-AB/AC and C0,00 */
    bool right;                 /* the line's direction */
    bool feed;                  /* an AC line feed, not a printed line */
    int pos;                    /* the head's place, ticks from the left margin */
    uint32_t lines;
} mx;

void matrix_reset(void)
{
    memset(&mx, 0, sizeof(mx));
}

static void move(int ticks)
{
    mx.pos += mx.right ? ticks : -ticks;
    if (mx.pos < 0) {
        mx.pos = 0;
    }
}

static void piece(uint8_t b0, uint8_t b1)
{
    if (mx.in_line) {
        uint16_t w = (uint16_t)(b0 << 8) | b1;
        if (w == 0xC000) {
            if (!mx.feed) {
                move(11);       /* the motor stopping */
                mx.lines++;
            }
            mx.in_line = false;
        } else if ((w & 0xE000) == 0x8000) {
            if (!mx.feed) {
                int n = w & 0x1FFF;
                move((n & 0xFF) == 0 ? n + 256 : n);
            }
        } else if ((w & 0xF000) == 0) {
            move(5 + ((w >> 9) & 7));
        }
        return;
    }
    if (b0 >= 0xA8 && b0 <= 0xAB) {
        mx.in_line = true;
        mx.feed = false;
        mx.right = b0 & 1;
        move(b1);
    } else if (b0 == 0xAC) {
        mx.in_line = true;
        mx.feed = true;
    } else if (b0 == 0xB8) {
        mx.pos = 0;
    }
    /* 00,00 initialise, A4,nn a short line feed, C0,00 an end alone */
}

uint8_t matrix_in(uint16_t port)
{
    if ((port & 0xFF) == 0xFC) {
        return PRINTER_OK;
    }
    return 0xC4 | (mx.pos > 0 ? 0x10 : 0);
}

void matrix_out(uint16_t port, uint8_t v)
{
    if (!mx.have_first) {
        mx.first = v;
        mx.have_first = true;
    } else {
        mx.have_first = false;
        piece(mx.first, v);
    }
}

uint32_t matrix_lines(void)
{
    return mx.lines;
}
