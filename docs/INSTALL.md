# Installing PLUGH

This guide takes a ThinkNode M9 that runs MeshCore and adds PLUGH next to
it. MeshCore, its settings and its identity stay as they are, and every
step can be undone.

Allow an evening. Most of it is waiting: the backup takes about 25 minutes
and installing the build tools about as long.

> ## ⚠️ Read this first: you do this at your own risk
>
> **Following this guide replaces the bootloader of your device and writes
> to its flash memory. That can leave the device unusable ("bricked"),
> lose your MeshCore identity, settings and messages, and void the
> warranty of the manufacturer.**
>
> - PLUGH is a hobby project, shared for educational purposes. It is
>   **not a product** and comes with **no support**.
> - It is provided **"as is", without warranty of any kind**, and its
>   authors are **not liable for any damage or loss**: a device that no
>   longer works, lost data, lost keys, or anything that follows from it.
>   The exact terms are sections 15 and 16 of the GNU General Public
>   License, version 3, in the file `LICENSE`.
> - This guide was tested on **one device**. That it worked there does not
>   mean it works on yours. Other hardware versions and other firmware
>   versions may differ in ways the checks in this guide do not catch.
> - **You** are responsible for making the backup, for checking it, for
>   keeping it safe (it holds a private key), and for deciding whether to
>   go on at every step.
> - PLUGH is not made, endorsed or supported by Elecrow, by the MeshCore
>   project or by Ripple Radios. Do not ask them for help with a device
>   that runs PLUGH; put the original firmware back first.
>
> If you are not comfortable with any of this, stop here.

> **Status of this guide.** It was followed from start to finish on the
> device below, starting from a freshly flashed and erased MeshCore, and
> so was removing PLUGH again. Two steps were not tried and are marked
> *(not tested)*: emptying the second slot, and putting a whole backup
> back.

## What this was tested on

| Part | Tested with |
| --- | --- |
| Device | Elecrow ThinkNode M9, hardware version 1.1, 868 MHz |
| Firmware on it | MeshCore Ripple 13.0, installed with the web flasher with "Erase device" on. Developed on Ripple 12.2, which has the same layout. |
| Computer | Mac with an Apple chip, macOS, Homebrew |
| Tools | esptool 5.7.0, ESP-IDF 5.5.7 |

**PLUGH is for the MeshCore Ripple firmware.** Other firmware for the M9
lays out the flash memory differently. Wadamesh (measured in December
2026) has smaller firmware slots, with the second one at
`0x3f0000`, and an extra partition `tiles`. PLUGH's scripts write to the
address of Ripple's second slot, so on Wadamesh they would write into the
wrong place. Do not install PLUGH next to Wadamesh. Firmware other than
Ripple and Wadamesh has not been looked at.

Other versions of the M9 or of MeshCore Ripple may also lay out the flash
memory differently. Step 4 checks that; do not skip it. Linux and Windows have not
been tried: the commands that talk to the M9 are the same, the driver and
the installation of the tools are not.

## What changes on the M9, and what does not

| Part of the flash memory | What happens |
| --- | --- |
| Bootloader | Replaced by PLUGH's. The original is in your backup. |
| Partition table | Not touched |
| `nvs` (MeshCore's settings and identity) | Not touched |
| `otadata` (which firmware starts) | Written by PLUGH when it runs |
| `app0` (MeshCore) | Not touched |
| `app1` (empty) | PLUGH is written here |
| `spiffs` (MeshCore's files) | Not touched |

On the SD card PLUGH creates one folder, `plugh`, and stays inside it. The
card is never formatted.

Three rules keep the M9 recoverable. The guide follows them; keep to them
when you go your own way:

1. **Make the backup first, and check it.** With it, everything this guide
   does can be undone.
2. **Never use `idf.py flash`.** It writes a bootloader, a partition table
   and slot `app0`, which would replace MeshCore. Use the scripts in
   `tools/`.
3. **Leave the eFuses alone.** Nothing here writes them, and a backup does
   not cover them.

The backup contains the private key of your MeshCore identity. Do not share
it and do not put it online.

## Before you start: bring MeshCore up to date

Start from the current MeshCore firmware, so that your M9 is in the same
state as the one this guide was tested on. Do it now: updating MeshCore
after PLUGH is installed is harder (see Updating MeshCore).

1. Open <https://flasher.meshcore.io> in Chrome or Edge. Safari and
   Firefox cannot talk to the M9.
2. Choose the Elecrow ThinkNode M9 and the newest Ripple firmware.
3. Decide about **Erase device**. With it, the M9 gets a new MeshCore
   identity and loses its settings and contacts; without it, they stay.
   If something other than MeshCore has ever been written to this M9,
   erase.
4. Flash, and choose the port of the M9 when the browser asks. On a Mac
   the port only appears once the driver of step 1 is installed, so do
   step 1 first.
5. Wait until the M9 restarts, set up MeshCore, and close the browser tab.
   The tab keeps the port busy.

## Step 1: the USB driver (macOS)

macOS does not recognise the USB chip of the M9 (a CH340K) by itself.

1. Connect the M9 directly to the Mac with a USB-C cable that carries data,
   and switch it on.
2. Check that the Mac sees it:

   ```
   ioreg -p IOUSB
   ```

   There should be a line with `USB Serial`. If there is not, the cable
   only charges; try another.
3. Download and install CH34xVCPDriver from its maker, WCH:
   <https://github.com/WCHSoftGroup/ch34xser_macos>
4. Open the app CH34xVCPDriver in Applications and click Install.
5. Open System Settings → General → Login Items & Extensions → Driver
   Extensions and switch CH34xVCPDriver on. It stays off until you do.
6. Check that the driver is active:

   ```
   systemextensionsctl list
   ```

   The line with `cn.wch.CH34xVCPDriver` should end in
   `[activated enabled]`.
7. Unplug the M9, plug it in again, and find its port:

   ```
   ls /dev/cu.*
   ```

   The port is called `/dev/cu.wchusbserial` followed by a number. The
   number depends on the USB port of the Mac you use.

## Step 2: connect

esptool is the program that reads and writes the flash memory of the M9.
The M9 goes into download mode by itself; there is no button to hold.

1. Install esptool:

   ```
   brew install esptool
   ```

2. Make a folder to work in:

   ```
   mkdir -p ~/m9 && cd ~/m9
   ```

3. Tell this Terminal window the port you found in step 1:

   ```
   export PORT=/dev/cu.wchusbserial110
   ```

   Do this again in every new Terminal window.
4. Test the connection:

   ```
   esptool --port $PORT flash_id
   ```

   The output should mention `ESP32-S3` and 8 MB of PSRAM.

The commands in this guide are spelled with an underscore (`flash_id`),
which every version of esptool understands. Version 5 prints a note that
it prefers a hyphen; ignore it.

Close every other program that uses the port first, such as the MeshCore
web flasher in a browser.

Use 115200 baud, the default. At higher speeds bytes got lost on the
tested device.

## Step 3: the backup

1. Read the whole flash memory, in eight parts of 2 MB. This takes about
   25 minutes.

   ```
   for part in 0 1 2 3 4 5 6 7; do
     until esptool --port $PORT --baud 115200 read_flash $((part * 0x200000)) 0x200000 part$part.bin; do
       echo "Part $part failed; trying it again."
       sleep 2
     done
   done
   cat part0.bin part1.bin part2.bin part3.bin part4.bin part5.bin part6.bin part7.bin > m9-backup-1.bin
   ```

   Now and then a byte gets lost on the way and esptool stops with
   `Corrupt data, expected 0x1000 bytes but received ...`. That is why the
   memory is read in parts: a part that fails is read again by itself,
   and the others are kept. Reading changes nothing on the M9. If the same
   part keeps failing, stop with Ctrl+C and see the table at the end.

2. Check the size. It must be exactly 16777216 bytes.

   ```
   ls -l m9-backup-1.bin
   ```

3. Check the bootloader and the partition table against the chip:

   ```
   dd if=m9-backup-1.bin of=m9-head.bin bs=4096 count=9
   esptool --port $PORT verify_flash 0 m9-head.bin
   ```

4. Check the two firmware slots against the chip:

   ```
   dd if=m9-backup-1.bin of=m9-app0.bin bs=65536 skip=1 count=100
   dd if=m9-backup-1.bin of=m9-app1.bin bs=65536 skip=101 count=100
   esptool --port $PORT verify_flash 0x10000 m9-app0.bin
   esptool --port $PORT verify_flash 0x650000 m9-app1.bin
   ```

   All three checks should end with `Verification successful`.
5. Cut out the record of which firmware starts. You need it if you ever
   remove PLUGH.

   ```
   dd if=m9-backup-1.bin of=m9-otadata.bin bs=4096 skip=14 count=2
   ```

6. Keep a copy of `m9-backup-1.bin` in a second place.

Checking the whole memory in one go always fails: MeshCore starts after
every esptool command, also between the parts, and writes to its own
storage (`nvs` and `spiffs`). Of those areas the backup is a snapshot. The
bootloader, the partition table and the firmware do not change, and those
are what steps 3 and 4 check.

## Step 4: check that your M9 is laid out the same

PLUGH counts on three things: MeshCore in the first slot, an empty second
slot, and the same partition table as the tested device. The backup tells
you; the M9 need not be connected. The first two you check now, the third
at the end of step 5, because it needs the build tools.

1. The second slot must be empty:

   ```
   xxd -s 0x650000 -l 16 m9-backup-1.bin
   ```

   The line should show only `ffff ffff ...`.
2. The first slot must hold a firmware:

   ```
   esptool image_info m9-app0.bin
   ```

   This should describe an image for the ESP32-S3 and report no error.

**If either differs, stop here.** Your M9 is laid out differently and
PLUGH would overwrite something. A second slot that is not empty
usually means MeshCore was once updated over the air and may now live
there.

## Step 5: the build tools

ESP-IDF is Espressif's development kit; PLUGH is built with version 5.5.7.

1. Install what it needs:

   ```
   brew install libgcrypt glib pixman sdl2 libslirp dfu-util cmake python
   ```

2. Install Espressif's installer. Homebrew asks you to trust the source.

   ```
   brew tap espressif/eim
   brew trust espressif/eim
   brew install eim
   ```

3. Install ESP-IDF 5.5.7:

   ```
   eim install -i v5.5.7
   ```

4. Activate it. Do this in every new Terminal window in which you build.

   ```
   source ~/.espressif/tools/activate_idf_v5.5.7.sh
   ```

5. Check the version. The output should be `ESP-IDF v5.5.7`.

   ```
   idf.py --version
   ```

6. Do the third check of step 4: the partition table must match. Run this
   in the window in which you just activated ESP-IDF, from the folder
   with your backup.

   ```
   cd ~/m9
   dd if=m9-backup-1.bin of=m9-partitions.bin bs=4096 skip=8 count=1
   python $IDF_PATH/components/partition_table/gen_esp32part.py m9-partitions.bin
   ```

   Compare the names, offsets and sizes with this table. Sizes may be
   printed as `6400K` and the like.

   | Name | Offset | Size |
   | --- | --- | --- |
   | nvs | 0x9000 | 0x5000 (20K) |
   | otadata | 0xe000 | 0x2000 (8K) |
   | app0 | 0x10000 | 0x640000 (6400K) |
   | app1 | 0x650000 | 0x640000 (6400K) |
   | spiffs | 0xc90000 | 0x360000 (3456K) |
   | coredump | 0xff0000 | 0x10000 (64K) |

   **If the table differs, stop here**, for the same reason as in step 4.
   A table with a partition `tiles`, and `app1` at `0x3f0000`, is that of
   Wadamesh.

## Step 6: get PLUGH and build it

Steps 6, 7 and 8 need a Terminal window in which ESP-IDF is activated
(step 5.4). In a new window, activate it again first.

```
mkdir -p ~/m9/firmware && cd ~/m9/firmware
git clone https://github.com/tijnfaas/plugh.git
cd plugh
idf.py build
```

The first build takes a few minutes. It ends with a line that names
`build/plugh.bin`. Ignore the `idf.py flash` command the build suggests.

## Step 7: write PLUGH to the M9

Both scripts find the port themselves, or use `PORT` when it is set. Run
them from the folder `plugh`, in this order.

1. Write PLUGH into the second slot. Nothing else changes yet, and the M9
   still starts MeshCore.

   ```
   bash tools/flash-app1.sh
   ```

2. Replace the bootloader. From now on the M9 starts PLUGH.

   ```
   bash tools/flash-bootloader.sh
   ```

Each should report `Hash of data verified`.

## Step 8: the first start

1. Open the serial monitor. It restarts the M9, which counts as switching
   it on.

   ```
   idf.py -p $PORT monitor
   ```

   You should see, among other lines:

   ```
   M9 dual boot: power-on, starting default slot 1
   PLUGH started
   ```

   followed by a status report: the keyboard found, the SD card mounted,
   the free memory.
2. The screen of the M9 shows the library, empty, with instructions for
   adding a story.
3. Press the Chat key. The monitor shows
   `M9 dual boot: restart, starting recorded slot 0` and MeshCore starts,
   with your settings and identity as before.
4. Close the monitor with Ctrl+]. Switch the M9 off and on with its
   switch. PLUGH is back.

PLUGH is installed. [USER-GUIDE.md](USER-GUIDE.md) tells you how to add
stories and play them.

## Updating PLUGH

```
cd ~/m9/firmware/plugh
source ~/.espressif/tools/activate_idf_v5.5.7.sh
git pull
idf.py build
bash tools/flash-app1.sh
```

Stories, saved games and settings are on the SD card and stay. The
bootloader only needs writing again when the notes of a release say so.

## Updating MeshCore

This has not been investigated. What is known about how such updates
usually work:

- An update **over the air** writes the new firmware into the slot that is
  not in use. That is where PLUGH is. Expect PLUGH to be overwritten, and
  the layout to no longer match step 4. Avoid this kind of update while
  PLUGH is installed.
- An update with the **web flasher** over USB may replace the bootloader.
  If the M9 no longer starts PLUGH afterwards, run the two scripts of
  step 7 again.

## Removing PLUGH

Write the original bootloader back, together with the original record of
which firmware starts. Without that record the M9 would keep starting
PLUGH, which records itself every time it runs.

```
cd ~/m9
esptool --port $PORT --baud 115200 write_flash 0x0 m9-head.bin 0xe000 m9-otadata.bin
```

The M9 starts MeshCore again, as it did before. PLUGH is still in the
second slot but is never started. To get PLUGH back, run
`bash tools/flash-bootloader.sh` again. To empty that slot as well *(not tested)*:

```
esptool --port $PORT --baud 115200 erase_region 0x650000 0x640000
```

The folder `plugh` on the SD card stays; MeshCore does not look at it.

### Putting the whole backup back

This returns the M9 to the moment of the backup, including MeshCore's
settings and messages of that moment. It takes about as long as making the
backup. *(not tested in full)*

```
esptool --port $PORT --baud 115200 write_flash 0 m9-backup-1.bin
```

If the backup is lost, the web flasher at <https://flasher.meshcore.io>
installs MeshCore anew. Settings and identity are then gone.

## When something goes wrong

| What you see | What to do |
| --- | --- |
| No `/dev/cu.wchusbserial...` port | The driver is not switched on (step 1.5), or the cable only charges. |
| `Could not open port` / port busy | Another program has the port: a browser with the web flasher, or a monitor in another window. |
| `Corrupt data, expected ... bytes but received ...` | A byte got lost; run the command again. If it keeps happening: connect the M9 directly to the computer, not through a hub, and try another cable. |
| `No serial port found` from a script | Set the port: `PORT=/dev/cu.wchusbserial110 bash tools/flash-app1.sh` |
| The port was there and is gone | Its name changes with the USB port of the Mac. Look again with `ls /dev/cu.*`. |
| `idf.py: command not found` | Activate ESP-IDF in this window (step 5.4). |
| The build fails after you changed `sdkconfig.defaults` | Remove the file `sdkconfig` and build again. |
| "The SD card could not be read." on the M9 | The status report in the monitor names the error. PLUGH does not format a card. |
| The M9 does not start at all after step 7.2 | Write the original bootloader back: see Removing PLUGH. The ESP32-S3 can always be reached by esptool, whatever is in its flash memory. |
