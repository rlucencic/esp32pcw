<h1 align="center">esp32pcw</h1>

<p align="center">
  <b>An Amstrad PCW 8256, 8512, 9256 or 9512 on a 7-inch ESP32-S3 touch-screen board or an M5Stack Tab5.</b><br>
  LocoScript, CP/M Plus and Mallard BASIC from the original disks, the 720×256 green or white screen, 3" and 3.5" drives, the 9512's daisy-wheel controller, a Bluetooth keyboard. No ROMs needed: like the real machine, it boots from disk.
</p>

<p align="center">
  <img alt="ESP32-S3" src="https://img.shields.io/badge/ESP32--S3-N16R8-e7352c">
  <img alt="ESP32-P4" src="https://img.shields.io/badge/ESP32--P4-M5Stack%20Tab5-e7352c">
  <img alt="ESP-IDF" src="https://img.shields.io/badge/ESP--IDF-v5.5-blue">
  <img alt="LVGL" src="https://img.shields.io/badge/LVGL-9.4-5e48e8">
  <img alt="Z80" src="https://img.shields.io/badge/CPU-Z80-555">
  <img alt="MIT licence" src="https://img.shields.io/badge/licence-MIT-green">
</p>

<p align="center">
  <b>Work in progress:</b> started in December 2026. CP/M Plus starts on all four models, LocoScript
  on the 8256, 8512 and 9256 (editing, saving and printing on the 8512); games haven't been tried yet.
</p>

<p align="center">
  <img alt="CP/M Plus v1.4 on a PCW8512: the banner with 61K TPA, 2 disc drives and a 368K drive M:, and DIR of the start-of-day disk" src="docs/images/cpm-plus.png" width="49%">
  <img alt="Mallard-80 BASIC 1.29 started from CP/M, running a FOR loop that prints squares and square roots" src="docs/images/mallard-basic.png" width="49%">
  <br>
  <img alt="LocoScript's Disc management screen on a PCW9256, white on black: the drives A:, B: and M: and the groups of documents" src="docs/images/locoscript-9256.png" width="49%">
  <img alt="CP/M Plus on a PCW9512: PIP copying the utilities to drive M:, then DIR of the 720 KB system disk" src="docs/images/cpm-9512.png" width="49%">
  <br>
  <img alt="The setup screen on the MaTouch: Model 8256, 8512, 9256 or 9512, the sound, and the WiFi, Bluetooth, Disks and Start buttons" src="docs/images/matouch-setup-models.png" width="60%">
  <br>
  <sub>CP/M Plus 1.4 on a PCW8512 from its start-of-day disk and Mallard BASIC from the same disk;
  LocoScript on a PCW9256 from its 3.5" system disk and CP/M Plus on a PCW9512 (its own boot
  program, the daisy-wheel controller answering); the setup screen. Screenshots from the MaTouch;
  every line of the PCW's 720×256 picture is shown twice, as its pixels are twice as high as wide.</sub>
</p>

esp32pcw turns the Makerfabs MaTouch ESP32-S3 Parallel TFT with Touch 7", or
an M5Stack Tab5, into an Amstrad PCW. A Bluetooth keyboard types on it,
disk images come from the microSD card, and a setup screen on the touch
panel and a web page on your network handle everything else.

It's the sibling of [esp32cpc](https://github.com/rlucencic/esp32cpc)
(Amstrad CPC), [esp32ste](https://github.com/rlucencic/esp32ste) (Atari
STE), [esp32mac](https://github.com/rlucencic/esp32mac) (Macintosh Plus, SE,
Classic), [esp32mac2](https://github.com/rlucencic/esp32mac2) (Macintosh LC
and II, Tab5 only), [esp32mac3](https://github.com/rlucencic/esp32mac3)
(Macintosh LC II and LC III, Tab5 only),
[esp32oric](https://github.com/rlucencic/esp32oric) (Oric Atmos and Oric-1),
[esp32zx](https://github.com/rlucencic/esp32zx) (ZX Spectrum),
[esp32cbm](https://github.com/rlucencic/esp32cbm) (Commodore 64 and 128),
[esp32xl](https://github.com/rlucencic/esp32xl) (Atari 800XL and 130XE),
[esp32msx](https://github.com/rlucencic/esp32msx) (MSX1 and MSX2),
[esp32gs](https://github.com/rlucencic/esp32gs) (Apple IIGS),
[esp32coco](https://github.com/rlucencic/esp32coco) (Tandy Color Computer 2
and 3),
[esp32pc](https://github.com/rlucencic/esp32pc) (IBM PC/XT and PC/AT),
[esp32ql](https://github.com/rlucencic/esp32ql) (Sinclair QL),
[esp32electron](https://github.com/rlucencic/esp32electron) (Acorn Electron),
[esp32coupe](https://github.com/rlucencic/esp32coupe) (SAM Coupé),
[esp32arc](https://github.com/rlucencic/esp32arc) (Acorn Archimedes, Tab5
only) and [esp32ami](https://github.com/rlucencic/esp32ami) (Amiga 500,
2000, 600 and 1200, Tab5 only); all are built on the shared runtime
[esp32emu](https://github.com/rlucencic/esp32emu).

## Features

**The machine**
- **Four models**, chosen on the setup screen:
  - the PCW8256 (256 KB) and the PCW8512 (512 KB), green screens, A: a 3" CF2
    (180 KB), B: the 8512's 80-track, two-sided CF2DD (720 KB), the dot-matrix
    printer
  - the PCW9256 (256 KB, white), 3.5" 720 KB drives with the later floppy
    wiring, the dot-matrix printer
  - the PCW9512 (512 KB, white), 3" 720 KB drives, its own boot program, the
    daisy-wheel printer controller
- No ROMs: the PCW's boot program (load track 0's first sector of the disk in
  A: and run it) is done by the emulator, and everything else comes on disk
- Z80A at 4 MHz in T-states (the shared core, which passes zexall), RAM in
  16 KB blocks paged in through ports F0h-F3h (and the CPC-style paging)
- The 720×256 screen through the Roller-RAM: any line anywhere in the first
  128 KB, scrolling, inverse video, blanking
- The 300 Hz timer interrupt, the flyback, the floppy controller's interrupt
  and NMI (CP/M moves each sector in an NMI)
- The uPD765A with two drives as each model has them (CP/M double-steps a
  180 KB disk in an 80-track drive; the drives ready only while their motors
  turn, which LocoScript's model probe looks for); `.dsk` and extended `.dsk`
  images, written back to the card
- The keyboard as the PCW sees it (16 bytes in memory block 3, the keyboard
  joysticks included), the beeper, the printer controllers (the dot-matrix
  one, the 9512's daisy-wheel one with its interrupts) with a printer that
  takes everything and prints nothing

**Around it**
- A Bluetooth keyboard, mapped by position, with the PCW's own keys on the
  PC's: Esc EXIT, Caps Lock ENTER, Ctrl ALT, Alt EXTRA, F1-F8 f1-f8, Insert/Home/Page Up
  CUT/COPY/PASTE, End CAN, F11/F12 [+]/[-]; the Tab5 Keyboard on the Tab5
- Disks on the microSD card (`pcw/`), chosen on the setup screen or the web
  page; uploads, downloads and blank 180 KB and 720 KB disks from the web page, which
  also shows each disk's free space as CP/M counts it
- A web page with the machine's state (its memory map, the screen's
  registers, the floppy controller), a console over USB, a debugger for the
  Z80 (breakpoints, steps, memory) for the
  [VS Code extension](https://github.com/rlucencic/esp32emu-vscode)

## Hardware

| | Makerfabs MaTouch ESP32-S3 7" | M5Stack Tab5 |
|---|---|---|
| Chip | ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB octal PSRAM | ESP32-P4 (RISC-V, 360 MHz): 16 MB flash, 32 MB PSRAM; an ESP32-C6 for WiFi and Bluetooth |
| Screen | 7" 1024×600 RGB, GT911 capacitive touch | 5" 1280×720 MIPI-DSI, capacitive touch, held landscape |
| Storage | microSD card (FAT32 or exFAT) | microSD card (FAT32 or exFAT) |
| Input | any BLE keyboard | any BLE keyboard, or the Tab5 Keyboard |
| Sound | a speaker on the MAX98357A output | the built-in speaker (ES8388) |

The PCW's picture is 720×256, its pixels twice as high as wide. On the
MaTouch every line is shown twice, 720×512 one to one in the middle of the
panel; on the Tab5 it fills the panel's height, 1012×720, filtered. Both
run the PCW at full speed with the second core a fifth to a third busy.

## Getting started

### 1. What you need

- One of the boards and a microSD card
- [ESP-IDF v5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/get-started/)
- PCW disk images (`.dsk`): a CP/M Plus start-of-day disk to boot from,
  LocoScript, games. Amstrad's software is not part of this repository.

### 2. Build and flash

Clone this repository and [esp32emu](https://github.com/rlucencic/esp32emu)
side by side, then:

```sh
cd esp32pcw
idf.py build && idf.py -p PORT flash          # MaTouch (its USB-to-UART port)

idf.py -B build-tab5 -DIDF_TARGET=esp32p4 -DSDKCONFIG=$PWD/build-tab5/sdkconfig build
idf.py -B build-tab5 -DIDF_TARGET=esp32p4 -DSDKCONFIG=$PWD/build-tab5/sdkconfig -p PORT flash   # Tab5
```

### 3. First start

The setup screen asks for WiFi (optional) and a Bluetooth keyboard. Put the
disks in the card's `pcw/` folder, or upload them on the web page
(`http://pcw.local`), choose a boot disk for A: under Disks and press Start:
CP/M Plus's banner and its `A>` prompt follow in a few seconds. Hold the
screen's top-right corner for two seconds to come back to the setup screen.

## Development

The machine (`components/pcw`) is platform independent and builds on a PC
too: `make -C components/pcw/host`, then `build/pcw_host 8512 1500 out.ppm`
with `PCW_DISKA=<a copy of a boot disk>` runs it about 200 times faster than
real time, with scripted typing, screenshots, traces and the port accesses
(`host_main.c`). `CLAUDE.md` describes the machine and what it took;
`TODO.md` what comes next.

## Credits

- John Elliott's "PCW Hardware" notes, and JOYCE, his PCW emulator, to check
  behaviour against
- Jacob Nevins' description of the PCW's boot sequence, from oscilloscope
  traces
- The Z80 core and the uPD765, LVGL and ESP-IDF through
  [esp32emu](https://github.com/rlucencic/esp32emu)

## Licence

MIT (`LICENSE`). The PCW's software (CP/M Plus, LocoScript, Mallard BASIC)
belongs to its owners and is not included.
