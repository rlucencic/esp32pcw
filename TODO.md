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

## 4. Games and the rest of the hardware

Why: the user's PCW games archive (343 disks). A sample on the host for
pictures and hangs, then on the board: the keyboard joysticks (bytes
13-15), flyback-timed code, the beeper. Then, as titles want them: the
AMX mouse (A0h-A3h) and Kempston joystick (9Fh), the printer's output to
a file, the CPS8256 serial port. Large, open-ended.
