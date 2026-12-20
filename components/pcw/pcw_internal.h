/*
 * Between the PCW core's modules.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "pcw.h"
#include "z80.h"

/* Code on the emulation's hot path */
#define PCW_HOT     Z80_HOT

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
#define PCW_LOG(fmt, ...)   ESP_LOGI("pcw", fmt, ##__VA_ARGS__)
/* The core's buffers in PSRAM (plain malloc() would take internal RAM) */
#define pcw_malloc(n)       heap_caps_malloc((n), MALLOC_CAP_SPIRAM)
#else
#include <stdio.h>
#include <stdlib.h>
#define PCW_LOG(fmt, ...)   printf("pcw: " fmt "\n", ##__VA_ARGS__)
#define pcw_malloc(n)       malloc(n)
#endif

/* The gate array's ticks, 900 a second (4437.3 T-states: 4437, 4437,
 * 4438); every third is the 300 Hz timer's, every 52 lines, 6 a frame
 */
#define PCW_TICK_T          (52 * PCW_LINE_T)
/* Lines of the frame the picture takes; the flyback is the rest */
#define PCW_VISIBLE_LINES   256

/* ---- pcw.c: the machine ---- */

typedef struct {
    pcw_config_t cfg;
    uint32_t block_mask;        /* blocks - 1 */

    /* The model's */
    bool daisy;                 /* the 9512's daisy-wheel printer controller */
    bool white;                 /* the 9000s' white screen */
    uint8_t boot_sum;           /* a boot sector's bytes add up to this */

    /* Memory map */
    uint8_t page[4];            /* ports F0-F3 */
    uint8_t lock;               /* port F4 */

    /* Video */
    uint8_t roller;             /* F5 */
    uint8_t origin;             /* F6 */
    uint8_t video;              /* F7 */
    bool video_on;              /* F8 7 / 8 */

    /* Interrupts */
    uint8_t timer_count;        /* 300 Hz ticks since F4 was read, up to 15 */
    bool timer_int;             /* the timer's interrupt, until acknowledged */
    bool fdc_int;               /* the FDC's INT pin (port F8's bit 5) */
    bool fdc_seen;              /* ... found by a 900 Hz tick */
    bool fdc_to_cpu;            /* ... passed on to the Z80 at the next */
    bool nmi_line;              /* passed on as the NMI (F8 2): its edges */
    uint8_t tick_phase;         /* 900 Hz ticks to the next 300 Hz one */
    uint8_t fdc_mode;           /* F8 2 NMI, 3 INT, 4 ignored */
    uint32_t nmis;

    /* Time: T-states into the frame where the current instruction began,
     * the next timer tick, the frame's start since power-on
     */
    int t;
    int next_tick;
    int carry;
    uint64_t frame_t0;
    uint32_t frames;

    bool beep;
    bool waiting;               /* for a boot disk in A: */
    bool reset_pending;

    /* Kempston joystick (9Fh) and AMX mouse (A0h-A3h) */
    uint8_t kempston;
    int mouse_dx, mouse_dy;
    uint8_t mouse_buttons;
} pcw_t;

extern pcw_t pcw;

/* Every port access as it happens (NULL: none; the host build's PCW_IO) */
extern void (*pcw_io_trace)(bool out, uint8_t port, uint8_t v);

/* The RAM of block n (masked to the RAM there is) */
static inline uint8_t *pcw_block(unsigned n)
{
    return pcw.cfg.ram + (n & pcw.block_mask) * PCW_BLOCK_SIZE;
}

/* ---- matrix.c: the dot-matrix printer's controller ---- */

void matrix_reset(void);
uint8_t matrix_in(uint16_t port);       /* FCh, FDh */
void matrix_out(uint16_t port, uint8_t v);
uint32_t matrix_lines(void);            /* lines printed */

/* ---- daisy.c: the 9512's daisy-wheel printer controller ---- */

void daisy_reset(void);
uint8_t daisy_in(uint16_t port);        /* 00FCh, 01FCh, 00FDh */
void daisy_out(uint16_t port, uint8_t v);
bool daisy_int(void);                   /* its interrupt line */
void daisy_status(pcw_status_t *s);
void pcw_printer_byte(uint8_t byte);

/* ---- video.c ---- */

void video_reset(void);

/* ---- sound.c: the beeper ---- */

void sound_init(void);
void sound_beep(bool on, uint64_t t);   /* at T-state t since power-on */
void sound_frame_end(uint64_t t);       /* the frame's end */

/* ---- input.c ---- */

void input_reset(void);
void input_frame(void);                 /* the queue, typing; the keyboard's 16 bytes into block 3 */
