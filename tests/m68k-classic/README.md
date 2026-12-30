# Guest fixtures of the classic environment

Each directory with a `run.sh` is a small 68k program of Darling's own, built with m68k-elf binutils and run by the classic launcher in an
installed Darling that has `ppc` in `DARLING_EMU_GUESTS`. The `check_*.c` files beside them are host tests that the build registers itself.

## Running all of them

    DPREFIX=<prefix of its own> M68K_TC_PREFIX=<binutils prefix> tests/m68k-classic/run-all.sh <new output directory> [x11|wayland]

`run-all.sh` makes the window session (Xvfb with xfconfd and xfwm4, or a headless sway with floating windows and the input helpers of
cocotron's tests), runs every fixture, each case of those that take one, and writes `summary` and one log per run. Names after the mode run
only those: `run-all.sh out x11 wingrow1 cscreen1:flag`. It needs the Darling to be run first in `PATH`, python3 with PIL, xdotool and
ImageMagick (X11), or grim, wtype, wayland-scanner and a C compiler (Wayland).

The prefix must have nothing else running in it, and its `org.darlinghq.classic` settings are written and deleted.

## Running one

    <fixture>/run.sh <scratch directory> [model]

The header of each `run.sh` says which arguments it takes and what it needs.

- `cfm68k` builds Darling's Rez on the host, which needs Boost (`BOOST_PREFIX`, or `REZ` for a Rez that exists; `common/rez.sh`).
- `stack1` and `stack2` need an X server with an EWMH window manager, and say `SKIP` elsewhere.
- On Wayland, the fixtures that type or point need `KEYS_INJECTOR` and `WAYLAND_POINTER` (cocotron's `tests/virtual-keyboard-keys.c` and
  `tests/appkit-global-menu/wl-input.c`; `run-all.sh` builds both).

## In ctest

`tests/src/CMakeLists.txt` registers the ones that run unattended in a few seconds as `classic_<fixture>_run`. They are skipped without the
binutils (`M68K_TC_PREFIX`), and those with windows without a display. Those left to `run-all.sh` need pointer or key input, take longer,
change settings of the prefix, or need a particular window manager.
