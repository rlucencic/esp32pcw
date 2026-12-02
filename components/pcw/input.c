/*
 * The keyboard, from other tasks (Bluetooth, the console).
 *
 * A PCW's keyboard has its own controller, which sends its state to the
 * PCW; the gate array keeps it as 16 bytes at 3FF0h-3FFFh of memory block
 * 3, a bit per key (1: down), which the software reads. Here the queue is
 * drained once a frame and the 16 bytes written then:
 *
 *   bytes 0-10   the keys (key number = byte * 8 + bit)
 *   byte 13      bits 0-5 the cursor keys as a joystick (up, down, left,
 *                right, then the keys John Elliott's table calls KP 2 and
 *                Space), bit 6 the Shift Lock light, bit 7 set: no link LK2
 *   bytes 14-15  bits 0-5 the letter keys' joysticks (up, down, left,
 *                right, Space, Shift); 15's bit 6 toggles with each update
 *
 * Shift Lock toggles its light; Shift puts it out (no LK2).
 */
#include <string.h>
#include "pcw_internal.h"

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
#define LOCK()      portENTER_CRITICAL(&s_lock)
#define UNLOCK()    portEXIT_CRITICAL(&s_lock)
#else
#define LOCK()
#define UNLOCK()
#endif

#define QUEUE_SIZE  64              /* power of two */
#define KEYBOARD    0x3FF0          /* in block 3 */

enum { EV_KEY, EV_KEYS_UP };

typedef struct {
    uint8_t type;
    uint8_t code;
    uint8_t value;
} input_event_t;

static input_event_t s_queue[QUEUE_SIZE];
static volatile uint32_t s_head, s_tail;

static struct {
    uint8_t keys[11];               /* 1: down */
    bool shift_lock;                /* its light */
    bool ticker;
} in;

static void push(const input_event_t *ev)
{
    LOCK();
    if (s_head - s_tail < QUEUE_SIZE) {
        s_queue[s_head % QUEUE_SIZE] = *ev;
        __atomic_store_n(&s_head, s_head + 1, __ATOMIC_RELEASE);
    }
    UNLOCK();
}

void pcw_key(uint8_t key, bool down)
{
    input_event_t ev = { .type = EV_KEY, .code = key, .value = down };
    push(&ev);
}

void pcw_keys_up(void)
{
    input_event_t ev = { .type = EV_KEYS_UP };
    push(&ev);
}

static inline bool down(int key)
{
    return in.keys[key >> 3] & (1u << (key & 7));
}

static void set_key(int key, bool pressed)
{
    if (key < 0 || key >= PCW_KEYS) {
        return;
    }
    bool was = down(key);
    if (pressed) {
        in.keys[key >> 3] |= 1u << (key & 7);
    } else {
        in.keys[key >> 3] &= ~(1u << (key & 7));
    }
    if (pressed && !was) {
        if (key == PCW_KEY_SHIFT_LOCK) {
            in.shift_lock = !in.shift_lock;
        } else if (key == PCW_KEY_SHIFT) {
            in.shift_lock = false;
        }
    }
}

/* ---- Typing ---- */

#define TYPE_MAX    256             /* power of two */

static char s_type[TYPE_MAX];
static uint32_t s_type_in, s_type_out;
static int s_type_frame;

/* The characters CP/M Plus gives for each key, unshifted and shifted (the
 * UK keyboard, each key pressed at its prompt): key 22 is 1/2 and @, key
 * 28 the section sign and <, shift-3 the pound sign; \ ^ | ~ ` have no
 * key of their own
 */
static const char plain[PCW_KEYS] = {
    [17] = ']', [18] = '\n', [19] = '#', [24] = '=', [25] = '-', [26] = '[',
    [27] = 'p', [29] = ';', [30] = '/', [31] = '.',
    [32] = '0', [33] = '9', [34] = 'o', [35] = 'i', [36] = 'l', [37] = 'k', [38] = 'm', [39] = ',',
    [40] = '8', [41] = '7', [42] = 'u', [43] = 'y', [44] = 'h', [45] = 'j', [46] = 'n', [47] = ' ',
    [48] = '6', [49] = '5', [50] = 'r', [51] = 't', [52] = 'g', [53] = 'f', [54] = 'b', [55] = 'v',
    [56] = '4', [57] = '3', [58] = 'e', [59] = 'w', [60] = 's', [61] = 'd', [62] = 'c', [63] = 'x',
    [64] = '1', [65] = '2', [67] = 'q', [68] = '\t', [69] = 'a', [71] = 'z',
    [79] = 8,
};
static const char shifted[PCW_KEYS] = {
    [17] = '}', [19] = '>', [22] = '@', [24] = '+', [25] = '_', [26] = '{', [28] = '<', [29] = ':',
    [30] = '?', [32] = ')', [33] = '(', [40] = '*', [41] = '&', [48] = '\'', [49] = '%', [56] = '$',
    [64] = '!', [65] = '"',
};

int pcw_ascii_key(char c, bool *shift)
{
    *shift = false;
    if (c >= 'A' && c <= 'Z') {
        *shift = true;
        c = c - 'A' + 'a';
    }
    if (c == '\r') {
        c = '\n';
    }
    if (c == 0) {
        return -1;
    }
    for (int k = 0; k < PCW_KEYS; k++) {
        if (plain[k] == c) {
            return k;
        }
    }
    for (int k = 0; k < PCW_KEYS; k++) {
        if (shifted[k] == c) {
            *shift = true;
            return k;
        }
    }
    return -1;
}

void pcw_type(const char *text)
{
    LOCK();
    uint32_t n = s_type_in;
    for (; *text && n - __atomic_load_n(&s_type_out, __ATOMIC_ACQUIRE) < TYPE_MAX; text++) {
        s_type[n++ % TYPE_MAX] = *text;
    }
    __atomic_store_n(&s_type_in, n, __ATOMIC_RELEASE);
    UNLOCK();
}

bool pcw_typing(void)
{
    return __atomic_load_n(&s_type_in, __ATOMIC_ACQUIRE) != __atomic_load_n(&s_type_out, __ATOMIC_ACQUIRE);
}

static void type_next(void)
{
    __atomic_store_n(&s_type_out, s_type_out + 1, __ATOMIC_RELEASE);
    s_type_frame = 0;
}

/* Each character: down for 3 frames, up for 3 (the keyboard sends its
 * state a few times a frame; CP/M's scan runs on the 300 Hz timer)
 */
static void type_frame(void)
{
    if (s_type_out == __atomic_load_n(&s_type_in, __ATOMIC_ACQUIRE)) {
        return;
    }
    bool shift;
    int key = pcw_ascii_key(s_type[s_type_out % TYPE_MAX], &shift);
    int phase = s_type_frame++;
    if (key < 0) {
        type_next();
        return;
    }
    if (phase == 0) {
        if (shift) {
            set_key(PCW_KEY_SHIFT, true);
        }
        set_key(key, true);
    } else if (phase == 3) {
        set_key(key, false);
        set_key(PCW_KEY_SHIFT, false);
    } else if (phase >= 6) {
        type_next();
    }
}

/* ---- The 16 bytes ---- */

static bool any(const uint8_t *keys, int n)
{
    for (int i = 0; i < n; i++) {
        if (down(keys[i])) {
            return true;
        }
    }
    return false;
}

/* The keyboard joysticks of bytes 14 and 15: up, down, left, right */
static const uint8_t joy14[4][8] = {
    { 69, 60, 61, 53, 52, 44, 45, 45 },     /* A S D F G H J */
    { 71, 63, 62, 55, 54, 46, 38, 38 },     /* Z X C V B N M */
    { 67, 58, 34, 26, 36, 28, 39, 30 },     /* Q E O [ L < , / */
    { 59, 50, 27, 17, 29, 19, 31, 22 },     /* W R P ] ; > . 1/2 */
};
static const uint8_t joy15[4][8] = {
    { 44, 45, 37, 36, 29, 28, 19, 19 },     /* H J K L ; < > */
    { 54, 46, 38, 39, 31, 30, 22, 22 },     /* B N M , . / 1/2 */
    { 67, 58, 34, 26, 69, 61, 71, 62 },     /* Q E O [ A D Z C */
    { 59, 50, 27, 26, 60, 53, 63, 55 },     /* W R P [ S F X V */
};

static uint8_t joystick(const uint8_t dirs[4][8])
{
    uint8_t v = 0;
    for (int d = 0; d < 4; d++) {
        v |= any(dirs[d], 8) ? 1u << d : 0;
    }
    v |= down(PCW_KEY_SPACE) ? 0x10 : 0;
    v |= down(PCW_KEY_SHIFT) ? 0x20 : 0;
    return v;
}

static void write_map(void)
{
    uint8_t *map = pcw_block(3) + KEYBOARD;
    memcpy(map, in.keys, sizeof(in.keys));
    map[11] = 0;
    map[12] = 0;
    static const uint8_t cursor[] = { PCW_KEY_UP, PCW_KEY_DOWN, PCW_KEY_LEFT, PCW_KEY_RIGHT, 7, PCW_KEY_SPACE };
    uint8_t c = 0;
    for (int i = 0; i < 6; i++) {
        c |= down(cursor[i]) ? 1u << i : 0;
    }
    map[13] = 0x80 | (in.shift_lock ? 0x40 : 0) | c;
    map[14] = joystick(joy14);
    in.ticker = !in.ticker;
    map[15] = (in.ticker ? 0x40 : 0) | joystick(joy15);
}

void input_frame(void)
{
    type_frame();
    uint32_t head = __atomic_load_n(&s_head, __ATOMIC_ACQUIRE);
    while (s_tail != head) {
        input_event_t ev = s_queue[s_tail % QUEUE_SIZE];
        __atomic_store_n(&s_tail, s_tail + 1, __ATOMIC_RELEASE);
        switch (ev.type) {
        case EV_KEY:
            set_key(ev.code, ev.value);
            break;
        case EV_KEYS_UP:
            memset(in.keys, 0, sizeof(in.keys));
            break;
        }
    }
    write_map();
}

void input_reset(void)
{
    memset(in.keys, 0, sizeof(in.keys));
    in.shift_lock = false;
}
