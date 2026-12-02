# esp32pcw: to do

In order: "what's next" is the first item here. Each says why, how it's
checked, and roughly how big it is. Done items leave the list (recorded in
CLAUDE.md).

## 1. Keyboards and the beeper, by hand

Why: the 8512, 9256 and 9512 run on both boards (2026-12-02, typed
through the console), but no one has typed on a real keyboard yet. On
the Tab5 its keyboard and a Bluetooth one, on the MaTouch a Bluetooth
one: CP/M's prompt, the special keys in LocoScript (item 2), the beeper
(CP/M beeps at Ctrl-G: ALT-G) on both speakers. The Tab5's picture
(1012 x 720, filtered) and the MaTouch's (720 x 512) by eye. Small.

## 2. LocoScript

Why: what most PCWs ran. It starts (2026-12-02): the megapack's Spanish
LocoScript 1.11 on the 8256 and the 9256's LocoScript to their Disc
management screens. Next its special keys through the map in `main.c`
(f1-f8, EXIT, CAN, CUT/COPY/PASTE, the cursor keys, [+]/[-], EXTRA, ALT),
its menus, editing and saving a document, and printing (into nothing,
also on the 9512's daisy wheel if a 9512 LocoScript turns up). Medium:
the keys it uses may want the map changed.

## 3. The rest of the drives

Why: done (2026-12-02): blank 720 KB disks, writes to them in B: (8512)
and A: (9000s). Left:
- A 180 KB disk in the 8512's B: is read-only to CP/M; whether a real
  XBIOS does that (as I understand) or something of ours: DISCKIT's
  messages there, or a real 8512's owner.
- 720 KB boot disks in A: of an 8000 (a Gotek-modified PCW's, the Gotek
  collection's `Boot (8256).dsk`): an option for an 80-track A:.
- Formatting with DISCKIT (180 KB and 720 KB), the free space on the web
  page after it.
Small to medium.

## 4. Games and the rest of the hardware

Why: the user's PCW games archive (343 disks). A sample on the host for
pictures and hangs, then on the board: the keyboard joysticks (bytes
13-15), flyback-timed code, the beeper. Then, as titles want them: the
AMX mouse (A0h-A3h) and Kempston joystick (9Fh), the printer's output to
a file (both controllers), the 9512's parallel port, the CPS8256 serial
port. Large, open-ended.

## 5. The 9512+ and the PCW10

Why: the last 8-bit PCWs: the 9512+ a 9512 with a 3.5" drive and the
9256's floppy wiring (its own boot program: John Elliott's 9512 dump disk
works on it), the PCW10 a 9256 with 512 KB and a parallel port. Mostly
combinations of what's there; the Gotek collection's `Boot 9512+ and
10.dsk` to boot. Small.
