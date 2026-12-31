# Using PLUGH

PLUGH turns the ThinkNode M9 into a device for playing interactive fiction:
stories you read and steer by typing what you want to do. MeshCore stays on
the device and is one key away.

This guide assumes PLUGH is installed. See [INSTALL.md](INSTALL.md) for
that.

## The keys

| Key | What it does |
| --- | --- |
| **Enter** | Choose, open, confirm |
| **Up / Down** | Move through a list; in a story, bring back a command you typed before |
| **Left / Right** | Change a setting; in a story, move within the line you are typing |
| **Back** (bent arrow) | One step back. Does nothing inside a story. |
| **Home** (house) | To the library, from anywhere |
| **Menu** (speech balloon with lines) | Settings in the library; the story's menu in a story |
| **Map** | In a story: a page back in the text |
| **Location** (pin) | In a story: a page forward |
| **Chat** (speech balloons) | Start MeshCore |
| **Backspace** | Remove a character; forget a Wi-Fi network |

Map and Location only do something inside a story.

## Switching the M9 on

The M9 always starts in PLUGH. If you were in a story when you switched it
off, you are back in that story, at the same place. Otherwise you see the
library.

## MeshCore

Press **Chat** to start MeshCore. The M9 restarts and MeshCore runs as
usual, until you switch the device off. The next time you switch it on,
PLUGH is back.

There is no key in MeshCore that leads to PLUGH: switch the M9 off and on.

PLUGH does not touch MeshCore's settings, its identity or its messages.
While PLUGH runs, the LoRa radio is off: the M9 receives no messages and
does not repeat any.

## Adding stories

PLUGH comes without stories. You add them from a computer or a phone on
the same Wi-Fi network.

1. In the library, press **Menu**.
2. Open **Wi-Fi**, choose your network and type its password.
3. Go **Back** and open **Transfer**.
4. The screen shows an address, such as `http://192.168.1.23`, and a code
   of four digits. Type the address in a browser.
5. Type the code in the page.
6. Choose a story file and add it.

The page also lists the stories on the M9, and can rename and delete them.
Deleting a story deletes its saved games too.

The page only works while the Transfer screen is open. Press **Back** to
close it. Every time you open it there is a new code.

Next time, step 2 is not needed: Transfer connects by itself to a network
it knows.

### Where to find stories

The [Interactive Fiction Database](https://ifdb.org) lists thousands of
stories, with reviews, and most of them are free. PLUGH plays stories for
the Z-machine: files that end in `.z3`, `.z5`, `.z8` or `.zblorb` (and the
rarer `.z1`, `.z2`, `.z4`, `.z7`, `.zlb`). On a story's page at IFDB, look
for a download with one of those endings.

Three to start with: *Adventure* (the cave that started it all, and where
the word PLUGH comes from), *Curses* and *Anchorhead*.

Files for other systems, such as `.ulx` and `.gblorb` (Glulx) or `.t3`
(TADS), do not work.

## The library

The library lists your stories by name. A story you have started shows
`continue` behind its name.

- **Up / Down**: move through the list
- **A letter**: jump to the first story that starts with it
- **Enter**: play
- **Menu**: settings

## Playing

Type what you want to do and press Enter. Most stories understand `look`,
`inventory` (or `i`), directions such as `north` (or `n`), and `help`.

- When there is more text than fits, `[more]` appears. Press any key.
- **Up / Down** bring back commands you typed before, to send them again or
  change them.
- **Map** pages back through text that has left the screen, **Location**
  pages forward again. While you are looking back, `[more]` shows in the
  corner. You need not page all the way forward: start typing and the
  story is back where you were.
- You do not need to save before you switch off: PLUGH remembers where you
  are, also when the battery runs out.
- `save` and `restore` work as in any interpreter and ask for a name. Use
  them before you try something risky.
- `restart` begins the story anew; `quit` ends it and returns to the
  library.

**Menu** opens a small menu over the story:

- **Text size**: for this story only. Left and Right change it.
- **To the library**: leave the story. It continues from here next time.

**Home** leaves for the library at once.

### A `>` at the right edge

Some stories draw a box or a menu wider than the screen. A `>` in the last
column means the line goes on. Make the text smaller (Menu, Text size) to
see the rest.

## Settings

Press **Menu** in the library.

| Setting | Choices |
| --- | --- |
| **Text size** | Large (40 columns, 15 lines), Medium (45 by 17), Small (53 by 20) |
| **Colours** | Lantern, Amber, Phosphor, Paper |
| **Wi-Fi** | Join or forget a network |
| **Transfer** | Open the page for adding and managing stories |

The text size here is the one new stories start with. A size you choose
inside a story stays with that story.

### Wi-Fi

The list shows the networks in range, the strongest first. **Enter** joins
one; **Backspace** forgets a network the M9 remembers. The M9 remembers up
to eight networks.

The password is shown while you type it, since the keyboard is small and a
mistake is easily made.

Wi-Fi is only on in the library and the settings. It goes off when a story
starts.

## Good to know

- **Passwords of Wi-Fi networks are stored on the SD card, unencrypted.**
  Someone who has the M9 in hand can read them.
- **The transfer page is not encrypted** (http, not https). Use it on a
  network you trust. The code on the screen keeps others on the network
  from changing your stories; it does not hide what is sent.
- Everything PLUGH keeps is in the folder `plugh` on the M9's SD card:
  stories in `plugh/games`, saved games in `plugh/saves`.

## When something is wrong

| What you see | What to do |
| --- | --- |
| "The SD card could not be read." | The card inside the M9 does not answer. Switch off and on. |
| "No known Wi-Fi network in range." | Open Wi-Fi in the settings and join a network first. |
| "The saved password is not right." | Forget the network (Backspace in the Wi-Fi list) and join it again. |
| The page asks for the code again | The Transfer screen was closed and opened, which gives a new code; or a wrong code was typed five times. Use the code now on the screen. |
| The address does not open | The computer or phone must be on the same network as the M9. Type `http://` in front of the address; some browsers try `https://` and fail. |
| A story does not appear in the library | Its file name must end in one of the endings listed above. |
| The M9 starts MeshCore, not PLUGH | Switch it off and on with the power switch. PLUGH starts after power-on; MeshCore keeps running through its own restarts. |
