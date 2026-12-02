/*
 * The beeper: port F8's 11 turns a fixed tone on, 12 off.
 *
 * The emulation queues each change with its time; the speaker's task
 * (pcw_audio_render) makes the samples up to the emulation's time, a
 * sample every 128 T-states (31250 Hz). The tone's pitch: JOYCE's, a
 * sixth of 25 kHz, not measured on a PCW.
 */
#include <string.h>
#include "pcw_internal.h"

#define T_PER_SAMPLE    (PCW_CLOCK_HZ / PCW_AUDIO_HZ)       /* 128 */
#define TONE_HZ         4167
#define LEVEL           5000
#define EVENTS          64          /* power of two */

typedef struct {
    uint64_t time;                  /* in samples */
    bool on;
} beep_event_t;

static struct {
    bool enabled;
    beep_event_t queue[EVENTS];
    volatile uint32_t head, tail;
    volatile uint64_t now;          /* samples the emulation has reached */
} snd;

/* The render side (the speaker's task) */
static struct {
    uint64_t pos;
    bool on;
    uint32_t phase;                 /* 16.16 of a period */
} ren;

void sound_beep(bool on, uint64_t t)
{
    if (!snd.enabled) {
        return;
    }
    uint32_t head = snd.head;
    if (head - __atomic_load_n(&snd.tail, __ATOMIC_ACQUIRE) >= EVENTS) {
        return;                     /* full: dropped */
    }
    snd.queue[head % EVENTS] = (beep_event_t){ t / T_PER_SAMPLE, on };
    __atomic_store_n(&snd.head, head + 1, __ATOMIC_RELEASE);
}

void sound_frame_end(uint64_t t)
{
    __atomic_store_n(&snd.now, t / T_PER_SAMPLE, __ATOMIC_RELEASE);
}

void sound_init(void)
{
    snd.head = snd.tail = 0;
    snd.now = 0;
    memset(&ren, 0, sizeof(ren));
}

static void render_span(int16_t *dst, int n)
{
    static const uint32_t step = (uint32_t)(((uint64_t)TONE_HZ << 16) / PCW_AUDIO_HZ);
    for (int i = 0; i < n; i++) {
        int16_t v = 0;
        if (ren.on) {
            v = (ren.phase & 0x8000) ? LEVEL : -LEVEL;
            ren.phase += step;
        }
        *dst++ = v;
        *dst++ = v;
    }
}

int pcw_audio_render(int16_t *dst, int frames)
{
    uint64_t limit = __atomic_load_n(&snd.now, __ATOMIC_ACQUIRE);
    if (ren.pos + frames > limit) {
        frames = limit > ren.pos ? limit - ren.pos : 0;
    }
    int done = 0;
    while (done < frames) {
        uint32_t tail = snd.tail;
        uint32_t head = __atomic_load_n(&snd.head, __ATOMIC_ACQUIRE);
        while (tail != head && snd.queue[tail % EVENTS].time <= ren.pos) {
            ren.on = snd.queue[tail % EVENTS].on;
            tail++;
        }
        __atomic_store_n(&snd.tail, tail, __ATOMIC_RELEASE);
        int n = frames - done;
        if (tail != head) {
            uint64_t next = snd.queue[tail % EVENTS].time;
            if (next - ren.pos < (uint64_t)n) {
                n = next - ren.pos;
            }
        }
        render_span(dst + done * 2, n);
        ren.pos += n;
        done += n;
    }
    return done;
}

int pcw_audio_pending(void)
{
    return __atomic_load_n(&snd.now, __ATOMIC_ACQUIRE) - ren.pos;
}

void pcw_audio_enable(bool enable)
{
    snd.enabled = enable;
}
