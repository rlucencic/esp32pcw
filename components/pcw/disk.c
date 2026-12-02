/*
 * The disk calls that change what's in the drives, blank disks, and the
 * disks' free space for the web page.
 *
 * A PCW disk says its format in its boot sector's first 16 bytes (track
 * 0, sector 1): format, sidedness, tracks a side, sectors a track, the
 * sector size (128 << n), reserved tracks, the block size (128 << n),
 * directory blocks, two gap lengths. A blank (E5h) or unknown record is
 * the 180 KB format. CP/M's free space from the directory (esp32emu's
 * diskspace), its tracks onto cylinders and sides by the sidedness:
 * alternate (track t: cylinder t / 2, side t % 2) or successive.
 */
#include <string.h>
#include "pcw_internal.h"
#include "diskspace.h"

typedef struct {
    volatile bool known;
    volatile uint64_t free, size;
} space_t;

static space_t s_space[PCW_DRIVES];

/* The 180 KB format: single-sided, 40 tracks of 9 512-byte sectors, a
 * reserved track, 1 KB blocks, 2 directory blocks (64 entries)
 */
static const uint8_t format_180k[16] = { 0, 0, 40, 9, 2, 1, 3, 2, 0x2A, 0x52 };
/* 720 KB: two sides alternating, 80 tracks, 2 KB blocks, 256 entries */
static const uint8_t format_720k[16] = { 3, 0x81, 80, 9, 2, 1, 4, 4, 0x2A, 0x52 };

typedef struct {
    int drive;
    uint32_t sectors, sector_size, tracks;
    uint8_t sides;                  /* 0 one, 1 alternate, 2 successive */
} cpm_disk_t;

static bool cpm_read(void *ctx, uint64_t offset, void *buf, uint32_t len)
{
    const cpm_disk_t *c = ctx;
    uint8_t *p = buf;
    while (len) {
        uint32_t n = offset / c->sector_size, in = offset % c->sector_size;
        uint32_t part = c->sector_size - in < len ? c->sector_size - in : len;
        uint32_t track = n / c->sectors;
        int cyl = track, head = 0;
        if (c->sides == 1) {
            cyl = track / 2;
            head = track & 1;
        } else if (c->sides == 2) {
            cyl = track % c->tracks;
            head = track / c->tracks;
        }
        if (!upd765_disk_read(c->drive, cyl, head, 1 + n % c->sectors, in, p, part)) {
            return false;
        }
        offset += part;
        p += part;
        len -= part;
    }
    return true;
}

static bool count(int drive, uint64_t *free_bytes, uint64_t *size)
{
    uint8_t spec[16];
    if (!upd765_disk_read(drive, 0, 0, 1, 0, spec, sizeof(spec))) {
        return false;
    }
    if (spec[0] > 3 || spec[2] == 0 || spec[3] == 0 || spec[3] > 18 || spec[4] > 3 || spec[6] < 3 ||
        spec[6] > 7) {
        memcpy(spec, format_180k, sizeof(spec));
    }
    cpm_disk_t c = { drive, spec[3], 128u << spec[4], spec[2], spec[1] & 3 };
    uint32_t block = 128u << spec[6];
    diskspace_cpm_geometry_t g = {
        .sector_size = c.sector_size,
        .sectors = c.sectors,
        .tracks = c.tracks * (c.sides ? 2 : 1),
        .reserved_tracks = spec[5],
        .block_size = block,
        .dir_entries = spec[7] * block / 32,
    };
    diskspace_disk_t d = { cpm_read, &c, 0 };
    diskspace_t s;
    if (!diskspace_cpm(&d, &g, &s)) {
        return false;
    }
    *free_bytes = s.free;
    *size = s.size;
    return true;
}

static void update(void)
{
    for (int d = 0; d < PCW_DRIVES; d++) {
        uint64_t f = 0, size = 0;
        bool known = count(d, &f, &size);
        s_space[d].known = false;
        s_space[d].free = f;
        s_space[d].size = size;
        s_space[d].known = known;
    }
}

bool pcw_disk_insert(int drive, const char *path)
{
    bool ok = upd765_disk_insert(drive, path);
    update();
    return ok;
}

void pcw_disk_eject(int drive)
{
    upd765_disk_eject(drive);
    update();
}

void pcw_disk_flush(void)
{
    upd765_disk_flush();
    update();
}

bool pcw_disk_space(int drive, uint64_t *free_bytes, uint64_t *size)
{
    if (drive < 0 || drive >= PCW_DRIVES || !s_space[drive].known) {
        return false;
    }
    *free_bytes = s_space[drive].free;
    *size = s_space[drive].size;
    return *size > 0;
}

/* The format record in an otherwise blank (E5h) first sector, its bytes
 * adding up to something other than FFh (not a boot disk)
 */
bool pcw_disk_create(const char *path, uint32_t bytes)
{
    uint8_t first[512];
    memset(first, 0xE5, sizeof(first));
    bool big = bytes == 737280;
    memcpy(first, big ? format_720k : format_180k, 16);
    uint8_t sum = 0;
    for (size_t i = 0; i < sizeof(first); i++) {
        sum += first[i];
    }
    if (sum == 0xFF) {
        first[15] = 1;
    }
    if (!big) {
        return upd765_disk_create(path, 40, 9, 1, first);
    }
    /* upd765_disk_create() makes single-sided disks: the 720 KB format
     * comes from the PCW's own formatter (DISCKIT) on a blank 180 KB one
     */
    return false;
}
