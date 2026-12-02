# esp32pcw: Amstrad PCW 8256 and 8512 on the MaTouch ESP32-S3 7" and the M5Stack Tab5

An Amstrad PCW (a Z80A at 4 MHz, 256 or 512 KB, the 720 x 256 green
screen, the uPD765A with 3" drives, the beeper, the keyboard as a memory
map) on both boards. Set up 2026-12-02 (the user's call: the PCW apart
from esp32cpc, as it shares no hardware with the CPC beyond the Z80 and
the uPD765, both esp32emu's; and the Z80 counts T-states here, CPC
microseconds there, a build-time choice). **What's next: `TODO.md`**;
asked "what's next", name its first item. ESP-IDF v5.5.6, C.

The board side (tasks, LCD, touch, SD, WiFi, BLE, setup screen, web page,
console) and the Z80 and uPD765 are the shared library in `../esp32emu`;
its CLAUDE.md has the runtime and the board-level lessons. Changes there
need its projects built (`esp32emu/CLAUDE.md`).

The machine is our own (MIT), written from John Elliott's "PCW Hardware"
(2010, it ships with JOYCE) and Jacob Nevins' oscilloscope description of
the boot sequence; JOYCE (GPL) only to check behaviour against, never
copied.

## No ROM

A PCW has none: the printer controller feeds the Z80 a 256-byte boot
program, which loads track 0's first sector of the disk in A: to F000h
and runs it from F010h. `pcw.c`'s `boot()` does that job itself (blocks
0-3 at 0000h-FFFFh, the motors on, SP FFF0h), so nothing of Amstrad's is
needed: the software comes on disks. A dot-matrix PCW boots a sector
whose bytes add up to FFh; with no such disk in A: the machine waits
(the screen black), as the real one does. There is no `roms/` folder.

## Build, flash, debug

```sh
# MaTouch (its USB-to-UART port: /dev/cu.wchusbserial* on the Mac, /dev/ttyUSB0 on Linux)
idf.py build && idf.py -p PORT flash
# Tab5
idf.py -B build-tab5 -DIDF_TARGET=esp32p4 -DSDKCONFIG=$PWD/build-tab5/sdkconfig build
idf.py -B build-tab5 -DIDF_TARGET=esp32p4 -DSDKCONFIG=$PWD/build-tab5/sdkconfig -p PORT flash
```

- ESP-IDF's environment as for the siblings (on the Mac the CLAUDE.md
  recipe with `IDF_PYTHON_ENV_PATH`; on the Linux PC
  `. ~/.espressif/tools/activate_idf_v5.5.6.sh` from `bash -c`).
- `sdkconfig.defaults` is esp32cpc's with hostname `pcw` and
  `CONFIG_Z80_TIMING_TSTATES` (no contention); the Tab5's settings from
  `../esp32emu` go on top. `partitions.csv`: nvs, phy, factory 8 MB,
  storage (no ROM partition). The boards are shared: after another
  project, a full `flash`.
- Disks: `.dsk` (CPCEMU DSK and extended DSK) in the SD card's `pcw/`
  folder. Upload with `curl -T disk.dsk http://pcw.local/disks/`, insert
  with `curl -X PUT --data "disk.dsk" http://pcw.local/api/drive/1` (2:
  B:). Blank disks: 180 KB (the PCW's CF2 format, its format record in
  sector 1).
- NVS namespace `pcw` (`model`: 0 8256, 1 8512), the drives `pcwdisks`.
- `../esp32emu/tools/emu_console.py PORT log N | lcd F.png | send "cmd"`
  with the IDF venv's Python (`-I`). On the MaTouch opening the UART
  resets the board: keep the commands and the screenshot in one session.
- Flashing restarts the board and ends the user's session: say so first.

Console commands: the shared ones (`emu/console.h`) and the PCW's
(`main/main.c`): `k <n>` tap PCW key number n (the keyboard map's byte *
8 + bit: 18 RETURN, 47 Space, 8 EXIT), `K <n> 0|1`, `T <text>` (typed,
`\n` for RETURN), `R <model>` (0 8256, 1 8512). Setup screen: Start
`t 850 532` on the MaTouch (the shared setup screen's).

Input: keys by position (`main.c`): Esc EXIT, ` STOP, Ctrl ALT (CP/M's
control key), Alt and the Windows keys EXTRA, Caps Lock SHIFT LOCK, F1-F8
f1-f8 (the even ones the same keys shifted), Insert CUT, Home COPY, Page
Up PASTE, Delete DEL->, End CAN, F9 or Print Screen PTR, F10 or Pause
STOP, F11 [+], F12 [-], the cursor keys; the numeric keypad onto the PCW's
cursor block where JOYCE puts it. No mouse yet.

## Layout

| Path | What |
|---|---|
| `main/main.c` | The PCW as an `emu_machine_t`: memory, start, the picture (720 x 512 one to one), the key map, disks, status, console |
| `main/settings.c` | NVS `pcw`: the model (its RAM) |
| `components/pcw/` | The PCW, platform independent (`include/pcw.h`) |
| `components/pcw/pcw.c` | Paging, the ports, interrupts, the boot, the frame loop, the debugger |
| `components/pcw/video.c` | Lines from the Roller-RAM; the signature |
| `components/pcw/sound.c` | The beeper |
| `components/pcw/input.c` | The key queue, typing, the keyboard's 16 bytes |
| `components/pcw/disk.c` | Inserts, flushes, blank disks, CP/M's free space from the format record |
| `components/pcw/host/` | Host build (see Testing) |

## The core (`components/pcw`)

- **Time**: T-states (4 MHz, no wait states), a frame 312 lines of 256
  (79872 T, 50.08 Hz). The gate array ticks 900 times a second (4437,
  4437, 4438 T); every third is the 300 Hz timer's.
- **Memory**: 16 KB blocks (16 or 32), ports F0-F3 for the four slots:
  bit 7 set, the block in bits 0-6 for reads and writes (masked to the
  RAM there is); bit 7 clear, the CPC-style paging (read block bits 4-6,
  write block bits 0-2, F4's bits 4-7 lock a slot to its write block).
- **Screen**: port F5 places the Roller-RAM (block bits 7-5, 512-byte
  units bits 4-0) in the first 128 KB; its 256 words give each line's
  address (block in bits 15-13, `(w & 7) + 2 * (w & 1FF8h)`), 90 bytes 8
  apart; F6 the first line (a scroll), F7 bit 7 inverse, bit 6 shown, F8
  7/8 the video controller on/off. The picture is drawn on demand from RAM
  (core 0's presenter), its signature an FNV-1a over the 23 KB shown.
- **Interrupts**: the timer's a one-shot at each 300 Hz tick, raised only
  while IFF1 is set (lost otherwise, as JOYCE has it), and a count to 15
  in ports F4/F8's bits 0-3 (reading F4 clears it). The FDC's INT shows
  in F8's bit 5 at once and reaches the Z80 at the second 900 Hz tick
  that finds it (1.1-2.2 ms), as INT (F8 3), NMI (F8 2: an edge) or
  nowhere (F8 4, the reset's). Ports F4 and F8 read: count, bit 4 set
  (JOYCE's 50 Hz/256-line value; John Elliott's notes say it's 60 Hz,
  but CP/M shows its 32 lines with it), FDC (5), flyback (6: lines
  256-311).
- **Floppies**: esp32emu's uPD765 wired the PCW's way: `exec_int` (INT
  through a transfer: the XBIOS sets F8 2 before READ/WRITE's last byte
  and moves the whole sector in the NMI that follows, polling the status
  register), `upd765_tc()` on F8 5, B: a `wide_drives` one (the 8512's
  80-track, two-sided 3" CF2DD: CP/M double-steps a 180 KB disk there).
  F8 9/10 the motors. Commands for drives 2 and 3 go to 0 and 1.
- **Printer**: the controller (FCh, FDh) answers "no error" and a printer
  that has finished, has paper and its head at the margin; what CP/M
  sends it is dropped.
- **Keyboard**: 3FF0h-3FFFh of block 3, written every frame: the keys
  (bytes 0-10), the cursor keys as a joystick and the Shift Lock light
  (13), the letter keys' joysticks (14, 15), 15's bit 6 toggling.
- **Sound**: the beeper (F8 11/12), a square wave of JOYCE's pitch (4167
  Hz, not measured on a PCW) at 31250 Hz.

## Lessons (each one cost a debugging session)

- **The FDC's interrupt mustn't come before the XBIOS waits for it**:
  CP/M Plus's XBIOS is a little multitasking system; its disk task sends
  SEEK or RECALIBRATE, then waits for the interrupt's event. Our seeks
  end at once, so an interrupt passed on at the next 900 Hz tick could
  land a few microseconds after the command, before the wait: the wake-up
  was lost and CP/M hung for good (after its first RECALIBRATE, before
  the `A>` prompt; later, now and then, at the seek before a write). It's
  now passed on at the second tick that finds it (a real seek takes
  milliseconds).
- **The XBIOS moves sectors in an NMI**: F8 2 routes the FDC's interrupt
  to the NMI just before READ/WRITE's last byte; the uPD765's request for
  the first data byte raises it, and the handler (0066h) moves the whole
  sector polling the status register, then sets TC (F8 5) and switches
  back to INT (F8 3) for the result. Without the NMI the boot stopped
  after READ ID; without TC the result phase never came (the boot sector
  itself reads that way, `AND $CB` on ST0).
- **B: is the 8512's 80-track drive**: CP/M seeks to cylinder 2 for
  track 1 of a 180 KB disk there. A 180 KB disk in B: reads, but CP/M
  makes it read-only ("MAKE FILE NONRECOVERABLE" from PIP), as I
  understand the real XBIOS does (an 80-track head writes narrow tracks):
  to be confirmed with a 720 KB disk (TODO).
- **The UK keyboard's characters**, each key pressed at CP/M's prompt:
  key 22 is 1/2 and @, key 28 the section sign and <, key 19 # and >,
  shift-6 is ', shift-3 £; `\ ^ | ~` and the backquote have no key of
  their own. `pcw_ascii_key()`'s tables.

## Testing

- **Host build**: `make -C components/pcw/host`, then `build/pcw_host
  <8256|8512> [frames] [out.ppm]` (the PPM 720 x 512), boots from
  `PCW_DISKA` (use copies: they get written). Environment: `PCW_DISKB`,
  `PCW_NEWDISK=<path>` (a blank 180 KB disk first), `PCW_SCRIPT=<file>`
  (lines `<frame> type <text>` with `\n`, `key <n> 0|1`, `shot <ppm>`,
  `insert <d> <path>`, `eject <d>`, `peek <hex>`, `reset`),
  `PCW_STATUS=<n>`, `PCW_TRACE=<pc>[:<n>[:<frame>]]`, `PCW_IO` (port
  accesses but the status polls and the FDC's data bytes), `PCW_PCHIST=
  <from>:<to>` (the PCs run most), `PCW_WAV=<file>`, `PCW_DEBUG=<port>`.
  ~200 times real time.
- Checked on the host (2026-12-02), CP/M Plus 1.4's start-of-day disk
  (J14CPM3.EMS) on an 8256 and an 8512: the banner ("v 1.4, 61K TPA, 2
  disc drives, 112K drive M:", 368K on the 8512), `DIR`, `DIR B:` (a
  blank 180 KB disk: "No File"), PIP onto A: (5 sectors written, the file
  `TYPE`d back), Mallard BASIC 1.29 (`print 2+2`), every character the
  typing table has. The PCW's disks: the user's collection (ask for it).
- On the MaTouch (2026-12-02): CP/M Plus 1.4 on the 8512 at 50 fps,
  core 1 31-33% at the prompt, `DIR` typed through the console, the
  panel's picture as the host's.

## The repository

Public on GitHub (`github.com/rlucencic/esp32pcw`, pushed to `main`,
since 2026-12-02). Licence: MIT. README images (`docs/images`, from the
MaTouch, 2026-12-02): `cpm-plus.png` (CP/M Plus 1.4 on the 8512, `DIR`),
`mallard-basic.png` (Mallard BASIC from the same disk), `matouch-setup.png`
(the setup screen, its status lines cut out). The siblings' READMEs list
it.

## Working with the user

- Expects changes built, flashed and checked on the board, then a short
  report of what was verified and what wasn't.
- Asks "what's next": answer with `TODO.md`'s first item. Keep the list
  in order: a finished item leaves it (recorded here), new work goes in
  where it belongs.
- Keep their private data (WiFi name, IP, SD card contents) out of
  anything meant for publishing.
