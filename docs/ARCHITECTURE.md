# How PLUGH is built

This is an overview for someone who wants to understand or change the code.
It says how the parts fit together and why they are the way they are. What
each function does is described in the header files (`.h`); the reasons
behind an implementation are in the source files (`.c`).

## The big picture

PLUGH is a firmware for the ESP32-S3 inside the ThinkNode M9, built with
ESP-IDF. It lives next to MeshCore on the same device and leaves MeshCore
untouched.

```
            the player
                |
   +------------+-------------+
   |  screens of PLUGH        |   a story
   |  library, settings,      |      |
   |  Wi-Fi, transfer, menu   |   Bocfel       the interpreter (Z-machine)
   |  (main/)                 |      |
   |                          |   GlkTerm      windows, paging, file prompts
   +------------+-------------+      |
                |                    |
            curses subset  <---------+         components/m9/m9_curses.c
                |
            text screen                        components/m9/m9_textscreen.c
                |
     display, keyboard, SD card                components/m9/m9_*.c
```

Two things draw on the screen: the screens of PLUGH and, while a story is
being played, the interpreter. Both go through the same small subset of
curses, the screen library of Unix. GlkTerm was written for curses, so
giving it that subset was the least invasive way to get a complete Glk
library on the M9; the screens of PLUGH then use it too, so that there is
one way to draw.

## Where things are

| Path | What it is |
| --- | --- |
| `bootloader_components/main/` | The bootloader: which firmware starts |
| `main/main.c` | Start-up, the hand-over to MeshCore, keys that work everywhere |
| `main/session.c` | One run: choose a story, play it |
| `main/library.c`, `settings_screen.c`, `wifi_screen.c`, `transfer_screen.c`, `story_menu.c` | The screens |
| `main/ui.c` | Drawing the screens have in common |
| `main/stories.c` | The stories and their files on the SD card |
| `main/settings.c` | The settings file |
| `main/wifi.c`, `wifi_store.c`, `wifi_auto.c` | The radio, remembered networks, connecting without asking |
| `main/transfer_server.c`, `transfer_page.html`, `url.c` | The web page for managing stories |
| `components/m9/` | Drivers, the text screen, the curses subset |
| `components/glkterm/` | GlkTerm (third party) and PLUGH's glue for it |
| `components/bocfel/` | Bocfel (third party) and PLUGH's glue for it |

## Two firmwares on one device

The flash memory of the M9 has two firmware slots. MeshCore is in `app0`,
PLUGH in `app1`. A small record in flash, `otadata`, names the slot to
start. PLUGH's bootloader adds one rule to that:

- after power-on or the reset button: start `app1`, whatever `otadata` says
- after any other restart: start the slot `otadata` names

So the device always wakes up in PLUGH. The Chat key writes `app0` into
`otadata` and restarts; MeshCore then runs, and keeps running across its
own restarts, until the power goes off. PLUGH writes `app1` into `otadata`
when it starts, so that its own restarts come back to it.

The bootloader only reads. The partition table on the device is never
changed; `partitions.csv` is a copy of it that the build needs.

PLUGH stays out of the `nvs` area of flash, where MeshCore keeps its
settings and its identity. Everything PLUGH remembers is on the SD card.
Wi-Fi would by default use `nvs`; `main/wifi.c` stops the build when the
options that prevent that are not set.

## Start-up

`app_main()` in `main/main.c`:

1. Routes log messages to the serial port, so they never land on the screen.
2. Records itself as the slot to restart into.
3. Switches on the shared hardware (`m9_board_init`), then the keyboard,
   the display and the SD card. Each may fail; the status report on the
   serial port says which did.
4. Creates the folders on the card.
5. Applies the colours and size of text from the settings.
6. Starts the story task and ends.

The status report is printed at every start. It is the first thing to look
at when something does not work.

## Tasks

| Task | What runs in it |
| --- | --- |
| story task | The screens of PLUGH and the interpreter. It has a 64 KB stack, sized for the interpreter. |
| event task of ESP-IDF | Reports of the Wi-Fi driver (`wifi.c`) |
| task of the web server | The handlers of the transfer page (`transfer_server.c`) |

Almost everything happens in the story task, one thing after the other.
The web server is the exception: while the transfer screen is open, its
task changes files on the card while the story task shows the screen. They
share only a small status record, guarded by a lock.

## One story per run

Bocfel keeps its state in global variables and cannot be started twice. So
one run of the firmware plays one story. Leaving a story, or reaching its
end, restarts the firmware.

`plugh/last-story.txt` on the card holds the name of the story that is
being played. At start, `session_run()` reads it: a name means "go on with
this story", an empty file means "show the library". The Home key empties
the file and restarts.

This looks roundabout, but it makes switching off at any moment safe: the
device always comes back where the player was.

## Keys

The keyboard controller is asked for a key every 20 ms while something
waits for one. That happens in one place: `getch()` in `m9_curses.c`.

A key takes one of four roads:

- A key that is text (letters, Enter, Backspace, the arrows) is returned by
  `getch()` to whoever asked: a screen of PLUGH, or GlkTerm.
- The Map and Location keys are returned by `getch()` as Page Up and Page
  Down, but only while a story is being played. GlkTerm pages through the
  text with them, as it would in a terminal.
- The Menu, Back and Home keys are returned by `getch()` too, but only when
  a screen of PLUGH has asked for that with `m9_input_report_screen_keys`.
  Each screen handles them itself, which is what gives them the same
  meaning everywhere.
- Otherwise, and for the Chat key always, the key goes to the special key
  handler in `main.c`. While a story is being played that is where Home
  (leave the story) and Menu (open the story's menu) end up.

The story's menu is drawn from inside the interpreter's own wait for a key.
When it closes, the interpreter is told that the screen changed and draws
everything again.

## The screen

The text screen is a grid of cells: a character and its looks. Nothing is
kept as pixels. Drawing means changing cells and then calling `flush`,
which sends the changed rows to the display.

The size of the text is a font, and the font decides how many cells there
are: 40x15, 45x17 or 53x20. When the size changes, GlkTerm lays out its
windows again and the interpreter is told the new size.

A theme is a set of colours. A cell does not have a colour; it has looks
(heading, input, dim, bar) and the theme says what colour that is.

Many stories lay out a box or a menu for a screen of 80 columns. GlkTerm
keeps what falls beyond the right edge, marks the line with `>`, and shows
the rest when the text is made smaller.

## Files on the SD card

```
/sdcard/plugh/
    settings.txt            size of text, colours
    wifi.txt                remembered networks and their passwords
    last-story.txt          the story being played; empty = show the library
    upload.tmp              a story while it is received
    games/<story file>      the stories
    saves/<story file>/
        autosave            where play stopped
        autosave.screen     what the story had drawn in its upper window
        settings.txt        the size of text for this story
        *.glksave           games the player saved
```

A story is known by the name of its file. Renaming or deleting a story
takes its folder under `saves/` along.

## Not losing the player's place

The interpreter saves the state of the story every time it waits for
input. Two additions make that hold when the power goes off at a bad
moment:

- A new autosave is written to `autosave.new` and takes the place of the
  old one only when it is complete. At start, `autosave_guard.c` picks the
  newest complete file.
- The autosave holds the story but not the screen. `grid_keeper.c` keeps
  the upper window (status line, a box, a menu) in `autosave.screen` and
  puts it back when the story resumes.

The FAT file system of the card has no protection of its own against a
power failure; this guards the contents of the files, not the file system.

## Wi-Fi and the transfer page

The radio is only on in the library and the settings. It is switched off
when a story starts.

The transfer page is a web server on the M9 that runs while the transfer
screen is open. It lists the stories and can add, rename and delete them.
What keeps it safe:

- Every request must carry the code shown on the M9's screen. After five
  wrong codes there is a new one.
- A name from a request becomes part of a path only after
  `stories_is_valid_name()` has accepted it.
- An upload becomes a story only when it has arrived whole.

The connection is plain http, and passwords of Wi-Fi networks are kept
unencrypted on the card. Both are choices for a hobby device on a home
network, and both are stated in the user guide.

## Memory

The ESP32-S3 has about 300 KB of memory on the chip left for the firmware,
and 8 MB of slower extra memory (PSRAM). What goes where:

- Bocfel's tables of 134 KB live in the PSRAM
  (`components/bocfel/linker.lf`). Without that there is no room on the
  chip for Wi-Fi.
- Buffers of pixels must be on the chip: the SPI hardware reads them
  directly.
- The stack of the story task is on the chip too. While flash is being
  written the PSRAM cannot be reached, and the Chat key writes flash from
  that task.

The status report shows the free memory on the chip and its largest piece.

## Third-party code

Bocfel and GlkTerm are copied into the repository, each with a few changes.
Every change is marked `PLUGH` in the source, described in the README of
the component, and recorded as a patch (`plugh-changes.patch`) against the
original. To take a new version of either: copy the new sources and apply
the patch.

## Changing things

- **A new setting**: add it to `settings.c` and to `settings_screen.c`.
- **A new screen**: draw with `ui.h`, ask for the screen keys, return how
  the player left (`ui_left_t`), and open it from the settings screen.
- **A new colour theme**: add it to the table at the top of
  `m9_textscreen.c`, to `m9_theme_t`, and to the names in `settings.c` and
  `settings_screen.c`.
- **Another interpreter**: it must be a Glk program. Add it as a component
  next to Bocfel, let `session.c` choose by the ending of the story's file
  name, and add that ending to `stories.c`.
