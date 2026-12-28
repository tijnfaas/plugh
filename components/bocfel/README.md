# Bocfel

Bocfel is a Z-machine interpreter by Chris Spiegel, released under the MIT
licence (see `src/LICENSE`).

The files in `src/` are a copy of `terps/bocfel` from Gargoyle release 2026.2
(commit 850c43a), which contains Bocfel 2.7, with two changes. The exact
changes are recorded in `plugh-changes.patch`.

- `patches.cpp`: the two tables of game patches are built the first time
  they are used, instead of when the firmware starts. Building them needs
  more stack than an ESP32 has available before its scheduler runs.
- `screen.cpp`: text for the upper window is printed whatever the column.
  Bocfel itself prints nothing beyond the right edge of that window. The
  Glk library of PLUGH keeps what falls beyond the edge and shows it when
  the window gets wider (see the `glkterm` component), so that a box or a
  menu laid out for a wide screen loses nothing on the M9.

- Bocfel: https://cspiegel.github.io/bocfel
- Gargoyle: https://github.com/garglk/garglk

Bocfel is built as a Glk program; the Glk library is in the `glkterm`
component.

`bocfel_run.cpp`, `include/` and `CMakeLists.txt` are part of PLUGH.
