/*
 * Amstrad PCW 8256, 8512, 9256 and 9512.
 *
 * A Z80 at 4 MHz (T-states, no wait states), 256 or 512 KB of RAM in 16 KB
 * blocks paged in through ports F0-F3 (the PCW's "extended" paging and the
 * CPC-style one with F4's locks), the 720 x 256 monochrome screen whose
 * lines the "Roller-RAM" table points at, the 300 Hz timer interrupt, the
 * uPD765A in non-DMA mode with its interrupt and terminal count on port
 * F8, the beeper, the keyboard as 16 bytes at the top of memory block 3, a
 * printer controller that takes everything and prints nothing (the
 * dot-matrix one, or the 9512's daisy-wheel one). The 9000s: 720 KB drives
 * in A: (the 9256's 3.5" with the later floppy wiring), a white screen.
 *
 * No ROM: on a PCW the printer controller feeds the Z80 a 256-byte boot
 * program that loads track 0's first sector of the disk in A: to F000h and
 * runs it from F010h. That is done here (pcw.c, boot()); the boot sector
 * then loads the rest itself.
 *
 * Platform independent: the caller provides the RAM and drives the
 * emulation one video frame (312 lines of 64 us, 50.08 Hz) at a time.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "upd765.h"

typedef enum {
    PCW_MODEL_8256,             /* 256 KB, A: 3" 180 KB, the dot-matrix printer */
    PCW_MODEL_8512,             /* 512 KB, B: 3" 720 KB too */
    PCW_MODEL_9256,             /* 256 KB, 3.5" 720 KB drives, the later floppy wiring, a white screen */
    PCW_MODEL_9512,             /* 512 KB, 3" 720 KB drives, the daisy-wheel printer, a white screen */
    PCW_MODEL_9512P,            /* 512 KB, 3.5" 720 KB drives (9256 wiring), daisy-wheel printer, white screen */
    PCW_MODEL_PCW10,            /* 512 KB, 3.5" 720 KB drives (9256 wiring), dot-matrix printer, white screen */
    PCW_MODEL_COUNT
} pcw_model_t;

/* The model's RAM in KB */
static inline uint32_t pcw_model_ram_kb(pcw_model_t m)
{
    return m == PCW_MODEL_8256 || m == PCW_MODEL_9256 ? 256 : 512;
}

/* The screen: 720 x 256, each pixel twice as high as wide (the board
 * doubles the lines)
 */
#define PCW_SCREEN_WIDTH        720
#define PCW_SCREEN_HEIGHT       256
#define PCW_SCREEN_HZ           50

#define PCW_CLOCK_HZ            4000000
#define PCW_LINE_T              256                     /* 64 us */
#define PCW_LINES               312
#define PCW_FRAME_T             (PCW_LINES * PCW_LINE_T)  /* 79872: 50.08 Hz */

#define PCW_BLOCK_SIZE          16384
#define PCW_RAM_MAX             (512 * 1024)
#define PCW_DRIVES              UPD765_DRIVES           /* A: and B: */

typedef struct {
    pcw_model_t model;
    uint8_t *ram;               /* ram_size bytes */
    uint32_t ram_size;          /* 256 or 512 KB */
    bool wide_a;                /* 80-track A: on an 8256/8512 (Gotek-modified) */
} pcw_config_t;

typedef struct {
    uint32_t frames;
    uint16_t pc;
    bool waiting;               /* no boot disk in A: yet */
    /* For the web page (copies, read while the emulation runs): */
    uint8_t im;                 /* the Z80's interrupt mode */
    bool ei;                    /* ... and its interrupts enabled (IFF1) */
    uint8_t page[4];            /* ports F0-F3 */
    uint8_t lock;               /* port F4 (CPC-style paging) */
    uint8_t roller;             /* port F5: the Roller-RAM's place */
    uint8_t origin;             /* port F6: the screen's first line */
    uint8_t video;              /* port F7: bit 7 inverse, bit 6 shown */
    bool video_on;              /* F8 7 (on) / 8 (off) */
    uint8_t fdc_mode;           /* F8 2 NMI, 3 INT, 4 ignored */
    bool beep;
    uint32_t nmis;              /* NMIs given (the FDC's, F8 2) */
    /* the 9512's daisy-wheel controller */
    bool daisy;
    uint32_t daisy_commands;    /* commands taken */
    uint32_t daisy_chars;       /* characters it was asked to print */
    bool daisy_ints;            /* its interrupts enabled */
    uint32_t matrix_lines;      /* the dot-matrix printer: lines printed */
} pcw_status_t;

/* Set up the machine and cold-reset it. False if something is missing. */
bool pcw_init(const pcw_config_t *config);

/* Cold reset, as the power switch: it boots again from the disk in A: */
void pcw_reset(void);

/* Emulate one video frame */
void pcw_run_frame(void);

void pcw_get_status(pcw_status_t *status);
pcw_model_t pcw_model(void);

/* Memory as the CPU sees it now (no side effects) */
uint8_t pcw_peek(uint16_t address);

/* ---- Screen ---- */

/* Line y (0 .. PCW_SCREEN_HEIGHT - 1) as RGB565, PCW_SCREEN_WIDTH pixels */
void pcw_render_line_rgb565(int y, uint16_t *dst);

/* Changes when the picture does (reads the screen: core 0's presenter) */
uint32_t pcw_screen_signature(void);

/* ---- Sound: the beeper, 16-bit stereo ---- */

#define PCW_AUDIO_HZ            31250   /* a sample every 128 T-states */

void pcw_audio_enable(bool enable);
int pcw_audio_render(int16_t *dst, int frames);
int pcw_audio_pending(void);

/* ---- Kempston joystick (port 9Fh) and AMX mouse (ports A0h-A3h) ---- */
void pcw_kempston(uint8_t bits);                    /* bits 0..4: R, L, D, U, Fire */
void pcw_mouse(int dx, int dy, uint8_t buttons);    /* buttons: bit 0 L, 1 R, 2 M */

/* ---- Parallel printer (9512 cmd 0x04 & CPS8256 E4h) and CPS8256 serial (E0h-E1h) ---- */
void pcw_set_printer(void (*out)(void *ctx, uint8_t byte), void *ctx);
void pcw_set_serial(void (*tx)(void *ctx, uint8_t byte), void *ctx);
void pcw_serial_rx(uint8_t byte);

/* ---- Floppy disks: drives 0 (A:) and 1 (B:) ----
 *
 * The uPD765 and its DSK and extended DSK images are esp32emu's
 * (upd765.h). Not while pcw_run_frame() runs.
 */
bool pcw_disk_insert(int drive, const char *path);
void pcw_disk_eject(int drive);
static inline const char *pcw_disk_path(int drive) { return upd765_disk_path(drive); }
static inline bool pcw_disk_write_protected(int drive) { return upd765_disk_write_protected(drive); }
static inline bool pcw_disk_dirty(void) { return upd765_disk_dirty(); }
void pcw_disk_flush(void);

/* A disk's free space and size in bytes as CP/M counts them, from the
 * format its boot sector describes (the PCW's 180 KB one when it's blank),
 * worked out at insert, eject and flush; false when not known. Any task.
 */
bool pcw_disk_space(int drive, uint64_t *free_bytes, uint64_t *size);

/* A formatted blank disk, its format record in sector 1: `bytes` 184320,
 * the 180 KB format (40 tracks of 9 sectors, one side), or 737280, 720 KB
 * (80 tracks, two sides alternating); false for any other size
 */
bool pcw_disk_create(const char *path, uint32_t bytes);

typedef upd765_status_t pcw_disk_status_t;
static inline void pcw_disk_status(pcw_disk_status_t *status) { upd765_disk_status(status); }

/* ---- Keyboard: safe to call from another task ----
 *
 * PCW key number: the keyboard map's byte * 8 + bit (byte 0 is 3FF0h in
 * block 3; 0-87, as John Elliott's "PCW Hardware" lists them)
 */
enum {
    PCW_KEY_F3F4 = 0, PCW_KEY_KP0 = 1, PCW_KEY_F1F2 = 2, PCW_KEY_PASTE = 3,
    PCW_KEY_EXIT = 8, PCW_KEY_PTR = 9, PCW_KEY_CUT = 10, PCW_KEY_COPY = 11,
    PCW_KEY_UP = 14, PCW_KEY_LEFT = 15, PCW_KEY_RIGHT = 6,
    PCW_KEY_DEL_RIGHT = 16, PCW_KEY_RETURN = 18, PCW_KEY_SHIFT = 21, PCW_KEY_PLUS = 23,
    PCW_KEY_SPACE = 47, PCW_KEY_STOP = 66, PCW_KEY_TAB = 68, PCW_KEY_SHIFT_LOCK = 70,
    PCW_KEY_DEL_LEFT = 79, PCW_KEY_F5F6 = 80, PCW_KEY_EXTRA = 81, PCW_KEY_CAN = 82,
    PCW_KEY_MINUS = 83, PCW_KEY_F7F8 = 84, PCW_KEY_ENTER = 85, PCW_KEY_DOWN = 86,
    PCW_KEY_ALT = 87,
    PCW_KEYS = 88,
};
void pcw_key(uint8_t key, bool down);

/* Release all keys */
void pcw_keys_up(void);

/* The PCW key for an ASCII character, -1 if none; *shift if it needs SHIFT.
 * '\n' is RETURN.
 */
int pcw_ascii_key(char c, bool *shift);

/* Type text: one key every few frames, from the emulation, after what's
 * still being typed (256 characters waiting at most: the rest left out)
 */
void pcw_type(const char *text);
/* Whether a key of typed text is still to come or still down */
bool pcw_typing(void);
