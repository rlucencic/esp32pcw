# esp32pcw: to do

In order: "what's next" is the first item here. Each says why, how it's
checked, and roughly how big it is. Done items leave the list (recorded in
CLAUDE.md).

## 1. The Tab5

Why: built (2026-12-02) but not run there. Flash it, boot CP/M Plus 1.4
from a disk uploaded through the web page, type at its prompt with the
Tab5 Keyboard and a Bluetooth keyboard, check the picture (720 x 512 in
the 1280 x 720 panel) and the beeper on its speaker (CP/M beeps at
Ctrl-G: ALT-G). Small.

## 2. LocoScript

Why: what most PCWs ran. Boot LocoScript (the user's collection has a
Spanish 1.11 set; an English disk if there is one), check its special
keys through the map in `main.c` (f1-f8, EXIT, CAN, CUT/COPY/PASTE, the
cursor keys, [+]/[-], EXTRA, ALT), its menus, editing and saving a
document, and printing (into nothing). Medium: the keys it uses may want
the map changed.

## 3. 720 KB disks and B:'s writes

Why: the 8512's B: takes 720 KB (CF2DD) disks; a 180 KB disk there is
read-only to CP/M (as I understand the real XBIOS). Format one with
DISCKIT in B: (from a blank: `upd765_disk_create()` makes single-sided
ones; a two-sided 80-track blank could come from there too), PIP onto it,
read back, and check the free space on the web page. Also 720 KB boot
disks in A: (a Gotek-modified PCW's): an option for an 80-track A:.
Medium.

## 4. The PCW9256

Why: the later dot-matrix PCW (256 KB, one 3.5" 720 KB drive). The same
machine but its floppy wiring and drive (John Elliott's "PCW Hardware",
8.2-8.3):
- The newer controller's wiring: commands for drive 2 go to drive 1, which
  then always reports ready; drive 3 selects both. LocoScript and later
  CP/M Plus probe this (SENSE DRIVE STATUS on drive 2 after the motors
  stop) to tell a 9256/9512+/10 from an 8256: an opt-in in esp32emu's
  uPD765 wiring (`upd765_wiring_t`), the other projects unaffected.
- A: a 3.5" 720 KB drive (80 cylinders, two sides: `wide_drives` bit 0),
  whose track 0 signal goes with the motor: the probe's 3" or 3.5" test
  (after RECALIBRATE, motors off, SENSE DRIVE STATUS).
- The boot as the 8256's (its sector adds up to FFh; John Elliott's 8512
  dump disk works on a 9256), the 8256's printer controller.
- The screen white rather than green (to confirm).
- The model row: 8256, 8512, 9256 (9512 after item 5).
Checked by booting the megapack's 9256 system disks (`pcw9256_01.dsk`,
`pcw9256_02.dsk`) on the host and the board, a DIR, a PIP onto A:, and
LocoScript's model probe if a 9256 LocoScript turns up. Small to medium.

## 5. The PCW9512

Why: the daisy-wheel PCW (512 KB, a 3" 720 KB drive in A:, a parallel
port). John Elliott's "PCW Hardware", 6.2-6.3:
- The boot: a 9512 boot sector adds up to 01h, not FFh (the Gotek
  collection's three 9512 boot disks all do): `boot()` by the model.
- A: 80 cylinders and two sides (`wide_drives` bit 0); its boot disks are
  720 KB.
- The daisy-wheel printer controller, the bulk of it: it decodes 16-bit
  ports (01FCh as well as FCh and FDh; our I/O looks at the low byte
  only), takes two-byte commands (12h initialises it and answers 0 when
  OK), reports the printer's status (no printer, ribbon, paper, cover, bail
  bar) and raises interrupts of its own (enabled by command 07h, reset by
  09h); FDh's bit 5 reads 1 at boot, which tells software it's a
  daisy-wheel PCW. How much CP/M waits on (as the 8256's waited on its
  printer's status) decides how much is needed: "no printer" may be the
  shortest way through.
- The parallel port through the controller (commands 2 and 4): nothing at
  first, a file later.
- The screen white rather than green.
Checked by booting the collection's `Boot (9512).dsk` and CP/M Plus 2.15
(720 KB) on the host and the board, a DIR and a PIP onto A:, then
LocoScript 2 for the 9512 if there is one. Medium.

## 6. Games and the rest of the hardware

Why: the user's PCW games archive (343 disks). A sample on the host for
pictures and hangs, then on the board: the keyboard joysticks (bytes
13-15), flyback-timed code, the beeper. Then, as titles want them: the
AMX mouse (A0h-A3h) and Kempston joystick (9Fh), the printer's output to
a file, the CPS8256 serial port. Large, open-ended.
