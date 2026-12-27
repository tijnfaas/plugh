# Bocfel

Bocfel is a Z-machine interpreter by Chris Spiegel, released under the MIT
licence (see `src/LICENSE`).

The files in `src/` are a copy of `terps/bocfel` from Gargoyle release 2026.2
(commit 850c43a), which contains Bocfel 2.7, with one change.

The change is in `patches.cpp`: the two tables of game patches are built the
first time they are used, instead of when the firmware starts. Building them
needs more stack than an ESP32 has available before its scheduler runs. The
exact change is recorded in `plugh-changes.patch`.

- Bocfel: https://cspiegel.github.io/bocfel
- Gargoyle: https://github.com/garglk/garglk

Bocfel is built as a Glk program; the Glk library is in the `glkterm`
component.

`bocfel_run.cpp`, `include/` and `CMakeLists.txt` are part of PLUGH.
