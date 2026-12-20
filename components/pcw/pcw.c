/*
 * The machine: memory paging, the I/O ports, interrupts, the boot, the
 * frame loop.
 *
 * Written from John Elliott's "PCW Hardware" (2010, with JOYCE) and Jacob
 * Nevins' description of the boot sequence; JOYCE's sources (GPL) only to
 * check behaviour against, never copied.
 */
#include <stdio.h>
#include <string.h>
#include "pcw_internal.h"
#include "emudbg.h"

pcw_t pcw;

static void (*s_printer_out)(void *ctx, uint8_t byte);
static void *s_printer_ctx;
static void (*s_serial_tx)(void *ctx, uint8_t byte);
static void *s_serial_ctx;
static uint8_t s_ser_rx[64];
static uint8_t s_ser_rx_rd, s_ser_rx_n;
static uint8_t s_dart_reg[2];
static uint8_t s_cps_baud[2];

/* ---- Memory ----
 *
 * Ports F0-F3 choose the block at 0000h, 4000h, 8000h, C000h. Bit 7 set:
 * the PCW's own ("extended") paging, the block number in bits 0-6, the
 * same for reads and writes. Bit 7 clear: the CPC-style paging, reads from
 * the block in bits 4-6 and writes to the one in bits 0-2 (the first 128
 * KB); a slot F4 locks (bits 4-7 for the four) reads its write block too.
 * F4 starts with every slot locked (F1h, as JOYCE has it; the boot program
 * never writes F4): games that page the CPC way without writing F4 read
 * their write blocks (Batman and Match Day II's F0 34h, Last Ninja 2's F3
 * 07h; with no locks they ran into data).
 */
static void mem_update(void)
{
    for (int i = 0; i < 4; i++) {
        uint8_t v = pcw.page[i];
        if (v & 0x80) {
            z80_rd[i] = z80_wr[i] = pcw_block(v & 0x7F);
        } else {
            z80_wr[i] = pcw_block(v & 7);
            z80_rd[i] = (pcw.lock & (0x10 << i)) ? z80_wr[i] : pcw_block((v >> 4) & 7);
        }
    }
}

uint8_t pcw_peek(uint16_t address)
{
    return z80_peek(address);
}

/* ---- Interrupts ----
 *
 * The timer's every 52 lines (300 a second): a one-shot, lost while the
 * Z80's interrupts are off, and a count to 15 that reading port F4 clears.
 * The FDC holds its line until its result is read or it's told (SENSE
 * INTERRUPT STATUS); port F8 shows it at once, and passes it on to the Z80
 * (F8's 3; 2 the NMI) at the second of the gate array's ticks (900 a
 * second) that finds it: 1.1-2.2 ms. Our seeks end the moment they're
 * asked for, a real drive's take milliseconds: CP/M's XBIOS, given the
 * interrupt before its disk task waits for it, waits for good (at the next
 * tick: after its first RECALIBRATE; then now and again, a seek before a
 * write).
 */
static void update_int(void)
{
    bool nmi = pcw.fdc_to_cpu && pcw.fdc_mode == 2;
    if (nmi && !pcw.nmi_line) {
        pcw.nmis++;
        z80_nmi();
    }
    pcw.nmi_line = nmi;
    bool line = pcw.timer_int || (pcw.fdc_to_cpu && pcw.fdc_mode == 3) || (pcw.daisy && daisy_int());
    z80.int_line = (z80.int_line & Z80_NMI_PENDING) | line;
}

static void gate_array_tick(void)
{
    if (pcw.fdc_int) {
        pcw.fdc_to_cpu = pcw.fdc_seen;
        pcw.fdc_seen = true;
    }
    if (++pcw.tick_phase < 3) {
        update_int();
        return;
    }
    pcw.tick_phase = 0;
    if (pcw.timer_count < 15) {
        pcw.timer_count++;
    }
    if (z80.iff1) {
        pcw.timer_int = true;
    }
    update_int();
}

static uint8_t int_ack(void)
{
    pcw.timer_int = false;
    update_int();
    return 0xFF;
}

static void fdc_irq(bool level)
{
    pcw.fdc_int = level;
    if (!level) {
        pcw.fdc_seen = false;
        pcw.fdc_to_cpu = false;
        update_int();
    }
}

/* ---- I/O: only the port's low byte is decoded ---- */

/* Ports F4 and F8 in: the 300 Hz count (bits 0-3), 50 Hz (bit 4, as
 * JOYCE has it: John Elliott's notes say 1 is 60 Hz, but CP/M shows its 32
 * lines with it set), the FDC's interrupt (5), the flyback (6)
 */
static uint8_t system_in(int at)
{
    int line = (pcw.t + at) / PCW_LINE_T;
    return (pcw.timer_count & 0x0F) | 0x10 | (pcw.fdc_int ? 0x20 : 0) | (line >= PCW_VISIBLE_LINES ? 0x40 : 0);
}

void (*pcw_io_trace)(bool out, uint8_t port, uint8_t v);

static uint8_t io_read(uint16_t port, int at);

static uint8_t PCW_HOT io_in(uint16_t port, int at)
{
    uint8_t v = io_read(port, at);
    if (__builtin_expect(pcw_io_trace != NULL, 0)) {
        pcw_io_trace(false, port, v);
    }
    return v;
}

static uint8_t PCW_HOT io_read(uint16_t port, int at)
{
    switch (port & 0xFF) {
    case 0x00:
        return upd765_status();
    case 0x01:
        return upd765_read();
    case 0x9F:                  /* Kempston joystick (active high: R, L, D, U, Fire) */
        return pcw.kempston & 0x1F;
    case 0xA0: {                /* AMX mouse X counter (signed delta, cleared on read) */
        int d = pcw.mouse_dx;
        if (d > 127) d = 127;
        if (d < -128) d = -128;
        pcw.mouse_dx -= d;
        return (uint8_t)(int8_t)d;
    }
    case 0xA1: {                /* AMX mouse Y counter (signed delta, cleared on read) */
        int d = pcw.mouse_dy;
        if (d > 127) d = 127;
        if (d < -128) d = -128;
        pcw.mouse_dy -= d;
        return (uint8_t)(int8_t)d;
    }
    case 0xA2:                  /* AMX mouse buttons (active low: bit 0 L, 1 M, 2 R) */
        return (uint8_t)(0xFFu & ~(((pcw.mouse_buttons & 1) ? 1u : 0u) |
                                   ((pcw.mouse_buttons & 4) ? 2u : 0u) |
                                   ((pcw.mouse_buttons & 2) ? 4u : 0u)));
    case 0xA3:                  /* AMX mouse control */
        return 0xFF;
    case 0xE0:                  /* CPS8256 Z80 DART Ch A data */
        if (s_ser_rx_n) {
            uint8_t b = s_ser_rx[s_ser_rx_rd];
            s_ser_rx_rd = (s_ser_rx_rd + 1) & 63;
            s_ser_rx_n--;
            return b;
        }
        return 0x00;
    case 0xE1: {                /* CPS8256 Z80 DART Ch A ctrl/status */
        uint8_t reg = s_dart_reg[0] & 7;
        s_dart_reg[0] = 0;
        if (reg == 0) {
            return (uint8_t)(0x2C | (s_ser_rx_n ? 0x01 : 0)); /* CTS | TX empty | DCD | RX avail */
        }
        return reg == 1 ? 0x01 : 0x00;  /* RR1: all sent */
    }
    case 0xE2:                  /* CPS8256 Z80 DART Ch B data */
        return 0x00;
    case 0xE3: {                /* CPS8256 Z80 DART Ch B ctrl/status */
        uint8_t reg = s_dart_reg[1] & 7;
        s_dart_reg[1] = 0;
        return reg == 0 ? 0x2C : reg == 1 ? 0x01 : 0x00;
    }
    case 0xE5:                  /* CPS8256 Centronics parallel status: SELECT high, BUSY/PE low */
        return 0x10;
    case 0xE6: case 0xE7:       /* CPS8256 baud / CTC */
        return s_cps_baud[port & 1];
    case 0xF4: {
        uint8_t v = system_in(at);
        pcw.timer_count = 0;
        return v;
    }
    case 0xF8:
        return system_in(at);
    case 0xFC: case 0xFD:       /* the printer's controller */
        return pcw.daisy ? daisy_in(port) : matrix_in(port);
    default:
        return 0xFF;
    }
}

/* Port F8 out: the system's commands */
static void system_out(uint8_t v, int at)
{
    switch (v) {
    case 0:                     /* the boot program's end: done in boot() */
        break;
    case 1:                     /* restart */
        pcw.reset_pending = true;
        break;
    case 2: case 3: case 4:     /* the FDC's interrupt: NMI, INT, nowhere */
        pcw.fdc_mode = v;
        update_int();
        break;
    case 5:                     /* terminal count */
        upd765_tc();
        break;
    case 6:                     /* (its end: nothing to do) */
        break;
    case 7: case 8:
        pcw.video_on = v == 7;
        break;
    case 9: case 10:
        upd765_motor(v == 9);
        break;
    case 11: case 12:
        pcw.beep = v == 11;
        sound_beep(pcw.beep, pcw.frame_t0 + pcw.t + at);
        break;
    default:
        break;
    }
}

static void PCW_HOT io_out(uint16_t port, uint8_t v, int at)
{
    if (__builtin_expect(pcw_io_trace != NULL, 0)) {
        pcw_io_trace(true, port, v);
    }
    switch (port & 0xFF) {
    case 0x01:
        upd765_write(v);
        break;
    case 0xE0:                  /* CPS8256 Z80 DART Ch A TX data */
        if (s_serial_tx) {
            s_serial_tx(s_serial_ctx, v);
        }
        break;
    case 0xE1:                  /* CPS8256 Z80 DART Ch A ctrl */
        if (s_dart_reg[0] == 0) {
            s_dart_reg[0] = v & 7;
        } else {
            s_dart_reg[0] = 0;
        }
        break;
    case 0xE2:                  /* CPS8256 Z80 DART Ch B data */
        break;
    case 0xE3:                  /* CPS8256 Z80 DART Ch B ctrl */
        if (s_dart_reg[1] == 0) {
            s_dart_reg[1] = v & 7;
        } else {
            s_dart_reg[1] = 0;
        }
        break;
    case 0xE4:                  /* CPS8256 Centronics parallel data */
        pcw_printer_byte(v);
        break;
    case 0xE6: case 0xE7:       /* CPS8256 baud / CTC */
        s_cps_baud[port & 1] = v;
        break;
    case 0xF0: case 0xF1: case 0xF2: case 0xF3:
        pcw.page[port & 3] = v;
        mem_update();
        break;
    case 0xF4:
        pcw.lock = v;
        mem_update();
        break;
    case 0xF5:
        pcw.roller = v;
        break;
    case 0xF6:
        pcw.origin = v;
        break;
    case 0xF7:
        pcw.video = v;
        break;
    case 0xF8:
        system_out(v, at);
        break;
    case 0xFC: case 0xFD:       /* the printer's controller */
        if (pcw.daisy) {
            daisy_out(port, v);
            update_int();
        } else {
            matrix_out(port, v);
        }
        break;
    default:
        break;
    }
}

/* ---- The boot ----
 *
 * The boot program's work (Jacob Nevins' trace of a PCW8512): blocks 0-3
 * at 0000h-FFFFh, the drive motors on, track 0's first sector (C0 H0 R1,
 * 512 bytes) of the disk in A: at F000h, run from F010h (after the disc's
 * 16-byte format record) with the stack at FFF0h, under the keyboard. A
 * dot-matrix PCW boots a sector whose bytes add up to FFh (mod 256), the
 * 9512 (its own boot program, for the daisy wheel) one adding up to 01h;
 * with no such disk it waits, as the real one does (it beeps after ~100 s).
 */
static bool boot(void)
{
    uint8_t sector[512];
    if (!upd765_disk_read(0, 0, 0, 1, 0, sector, sizeof(sector))) {
        return false;
    }
    uint8_t sum = 0;
    for (size_t i = 0; i < sizeof(sector); i++) {
        sum += sector[i];
    }
    if (sum != pcw.boot_sum) {
        static uint8_t told;
        if (told != sum + 1) {
            PCW_LOG("the disk in A: is no boot disk for this PCW (its boot sector adds up to %02X, not %02X)", sum,
                    pcw.boot_sum);
            told = sum + 1;
        }
        return false;
    }
    for (int i = 0; i < 4; i++) {
        pcw.page[i] = 0x80 | i;
    }
    mem_update();
    memcpy(pcw_block(3) + 0x3000, sector, sizeof(sector));
    upd765_motor(true);
    z80.sp.w = 0xFFF0;
    z80.pc.w = 0xF010;
    return true;
}

/* ---- Running ---- */

void pcw_reset(void)
{
    z80_reset();
    memset(pcw.page, 0, sizeof(pcw.page));
    pcw.page[0] = 0x80;
    pcw.page[1] = 0x81;
    pcw.page[2] = 0x82;
    pcw.page[3] = 0x83;
    pcw.lock = 0xF1;            /* every slot locked (see Memory) */
    pcw.timer_count = 0;
    pcw.timer_int = false;
    pcw.fdc_int = false;
    pcw.fdc_seen = false;
    pcw.fdc_to_cpu = false;
    pcw.nmi_line = false;
    pcw.tick_phase = 0;
    pcw.fdc_mode = 4;
    pcw.t = 0;
    pcw.next_tick = 0;
    pcw.carry = 0;
    pcw.beep = false;
    sound_beep(false, pcw.frame_t0);
    video_reset();
    daisy_reset();
    matrix_reset();
    upd765_motor(false);
    upd765_reset();
    input_reset();
    mem_update();
    update_int();
    pcw.waiting = true;
}

/* ---- The debugger (emudbg.h) ---- */

static emudbg_cpu_t s_dbg_cpus[] = {
    { .name = "Z80", .arch = &emudbg_arch_z80 },
};

static void dbg_where(char *buf, size_t len)
{
    snprintf(buf, len, "frame %lu", (unsigned long)pcw.frames);
}

static void dbg_screen(int *width, int *height)
{
    *width = PCW_SCREEN_WIDTH;
    *height = PCW_SCREEN_HEIGHT;
}

static emudbg_machine_t s_dbg = {
    .name = "Amstrad PCW",
    .cpus = s_dbg_cpus,
    .cpu_count = 1,
    .where = dbg_where,
    .reset = pcw_reset,
    .screen = dbg_screen,
    .render_line = pcw_render_line_rgb565,
    .type = pcw_type,
};

bool pcw_init(const pcw_config_t *config)
{
    memset(&pcw, 0, sizeof(pcw));
    pcw.cfg = *config;
    uint32_t blocks = config->ram_size / PCW_BLOCK_SIZE;
    if (config->ram == NULL || blocks < 8 || (blocks & (blocks - 1))) {
        return false;
    }
    pcw.block_mask = blocks - 1;
    memset(config->ram, 0, config->ram_size);
    static const z80_bus_t bus = { .in = io_in, .out = io_out, .int_ack = int_ack };
    z80_set_bus(&bus);
    pcw_model_t m = config->model;
    bool nines = m >= PCW_MODEL_9256;
    bool d35 = m == PCW_MODEL_9256 || m == PCW_MODEL_9512P || m == PCW_MODEL_PCW10;
    pcw.daisy = m == PCW_MODEL_9512 || m == PCW_MODEL_9512P;
    pcw.white = nines;
    pcw.boot_sum = pcw.daisy ? 0x01 : 0xFF;
    /* The drives: on the 8256 and 8512 A: is a 3" 40-track, single-sided
     * one (unless wide_a is set for a Gotek-modified 8000), B: the 8512's
     * 80-track, two-sided CF2DD; on the 9512 both are 80-track, two-sided
     * 3" ones, on the 9256 / 9512+ / PCW10 3.5" ones (their track 0 signal
     * only while the motor turns) with the later unit decoding. Ready only
     * while the motor turns (on every PCW).
     */
    static upd765_wiring_t wiring;
    wiring = (upd765_wiring_t){
        .irq = fdc_irq,
        .exec_int = true,
        .wide_drives = (nines || config->wide_a) ? 0x03 : 0x02,
        .ready_motor = true,
        .motor_track0 = d35 ? 0x03 : 0,
        .pcw_units = d35,
    };
    upd765_wire(&wiring);
    upd765_set_creator("esp32pcw");
    sound_init();
    pcw_reset();
    emudbg_set_machine(&s_dbg);
    return true;
}

void PCW_HOT pcw_run_frame(void)
{
    if (pcw.reset_pending) {
        pcw.reset_pending = false;
        pcw_reset();
    }
    input_frame();
    if (pcw.waiting && boot()) {
        pcw.waiting = false;
    }
    if (!pcw.waiting) {
        int t = pcw.carry;
        while (t < PCW_FRAME_T) {
            while (t >= pcw.next_tick) {
                gate_array_tick();
                pcw.next_tick += pcw.tick_phase == 0 ? PCW_TICK_T - 2 * (PCW_TICK_T / 3) : PCW_TICK_T / 3;
            }
            pcw.t = t;
            t += z80_step();
        }
        pcw.carry = t - PCW_FRAME_T;
        pcw.next_tick -= PCW_FRAME_T;
    }
    pcw.t = 0;
    pcw.frame_t0 += PCW_FRAME_T;
    sound_frame_end(pcw.frame_t0);
    upd765_frame();
    pcw.frames++;
}

void pcw_get_status(pcw_status_t *s)
{
    s->frames = pcw.frames;
    s->pc = z80.pc.w;
    s->waiting = pcw.waiting;
    s->im = z80.im;
    s->ei = z80.iff1;
    memcpy(s->page, pcw.page, sizeof(s->page));
    s->lock = pcw.lock;
    s->roller = pcw.roller;
    s->origin = pcw.origin;
    s->video = pcw.video;
    s->video_on = pcw.video_on;
    s->fdc_mode = pcw.fdc_mode;
    s->beep = pcw.beep;
    s->nmis = pcw.nmis;
    s->daisy = pcw.daisy;
    s->daisy_commands = s->daisy_chars = 0;
    s->daisy_ints = false;
    if (pcw.daisy) {
        daisy_status(s);
    }
    s->matrix_lines = pcw.daisy ? 0 : matrix_lines();
}

pcw_model_t pcw_model(void)
{
    return pcw.cfg.model;
}

void pcw_kempston(uint8_t bits)
{
    pcw.kempston = bits & 0x1F;
}

void pcw_mouse(int dx, int dy, uint8_t buttons)
{
    pcw.mouse_dx += dx;
    pcw.mouse_dy += dy;
    pcw.mouse_buttons = buttons;
}

void pcw_set_printer(void (*out)(void *ctx, uint8_t byte), void *ctx)
{
    s_printer_out = out;
    s_printer_ctx = ctx;
}

void pcw_printer_byte(uint8_t byte)
{
    if (s_printer_out) {
        s_printer_out(s_printer_ctx, byte);
    }
}

void pcw_set_serial(void (*tx)(void *ctx, uint8_t byte), void *ctx)
{
    s_serial_tx = tx;
    s_serial_ctx = ctx;
}

void pcw_serial_rx(uint8_t byte)
{
    if (s_ser_rx_n < 64) {
        s_ser_rx[(s_ser_rx_rd + s_ser_rx_n) & 63] = byte;
        s_ser_rx_n++;
    }
}
