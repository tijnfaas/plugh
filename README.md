# PLUGH

Interactive fiction for the Elecrow ThinkNode M9, next to MeshCore.

PLUGH is a second firmware for the ThinkNode M9. The device starts in PLUGH;
one key hands over to the MeshCore firmware that is already on the device.
MeshCore, its settings and its identity stay untouched.

> In Colossal Cave, XYZZY is the famous magic word. PLUGH is the second one.
> This firmware lives in the second firmware slot.

## Status

In development, on a ThinkNode M9 hardware version 1.1. Installed and
tested next to MeshCore Ripple 12.2 and 13.0. What works today:

- dual boot with a custom bootloader
- playing Z-machine stories (`.z1` to `.z8`, `.zblorb`) with the Bocfel
  interpreter, on the device's own keyboard and display
- a library of stories on the built-in SD card, each with its own place to
  continue from: the state of a story is saved at every prompt, and survives
  switching off
- adding, renaming and deleting stories from a browser, over Wi-Fi
- three sizes of text, per story if you like, and four colour themes

Not there yet: interpreters for other story formats, such as Glulx.

PLUGH only works next to MeshCore Ripple. Other firmware for the M9, such
as Wadamesh, lays out the flash memory differently; the installation guide
checks for that and tells you to stop.

PLUGH comes without stories. A library that is still empty tells you how to
add them.

## Keys

| Key | What it does |
| --- | --- |
| Back (bent arrow) | one step back, in every screen of PLUGH |
| Home (house) | to the library, from every screen and from a story |
| Menu (speech balloon with lines) | the settings in the library, the menu of the story while playing |
| Map and Location (pin) | in a story: a page back and a page forward in the text |
| Chat (speech balloons) | hands over to MeshCore |

## How the dual boot works

The M9 has two firmware slots. MeshCore sits in the first (`app0`), PLUGH goes
into the second (`app1`). The bootloader follows one rule:

- after power-on, or a press of the reset button, start `app1`
- after any other restart, start the slot recorded in `otadata`

PLUGH records `app0` and restarts to hand over to MeshCore. MeshCore then keeps
running until the device is switched off and on. The bootloader never writes
to flash.

PLUGH stays out of the `nvs` area of the flash memory, where MeshCore keeps
its settings. Its own settings, and the passwords of Wi-Fi networks, are on
the SD card. Those passwords are not encrypted.

## Building

Requires ESP-IDF v5.5.7.

```
idf.py build
```

After a change to `sdkconfig.defaults`, remove `sdkconfig` before building.

## Installing

Follow [docs/INSTALL.md](docs/INSTALL.md): it starts with a full backup of
the device, checks that your M9 is laid out as PLUGH expects, and tells how
to go back to the original state. In short, once that is done:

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
| `main/` | the PLUGH firmware: library, settings, Wi-Fi, the transfer page |
| `components/m9/` | drivers for the display, keyboard and SD card of the M9, and the text screen |
| `components/glkterm/` | GlkTerm, the Glk library the interpreter draws through (MIT licence) |
| `components/bocfel/` | the Bocfel Z-machine interpreter (MIT licence) |
| `bootloader_components/main/` | the dual-boot bootloader |
| `partitions.csv` | the partition layout already on the M9; never flashed |
| `tools/` | flashing scripts and the font generator |
| `docs/` | installing, using, and how PLUGH is built |

## No warranty

**Installing PLUGH replaces the bootloader of your device. You do that at
your own risk.** It can leave the device unusable, lose your MeshCore
identity and settings, and void the manufacturer's warranty.

PLUGH is a hobby project, shared for educational purposes. It is provided
"as is", without warranty of any kind, and its authors are not liable for
any damage or loss; see sections 15 and 16 of the licence. It was tested on
a single device. It is not made, endorsed or supported by Elecrow, the
MeshCore project or Ripple Radios.

## Licence

PLUGH is free software under the GNU General Public License, version 3 or
later. See `LICENSE`.

Parts with their own terms:

- `components/bocfel/src/` is Bocfel by Chris Spiegel, under the MIT licence.
  See `components/bocfel/README.md` for its origin and the changes made.
- `components/glkterm/src/` is GlkTerm by Andrew Plotkin, under the MIT
  licence. See `components/glkterm/README.md` for its origin and the changes
  made.
- `bootloader_components/main/bootloader_start.c` is based on an ESP-IDF
  example by Espressif Systems, under the Apache License 2.0.
- The glyph shapes in `components/m9/m9_font_data.c` are rendered from DejaVu
  Sans Mono, under the Bitstream Vera / DejaVu licence.

Pin assignments and the keyboard protocol were learned from the ThinkNode M9
support in the Tactility project.
