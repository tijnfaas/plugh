# PLUGH

Interactive fiction for the Elecrow ThinkNode M9, next to MeshCore.

PLUGH is a second firmware for the ThinkNode M9. The device starts in PLUGH;
one key hands over to the MeshCore firmware that is already on the device.
MeshCore, its settings and its identity stay untouched.

> In Colossal Cave, XYZZY is the famous magic word. PLUGH is the second one.
> This firmware lives in the second firmware slot.

## Status

Early development, on a ThinkNode M9 hardware version 1.1 with MeshCore
Ripple 12.2. What works today:

- dual boot with a custom bootloader
- playing Z-machine stories (versions 1-5, 7 and 8) with the Bocfel
  interpreter, on the device's own keyboard and display
- continuing where you stopped: the state of the story is saved at every
  prompt and restored at the next start
- the built-in SD card and the extra 8 MB of working memory (PSRAM)

Not there yet: a status line, a library to choose stories from, fetching
stories over Wi-Fi, and interpreters for other story formats. For now the
firmware plays one built-in story.

## How the dual boot works

The M9 has two firmware slots. MeshCore sits in the first (`app0`), PLUGH goes
into the second (`app1`). The bootloader follows one rule:

- after power-on, or a press of the reset button, start `app1`
- after any other restart, start the slot recorded in `otadata`

PLUGH records `app0` and restarts to hand over to MeshCore. MeshCore then keeps
running, across its own restarts, until the device is switched off and on.
The bootloader never writes to flash.

## Building

Requires ESP-IDF v5.5.7.

The built-in story is not part of this repository. Before building, put the
Z-machine version of Adventure (Colossal Cave) in `assets/`:

```
mkdir -p assets
curl -fL -o assets/Advent.z5 https://ifarchive.org/if-archive/games/zcode/Advent.z5
```

```
idf.py build
```

## Installing

Make a full backup of the device first. The step-by-step guide, including the
backup and how to go back to the original state, is kept in the project's
installation notes.

```
bash tools/flash-app1.sh        # writes PLUGH into slot app1
bash tools/flash-bootloader.sh  # replaces the bootloader
```

The scripts find the serial port of the M9 themselves. With more than one
serial device connected, choose one: `PORT=/dev/cu.wchusbserial110 bash tools/flash-app1.sh`.

Do not use `idf.py flash`: it would also overwrite the partition table and
MeshCore in slot `app0`.

## Layout

| Path | Contents |
| --- | --- |
| `main/` | the PLUGH firmware |
| `components/bocfel/` | the Bocfel Z-machine interpreter (MIT licence) |
| `bootloader_components/main/` | the dual-boot bootloader |
| `partitions.csv` | the partition layout already on the M9; never flashed |
| `tools/` | flashing scripts and the font generator |

## Licence

PLUGH is free software under the GNU General Public License, version 3 or
later. See `LICENSE`.

Parts with their own terms:

- `components/bocfel/src/` is Bocfel by Chris Spiegel, under the MIT licence.
  See `components/bocfel/README.md` for its origin and the one change made.
- `bootloader_components/main/bootloader_start.c` is based on an ESP-IDF
  example by Espressif Systems, under the Apache License 2.0.
- The glyph shapes in `main/m9_font_8x16.h` are rendered from DejaVu Sans Mono,
  under the Bitstream Vera / DejaVu licence.

Pin assignments and the keyboard protocol were learned from the ThinkNode M9
support in the Tactility project.
