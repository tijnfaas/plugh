# Bocfel

Bocfel is a Z-machine interpreter by Chris Spiegel, released under the MIT
licence (see `src/LICENSE`).

The files in `src/` are a copy of `terps/bocfel` from Gargoyle release 2026.2
(commit 850c43a), which contains Bocfel 2.7, with four changes. The exact
changes are recorded in `plugh-changes.patch`.

- `patches.cpp`: the two tables of game patches are built the first time
  they are used, instead of when the firmware starts. Building them needs
  more stack than an ESP32 has available before its scheduler runs.
- `process.cpp`: the message "Continuing last session from autosave" is
  left out. On the M9 a story always continues where it stopped, and the
  message took two of the fifteen lines of the screen.
- `screen.cpp`: text for the upper window is printed whatever the column.
  Bocfel itself prints nothing beyond the right edge of that window. The
  Glk library of PLUGH keeps what falls beyond the edge and shows it when
  the window gets wider (see the `glkterm` component), so that a box or a
  menu laid out for a wide screen loses nothing on the M9.

- `stack.cpp`: a new autosave is written to a file of its own and takes
  the place of the old one only when it is complete. Bocfel itself writes
  over the old one, which leaves nothing to continue from when the power
  fails during the write. `autosave_guard.c`, part of PLUGH, finds the
  newest complete autosave when the interpreter starts.

- Bocfel: https://cspiegel.github.io/bocfel
- Gargoyle: https://github.com/garglk/garglk

Bocfel is built as a Glk program; the Glk library is in the `glkterm`
component.

`bocfel_run.cpp`, `autosave_guard.c`, `linker.lf`, `include/` and
`CMakeLists.txt` are part of PLUGH.
