/*
 * Desktop build of the PCW core, for testing without the board:
 *
 *   pcw_host <8256|8512|9256|9512> [frames] [out.ppm]
 *
 * No ROMs: it boots from the disk in A:.
 *
 * Environment:
 *   PCW_DISKA, PCW_DISKB    disk images in A: and B: (they get written: use copies)
 *   PCW_SCRIPT=<file>       lines "<frame> <command>":
 *                             type <text>          type it (\n for RETURN)
 *                             key <n> 0|1          PCW key number down / up
 *                             shot <file.ppm>      screenshot
 *                             insert <d> <path>    disk into drive d (0 A:, 1 B:)
 *                             eject <d>
 *                             peek <hex addr>      print the byte there
 *                             reset
 *   PCW_STATUS=<n>          print the PC and the video registers every n frames
 *   PCW_TRACE=<pc>[:<n>[:<frame>]]  disassemble n instructions from when PC is
 *                           reached (from that frame on)
 *   PCW_PCHIST=<from>:<to>  the 40 PCs run most in those frames
 *   PCW_IO                  print the port accesses (not the status polls, not
 *                           the FDC's data bytes)
 *   PCW_NEWDISK=<path>      make a blank 180 KB disk first (PCW_NEWDISK720: 720 KB)
 *   PCW_WAV=<file>          record the sound (stereo WAV)
 *   PCW_QUIET               no summary
 *   PCW_DEBUG=<port>        serve the debugger (esp32emu's docs/debugger.md) on
 *                           127.0.0.1:<port> and run in real time until killed
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "emudbg.h"
#include "pcw.h"
#include "z80.h"

static void write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", PCW_SCREEN_WIDTH, PCW_SCREEN_HEIGHT * 2);
    uint16_t line[PCW_SCREEN_WIDTH];
    uint8_t rgb[PCW_SCREEN_WIDTH * 3];
    for (int y = 0; y < PCW_SCREEN_HEIGHT; y++) {
        pcw_render_line_rgb565(y, line);
        for (int x = 0; x < PCW_SCREEN_WIDTH; x++) {
            uint16_t c = line[x];
            rgb[x * 3] = ((c >> 11) & 31) * 255 / 31;
            rgb[x * 3 + 1] = ((c >> 5) & 63) * 255 / 63;
            rgb[x * 3 + 2] = (c & 31) * 255 / 31;
        }
        fwrite(rgb, 1, sizeof(rgb), f);
        fwrite(rgb, 1, sizeof(rgb), f);
    }
    fclose(f);
    printf("host: screenshot %s\n", path);
}

/* ---- Tracing ---- */

static uint16_t s_trace_pc;
static int s_trace_left;
static bool s_tracing, s_trace_on;
static int s_frame, s_trace_frame;

static uint32_t *s_pchist;
static int s_pchist_from, s_pchist_to;

static void pchist_print(void)
{
    for (int n = 0; n < 40; n++) {
        int best = -1;
        for (int pc = 0; pc < 65536; pc++) {
            if (s_pchist[pc] && (best < 0 || s_pchist[pc] > s_pchist[best])) {
                best = pc;
            }
        }
        if (best < 0) {
            break;
        }
        printf("  pc %04X %u\n", best, s_pchist[best]);
        s_pchist[best] = 0;
    }
}

void z80_host_hook(void)
{
    if (s_pchist && s_frame >= s_pchist_from && s_frame < s_pchist_to) {
        s_pchist[z80.pc.w]++;
    }
    if (!s_trace_on || s_frame < s_trace_frame) {
        return;
    }
    if (!s_tracing && z80.pc.w == s_trace_pc && s_trace_left > 0) {
        s_tracing = true;
    }
    if (s_tracing) {
        char buf[64];
        z80_disassemble(z80.pc.w, buf, sizeof(buf));
        printf("  %04X  %-20s AF=%04X BC=%04X DE=%04X HL=%04X IX=%04X SP=%04X\n", z80.pc.w, buf,
               z80.af.w, z80.bc.w, z80.de.w, z80.hl.w, z80.ix.w, z80.sp.w);
        if (--s_trace_left <= 0) {
            s_tracing = false;
        }
    }
}

/* ---- Port accesses (PCW_IO): all but the polls of the FDC's status and
 * of ports F4 and F8, and the FDC's data bytes in its execution phase
 */
extern void (*pcw_io_trace)(bool out, uint8_t port, uint8_t v);

static void io_trace(bool out, uint8_t port, uint8_t v)
{
    if (!out && (port == 0x00 || port == 0xF4 || port == 0xF8)) {
        return;
    }
    if (port == 0x01 && (upd765_status() & 0x20)) {
        return;
    }
    pcw_status_t s;
    pcw_get_status(&s);
    printf("  io %6u %04X %s %02X %02X\n", s.frames, z80.pc.w, out ? "out" : "in ", port, v);
}

/* ---- Script ---- */

typedef struct {
    uint32_t frame;
    char cmd[16];
    char arg[512];
} line_t;

static line_t *s_script;
static int s_lines, s_next;

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "no script %s\n", path);
        exit(1);
    }
    s_script = calloc(4096, sizeof(line_t));
    char buf[600];
    while (s_lines < 4096 && fgets(buf, sizeof(buf), f)) {
        line_t *l = &s_script[s_lines];
        int at = 0;
        if (buf[0] == '#' || sscanf(buf, "%u %15s %n", &l->frame, l->cmd, &at) < 2) {
            continue;
        }
        snprintf(l->arg, sizeof(l->arg), "%s", buf + at);
        l->arg[strcspn(l->arg, "\r\n")] = 0;
        s_lines++;
    }
    fclose(f);
}

/* "\n" in the text is RETURN */
static void unescape(char *s)
{
    char *d = s;
    for (; *s; s++) {
        if (s[0] == '\\' && s[1] == 'n') {
            *d++ = '\n';
            s++;
        } else {
            *d++ = *s;
        }
    }
    *d = 0;
}

static void run_script(uint32_t frame)
{
    while (s_next < s_lines && s_script[s_next].frame <= frame) {
        line_t *l = &s_script[s_next++];
        if (strcmp(l->cmd, "type") == 0) {
            unescape(l->arg);
            pcw_type(l->arg);
        } else if (strcmp(l->cmd, "key") == 0) {
            unsigned key = 0, down = 0;
            sscanf(l->arg, "%u %u", &key, &down);
            pcw_key(key, down);
        } else if (strcmp(l->cmd, "shot") == 0) {
            write_ppm(l->arg);
        } else if (strcmp(l->cmd, "insert") == 0) {
            int d = 0, at = 0;
            sscanf(l->arg, "%d %n", &d, &at);
            if (!pcw_disk_insert(d, l->arg + at)) {
                printf("host: can't insert %s\n", l->arg + at);
            }
        } else if (strcmp(l->cmd, "eject") == 0) {
            pcw_disk_eject(atoi(l->arg));
        } else if (strcmp(l->cmd, "peek") == 0) {
            unsigned a = 0;
            sscanf(l->arg, "%x", &a);
            printf("host: frame %u: %04Xh = %02Xh\n", frame, a, pcw_peek(a));
        } else if (strcmp(l->cmd, "reset") == 0) {
            pcw_reset();
        } else {
            printf("host: unknown script command %s\n", l->cmd);
        }
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <8256|8512|9256|9512> [frames] [out.ppm]\n", argv[0]);
        return 1;
    }
    static const char *const names[PCW_MODEL_COUNT] = { "8256", "8512", "9256", "9512", "9512+", "pcw10" };
    int model = -1;
    for (int i = 0; i < PCW_MODEL_COUNT; i++) {
        if (strcmp(argv[1], names[i]) == 0) {
            model = i;
        }
    }
    if (model < 0) {
        fprintf(stderr, "unknown model %s\n", argv[1]);
        return 1;
    }
    int frames = argc > 2 ? atoi(argv[2]) : 500;
    const char *out = argc > 3 ? argv[3] : NULL;
    uint32_t ram = pcw_model_ram_kb(model) * 1024;
    pcw_config_t cfg = { .model = model, .ram = malloc(ram), .ram_size = ram, .wide_a = getenv("PCW_WIDE_A") != NULL };
    FILE *wav = getenv("PCW_WAV") ? fopen(getenv("PCW_WAV"), "wb") : NULL;
    if (wav) {
        pcw_audio_enable(true);
        fseek(wav, 44, SEEK_SET);
    }
    if (!pcw_init(&cfg)) {
        fprintf(stderr, "pcw_init failed\n");
        return 1;
    }
    const char *big = getenv("PCW_NEWDISK720");
    if (big && !pcw_disk_create(big, 737280)) {
        fprintf(stderr, "can't make %s\n", big);
    }
    if (getenv("PCW_NEWDISK") && !pcw_disk_create(getenv("PCW_NEWDISK"), 184320)) {
        fprintf(stderr, "can't make %s\n", getenv("PCW_NEWDISK"));
    }
    for (int d = 0; d < PCW_DRIVES; d++) {
        const char *path = getenv(d ? "PCW_DISKB" : "PCW_DISKA");
        if (path && !pcw_disk_insert(d, path)) {
            fprintf(stderr, "can't insert %s\n", path);
        }
    }
    if (getenv("PCW_SCRIPT")) {
        load_script(getenv("PCW_SCRIPT"));
    }
    const char *tr = getenv("PCW_TRACE");
    if (tr) {
        unsigned pc = 0;
        s_trace_left = 200;
        sscanf(tr, "%x:%d:%d", &pc, &s_trace_left, &s_trace_frame);
        s_trace_pc = pc;
        s_trace_on = true;
    }
    if (getenv("PCW_IO")) {
        pcw_io_trace = io_trace;
    }
    if (getenv("PCW_PCHIST") && sscanf(getenv("PCW_PCHIST"), "%d:%d", &s_pchist_from, &s_pchist_to) == 2) {
        s_pchist = calloc(65536, sizeof(uint32_t));
    }
    emudbg_host_run("PCW_DEBUG", pcw_run_frame, 50);
    int status_every = getenv("PCW_STATUS") ? atoi(getenv("PCW_STATUS")) : 0;
    uint32_t wav_frames = 0;

    clock_t start = clock();
    for (int f = 0; f < frames; f++) {
        s_frame = f;
        run_script(f);
        pcw_run_frame();
        if (wav) {
            int16_t buf[1024 * 2];
            int n;
            while ((n = pcw_audio_render(buf, 1024)) > 0) {
                fwrite(buf, 4, n, wav);
                wav_frames += n;
            }
        }
        if (status_every && (f + 1) % status_every == 0) {
            pcw_status_t s;
            pcw_get_status(&s);
            printf("frame %d: PC %04Xh%s pages %02X %02X %02X %02X roller %02X origin %02X F7 %02X fdc %u\n",
                   f + 1, s.pc, s.waiting ? " (waiting for a boot disk)" : "", s.page[0], s.page[1], s.page[2],
                   s.page[3], s.roller, s.origin, s.video, s.fdc_mode);
        }
    }
    double secs = (double)(clock() - start) / CLOCKS_PER_SEC;
    if (pcw_disk_dirty()) {
        pcw_disk_flush();
    }
    if (!getenv("PCW_QUIET")) {
        pcw_status_t s;
        pcw_get_status(&s);
        printf("%d frames in %.2f s (%.0f%% of real time), PC %04Xh%s\n", frames, secs,
               frames / 50.08 / secs * 100, s.pc, s.waiting ? ", waiting for a boot disk" : "");
        pcw_disk_status_t ds;
        pcw_disk_status(&ds);
        for (int d = 0; d < PCW_DRIVES; d++) {
            if (pcw_disk_path(d)) {
                printf("drive %c: %u sectors read, %u written\n", 'A' + d, ds.reads[d], ds.writes[d]);
            }
            uint64_t free_bytes, size;
            if (pcw_disk_space(d, &free_bytes, &size)) {
                printf("%c: %llu bytes free of %llu\n", 'A' + d, (unsigned long long)free_bytes,
                       (unsigned long long)size);
            }
        }
        if (s.nmis) {
            printf("NMIs (the FDC's): %u\n", s.nmis);
        }
        if (s.matrix_lines || s.daisy_chars) {
            printf("printer: %u lines (dot matrix), %u characters (daisy wheel)\n", s.matrix_lines, s.daisy_chars);
        }
    }
    if (s_pchist) {
        pchist_print();
    }
    if (out) {
        write_ppm(out);
    }
    if (wav) {
        uint32_t data = wav_frames * 4, rate = PCW_AUDIO_HZ, bytes = rate * 4;
        uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\x01\0\x02\0........\x04\0\x10\0data....";
        uint32_t riff = 36 + data;
        memcpy(h + 4, &riff, 4);
        memcpy(h + 24, &rate, 4);
        memcpy(h + 28, &bytes, 4);
        memcpy(h + 40, &data, 4);
        fseek(wav, 0, SEEK_SET);
        fwrite(h, 1, 44, wav);
        fclose(wav);
    }
    return 0;
}
