/*
 * The screen: 720 x 256 pixels, one bit each, from anywhere in the first
 * 128 KB of RAM.
 *
 * Port F5 puts the "Roller-RAM" (256 little-endian words, one a line) at
 * block (bits 7-5) * 16 KB + (bits 4-0) * 512; port F6 says which of its
 * lines is the screen's first (a scroll). Each word: the block in bits
 * 15-13, the line's place in it in bits 12-0, coded: (w & 7) + 2 * (w &
 * 1FF8h). A line is 90 bytes 8 apart (so 8 lines interleave, as a text
 * row's), the leftmost pixel bit 7. Port F7: bit 7 inverse video, bit 6
 * shown (blank without it); F8 8 turns the video controller off.
 */
#include <string.h>
#include "pcw_internal.h"

#define RGB565(r, g, b)     ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

/* The 8000s' green screen, the 9000s' white one */
#define GREEN       RGB565(0x40, 0xFF, 0x40)
#define WHITE       RGB565(0xE8, 0xEC, 0xF0)
#define PAPER       RGB565(0x00, 0x00, 0x00)

#define VIDEO_MASK  0x1FFFF             /* the first 128 KB */

void video_reset(void)
{
    pcw.roller = 0;
    pcw.origin = 0;
    pcw.video = 0;
    pcw.video_on = true;
}

static inline bool shown(void)
{
    return pcw.video_on && (pcw.video & 0x40);
}

/* Where screen line y's bytes begin */
static inline uint32_t line_address(int y)
{
    const uint8_t *ram = pcw.cfg.ram;
    uint32_t roller = ((uint32_t)(pcw.roller >> 5) << 14) | ((uint32_t)(pcw.roller & 0x1F) << 9);
    uint32_t r = roller + ((uint32_t)((y + pcw.origin) & 0xFF) << 1);
    uint16_t w = ram[r & VIDEO_MASK] | ram[(r + 1) & VIDEO_MASK] << 8;
    return ((uint32_t)(w >> 13) << 14) | (w & 7) | ((uint32_t)(w & 0x1FF8) << 1);
}

void pcw_render_line_rgb565(int y, uint16_t *dst)
{
    if (y < 0 || y >= PCW_SCREEN_HEIGHT || !shown()) {
        for (int x = 0; x < PCW_SCREEN_WIDTH; x++) {
            dst[x] = PAPER;
        }
        return;
    }
    bool inverse = pcw.video & 0x80;
    uint16_t ink = pcw.white ? WHITE : GREEN;
    uint16_t colour[2] = { inverse ? ink : PAPER, inverse ? PAPER : ink };
    const uint8_t *ram = pcw.cfg.ram;
    uint32_t a = line_address(y);
    for (int i = 0; i < PCW_SCREEN_WIDTH / 8; i++, a += 8) {
        uint8_t b = ram[a & VIDEO_MASK];
        for (int bit = 7; bit >= 0; bit--) {
            *dst++ = colour[(b >> bit) & 1];
        }
    }
}

/* FNV-1a over the bytes shown (23 KB), the registers that place them */
uint32_t pcw_screen_signature(void)
{
    uint32_t h = 2166136261u;
    h = (h ^ pcw.roller) * 16777619u;
    h = (h ^ pcw.origin) * 16777619u;
    h = (h ^ (shown() ? pcw.video : 0x100)) * 16777619u;
    if (!shown()) {
        return h;
    }
    const uint8_t *ram = pcw.cfg.ram;
    for (int y = 0; y < PCW_SCREEN_HEIGHT; y++) {
        uint32_t a = line_address(y);
        h = (h ^ a) * 16777619u;
        for (int i = 0; i < PCW_SCREEN_WIDTH / 8; i++, a += 8) {
            h = (h ^ ram[a & VIDEO_MASK]) * 16777619u;
        }
    }
    return h ^ (h >> 16);
}
