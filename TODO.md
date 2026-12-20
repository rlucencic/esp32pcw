# esp32pcw: to do

In order: "what's next" is the first item here. Each says why, how it's
checked, and roughly how big it is. Done items leave the list (recorded in
CLAUDE.md).

## 1. Keyboards and the beeper, by hand

Why: the 8512, 9256 and 9512 run on both boards (2026-12-02, typed
through the console), but no one has typed on a real keyboard yet. On
the Tab5 its keyboard and a Bluetooth one, on the MaTouch a Bluetooth
one: CP/M's prompt, the special keys in LocoScript (item 2), the beeper
(CP/M beeps at Ctrl-G: ALT-G) on both speakers. Small.

## 2. LocoScript

Why: what most PCWs ran. Done (2026-12-02, host): LocoScript 2.03 on the
8512 creates, edits, saves and prints a document; f1's menu, CAN, EXIT,
ENTER, the cursor keys in Disc management; 1.11 (Spanish) on the 8256 and
the 9256's LocoScript start. Done (2026-12-20, host): implemented uPD765A
SCAN commands (`0x11`/`0x19`/`0x1D` in `esp32emu/components/upd765/upd765.c`),
unblocking LocoScript 3.06's track-format verification; completed a full
LocoScript 3.06 Start-of-Day install onto a blank 180 KB disc, booted it on
the 8512, created documents, and verified `[+]`/`[-]` style menus, cursor
keys, and `COPY` block selection. Left: a 9512 LocoScript for the daisy
wheel if one turns up, and testing on a real keyboard (item 1).

## 3. The rest of the drives

Why: done (2026-12-02): blank 720 KB disks, writes to them in B: (8512)
and A: (9000s). Done (2026-12-20, host):
- Confirmed CP/M Plus XBIOS intentionally mounts 40-track (180 KB) CF2
  discs read-only in an 80-track B: drive (Amstrad `DISCKIT v1.2` only
  formats CF2 in A: and CF2DD in B:).
- Wired `wide_a` into `pcw_host` (`PCW_WIDE_A=1`) and `sdlpcw`'s setup
  screen (`Drive A`: `Standard` / `80-track (Gotek)`), and verified
  `PCWGotekCollection1.2.zip`'s 720 KB `Boot (8256).dsk` boots cleanly
  on an 8256 (`XLOGIN v1.01 loaded in 3.5" double track mode`, 139,264
  of 731,136 bytes free).
- Verified uPD765A `FORMAT TRACK` + `SCAN EQUAL` formatting end-to-end
  via LocoScript 3.06's Start-of-Day formatter (40 tracks, 319 sectors
  written, free space updated cleanly).

## 4. Games and the rest of the hardware

Why: the user's PCW games archive (343 disks). Done (2026-12-20): AMX
mouse (`A0h-A3h`, wired to `hid_mouse` in `sdlpcw`), Kempston joystick
(`9Fh`, `pcw_kempston()`), 9512/9512+ parallel port output (`daisy.c` cmd
`0x04`), CPS8256 serial/parallel interface (`E0h-E7h`, `pcw_set_serial()` /
`pcw_serial_rx()` / `pcw_set_printer()`), and printer-to-file capture in
`sdlpcw` (`PCW_PRINTER=<path>`, verified end-to-end with a 9512+ boot disk).
Left: a wider sample on the board (2026-12-20, host: sampled 5 titles from
the 343-disk archive on `pcw_host 8512` — `2048`, `Abadia Del Crimen`,
`Batman`, `Bounder`, `3D Clock Chess` — all booted cleanly).

## 5. The 9512+ and the PCW10

Done (2026-12-20): added `PCW_MODEL_9512P` (512 KB, 3.5" 720 KB drives
with 9256 wiring, daisy-wheel printer, white screen) and `PCW_MODEL_PCW10`
(512 KB, 3.5" 720 KB drives with 9256 wiring, dot-matrix printer, white
screen) plus `pcw_config_t.wide_a` for 80-track A: on 8000s, wired into
`sdlpcw`'s Model choices.
