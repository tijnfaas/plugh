# GlkTerm

GlkTerm is a Glk library for text terminals by Andrew Plotkin, released under
the MIT licence (see `src/LICENSE`).

The files in `src/` are a copy of GlkTerm 1.0.4 from
https://github.com/erkyrath/glkterm, with eight changes. Each is marked with
`PLUGH` in the source, and the exact changes are recorded in
`plugh-changes.patch`.

- `gtoption.h`, the file GlkTerm provides for adapting it to a system: the
  options for Unix signals are switched off, because the M9 has none, and
  the name of the port is filled in.
- `gtfref.c`: a mistake is corrected that made a save and its restore
  disagree about the file name when the name was typed without a suffix.
  `glkterm_set_save_folder()` (see `include/glkterm_run.h`) names the folder
  for the files the player saves, instead of the folder of the game file.
  And on a screen narrower than 60 columns the question for a file
  name is short ("Save as:", "Load:"), so that there is room to type.
- `gtmessin.c`: a file name that is longer than the room on the line scrolls
  sideways instead of running off the screen.
- `gtw_buf.c`: when there is more text than fits on the screen, a `[more]`
  marker shows that a key press is needed. GlkTerm itself waits without
  showing anything. The next page repeats the last line, because the marker
  covers the end of it.
- `gtw_buf.c` (third change): paging back moves one line less than a
  page, like paging forward. While the text is scrolled back the `[more]`
  marker covers the end of the bottom line; this shows that line again.
- `gtwindow.c`: what the player typed gets a look of its own (`A_INPUT`,
  an addition of the M9's curses subset) instead of bold, so that the M9
  screen can show it in its own colour.
- `gtw_grid.c`: a grid window keeps what is printed beyond its right edge,
  up to 80 columns, instead of wrapping it to the next line. A line with
  text beyond the edge shows `>` in its last column, and the rest appears
  when the window gets wider. Games that lay out a box or a menu for a wide
  screen then lose nothing on the narrow screen of the M9.
- `gtw_buf.c` (second change): when the width of a text window changes,
  the place the player has read up to is kept. GlkTerm itself starts again
  at the first line.
- `gtevent.c`: `glkterm_skip_first_page_breaks()` (see
  `include/glkterm_run.h`) lets the text printed before the first input
  pass without page breaks. PLUGH uses it when a story is resumed.
  The event loop also calls PLUGH's grid keeper before it waits for input.
  `glkterm_screen_size_changed()` makes GlkTerm lay out its windows again
  after the size of the text has changed; GlkTerm itself learns of a new
  screen size from a Unix signal.

`grid_keeper.c` is part of PLUGH: it keeps what a story has drawn in its
grid window in a file, and puts it back when the story is resumed.

`glkterm_run.c`, `include/` and `CMakeLists.txt` are part of PLUGH.
