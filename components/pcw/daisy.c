/*
 * The PCW9512's daisy-wheel printer controller, from John Elliott's "PCW
 * Hardware" (6.2, 6.3): enough for the software to find a printer that
 * is there, ready and idle; what it's asked to print goes nowhere.
 *
 * Unlike the other ports it decodes more than 8 address bits:
 *   OUT (01FCh)  a command's first byte, OUT (00FCh) its second (which
 *                runs it); IN (00FCh) a byte the command returns
 *   IN (00FDh)   the controller: bit 7 it takes commands, 5 idle, 4 (always
 *                set), 2 it has interrupted, 1 clear: bytes can be sent,
 *                0 a byte to read
 *   IN (01FCh)   the printer: bit 6 none, 5 ribbon, 4 paper, 3 cover down,
 *                2 bail bar in (7 failed, 1 the controller failed)
 * Commands, as big-endian words: 0x12 initialises (returns 0: OK); 0x0n
 * with n = 2 the parallel port's status (returned), 4 a byte to it, 6, A,
 * B (unknown, each returns a byte), 7 interrupts on, 8 off, 9 the
 * interrupt flag cleared; 4xxx-7xxx a character, 9xxx/Bxxx the carriage
 * left/right, Cxxx/Exxx the paper forwards/back. With interrupts on, the
 * controller interrupts as each command that moves something is done.
 */
#include <string.h>
#include "pcw_internal.h"

/* The parallel port's lines (6.3): nothing on it, SELECT and bit 0 high */
#define PAR_STATUS      0x11
/* The printer: ribbon, paper, cover down, bail bar in */
#define PRINTER_STATUS  0x3C

static struct {
    uint8_t cmd;                /* a command's first byte */
    bool have_cmd;
    uint8_t reply;
    bool have_reply;
    bool ints;                  /* interrupts on */
    bool int_flag;
    uint32_t commands, chars;
} dw;

void daisy_reset(void)
{
    memset(&dw, 0, sizeof(dw));
}

static void reply(uint8_t v)
{
    dw.reply = v;
    dw.have_reply = true;
}

/* A command that moved something is done */
static void done(void)
{
    if (dw.ints) {
        dw.int_flag = true;
    }
}

static void run(uint8_t cmd, uint8_t data)
{
    dw.commands++;
    switch (cmd >> 4) {
    case 0:
        switch (cmd & 0x0F) {
        case 0x2:
            reply(PAR_STATUS);
            break;
        case 0x4:
            pcw_printer_byte(data);
            break;
        case 0x6: case 0xA: case 0xB:
            reply(0);
            break;
        case 0x7:
            dw.ints = true;
            break;
        case 0x8:
            dw.ints = false;
            dw.int_flag = false;
            break;
        case 0x9:
            dw.int_flag = false;
            break;
        default:                /* 1: prepare a character, 3, 4: a byte to the parallel port, 5 */
            break;
        }
        break;
    case 1:
        if (cmd == 0x12) {
            reply(0);           /* initialised: OK */
        }
        break;
    case 4: case 5: case 6: case 7:
        dw.chars++;
        done();
        break;
    case 9: case 0xA: case 0xB: case 0xC: case 0xD: case 0xE: case 0xF:
        done();
        break;
    default:
        break;
    }
}

uint8_t daisy_in(uint16_t port)
{
    uint8_t lo = port & 0xFF;
    if (lo == 0xFD) {
        return 0x80 | 0x20 | 0x10 | (dw.int_flag ? 0x04 : 0) | (dw.have_reply ? 0x01 : 0);
    }
    if (lo == 0xFC && (port >> 8) == 0x01) {
        return PRINTER_STATUS;
    }
    if (lo == 0xFC) {
        dw.have_reply = false;
        return dw.reply;
    }
    return 0xFF;
}

void daisy_out(uint16_t port, uint8_t v)
{
    if ((port & 0xFF) != 0xFC) {
        return;
    }
    if ((port >> 8) == 0x01) {
        dw.cmd = v;
        dw.have_cmd = true;
    } else if (dw.have_cmd) {
        dw.have_cmd = false;
        run(dw.cmd, v);
    }
}

bool daisy_int(void)
{
    return dw.int_flag;
}

void daisy_status(pcw_status_t *s)
{
    s->daisy_commands = dw.commands;
    s->daisy_chars = dw.chars;
    s->daisy_ints = dw.ints;
}
