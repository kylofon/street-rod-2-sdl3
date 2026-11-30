# Street Rod 2 (the launcher)

`Street Rod 2.exe` starts `sr2port`, the SDL3 port of Street Rod 2: The Next Generation (California Dreams, 1991),
with the options chosen in its window. It is built with [wxWidgets](https://www.wxwidgets.org/) 3.2 from the
platform's own controls.

## Design (follows AotP Enhanced)

Modelled on the Aces of the Pacific Enhanced launcher (`AcesOfThePacificEnhanced/launcher`):

* One non-resizable `wxFrame` (no maximize) with a `wxSimplebook`: the **Game** page, and the Game settings pages
  that replace it while open (`OpenPage` / `ClosePage`): the section's controls, then Apply / Cancel (Key bindings also Default), Apply the default button, Esc = Cancel. Only a page of several sections (Graphics: Window and Video boxes; Key
  bindings) has a bold heading, with a blue (i) after it holding its intro; Options and Sound start with their
  controls, Sound with an (i) at the end of the first row. Opening a page snapshots the
  options (`before_`), Cancel puts them back, Apply saves them to `settings.ini`. Every page has the same width,
  520 DIP (`FitWidth`; 780 for Key bindings, which can't fit in it), and the window takes the height of the page shown
  (`FitPage`); every Game settings item is disabled while a page is open.
* Menu bar: **File** (Preferences, Exit), **Game settings** (pages), and a top-level **About** (a native menu item on
  Windows that acts at once, shown with a task dialog with links; a normal dialog elsewhere). Preferences holds
  "Always on top".
* Main page = only the **Game files** box (Folder / Program rows with Browse, the fields stretching to the row, and a
  status line with a warning icon that wraps instead of widening the window), then **Play** (default button,
  `&Play`) and Close.
* Layout in DIP (`FromDIP`), mnemonics on every label, tooltips, no grey text (notes are (i) icons, `InfoIcon`, with a tooltip),
  `Bold().Scaled(1.2)` page headings.
* Settings in `settings.ini` (`wxFileConfig`, no escaping) under `%APPDATA%\<app name>` or
  `$XDG_CONFIG_HOME/<app-name>`, written on Apply, Play and Close; sections `[Game]`, `[Preferences]`, `[Windows]`
  (position, restored only if still on a monitor). A folder/program left at its default is stored empty so it
  follows the launcher.
* Values are validated and clamped when read; defaults are in one place (`OptionsFromSettings`).
* The command line is built in one function (`GameArguments`); `LaunchGame` checks the program exists, runs it with
  `wxExecute` async in the program's folder (own errors silenced by `wxLogNull`), and shows a message box on failure.
* The game folder is validated by a list of required files (any case); Play stays disabled and the status line names
  the first missing file. Re-checked on every window activation.
* The window position, not the size, is remembered; the app icon is drawn in code (`icon.cpp`) and also written to
  `app.ico` (`make_icon.py`) for Explorer.
* `version.h` feeds both `app.rc` (VERSIONINFO) and the About box; `app.manifest` asks for Common Controls 6, DPI
  awareness and the Windows 10 compatibility entry.
* CMake: standalone or a subdirectory of the game (output `Street Rod 2.exe`, `WIN32`, C++17, `-Wall -Wextra`), wx via
  CONFIG or `FindwxWidgets`, MinGW links the C++ runtime statically, and a post-build step copies the DLLs it needs
  (`copy_dlls.cmake`). The game's CMake has `-DSR2_LAUNCHER=AUTO|ON|OFF`.

Left out on purpose (Enhanced-only, this port is faithful): the Graphics and Aircraft size pages, game speed, aspect,
and resolution/widescreen options. Key bindings follow the Aces of the Pacific port (`aotpport/launcher/keys.cpp`).

## The window

The window shows the game files and Play. **Game settings** has, in this order: **Options…**, **Graphics…**,
**Sound…**, **Key bindings…**; each opens its page in the window's place.

* **Game files**: **Folder** (`--game-dir`, default `Game` beside the launcher; needs `SR.EXE`, `LIB1`, `LIB2`,
  `LIB3`, `SR2_DATA`) and **Program** (`sr2port.exe`, default beside the launcher). The line below says which file is
  missing or how many saved games (`HOTROD0..14.SAV`) the folder has; the Folder's tooltip says it must be writable.
  **Play** stays greyed out until both are there.
* **Game settings > Options**: the game's own switches **Demo** (`demo`), **No mouse** (`nomouse`) and **No upper
  memory** (`nouemem`).
* **Game settings > Graphics**: a **Window** box with **Window size** (`--scale` 1..6, 320x240 times it) and **Start
  in full screen** (`--fullscreen`; Alt+Enter switches), and a **Video** box with the original's video menu (**EGA**
  shown as VGA, **VGA**; CGA, Hercules and Tandy are greyed out, "not supported by the port"), passed as the switch
  `e` / `v`.
* **Game settings > Sound**: the original's sound options menu (**AdLib** or **Normal** = PC speaker), passed as
  `adlib` / `speaker`. With both menus answered the game skips its text menus.
* **Game settings > Key bindings**: one key button per action; click it and press the new key (Esc cancels, **No key**
  leaves the action without one). A key already used by another action asks first and takes it from that action. Keys
  not on their default show in bold. **Default** puts every key back, **Apply** keeps the keys (saved in
  `settings.ini`, `[Keys]`, only then), **Cancel** or Esc goes back without changing them. Rebindable: **Driving**
  (gas, brake, steer left / right, shift, shift up, shift down; only while driving, so the arrows and Space still move
  the pointer and click in the garage and menus) and **Game** (music on / off, sound on / off). A key is one physical
  key: the game reads no Shift / Ctrl / Alt combinations, so Ctrl, Shift and Alt can be keys of their own; the lock
  keys can't be used. "Keys that keep their job": arrows / keypad and Space / Ins / keypad 0 for the pointer, Ins and
  keypad 0 also shift, the mouse, Esc, Alt+Enter, and the gamepad.
* **File > Preferences**: always on top. **About**: version, author and links.

Command line contract with `sr2port`: `--game-dir D --scale N [--fullscreen] [--keys LIST] {e|v} {adlib|speaker}
[nomouse] [demo] [nouemem]`. `--keys` lists only the actions not on their default keys, `name=code` (XT make code,
`0x100` = grey key, `0` = no key), e.g. `--keys gas=0x11,brake=0x1F`; nothing is passed with the default keys. `"Street Rod 2.exe" --print-command` prints the line the saved settings would run and exits (no window).

Everything is remembered in `%APPDATA%\Street Rod 2\settings.ini` (`~/.config/street-rod-2` on Linux). Delete the
file to go back to the defaults.

## Building

Needs CMake 3.24, a C++17 compiler and wxWidgets 3.2 (MSYS2 `mingw64`: `mingw-w64-x86_64-wxwidgets3.2-msw`;
Debian and Ubuntu: `libwxgtk3.2-dev`). The game's build builds it beside `sr2port.exe` when wxWidgets is found
(`-DSR2_LAUNCHER=ON` requires it, `OFF` leaves it out):

```bash
cmake -S sr2port -B sr2port/build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DSR2_LAUNCHER=ON
cmake --build sr2port/build
```

It also builds on its own (`cmake -S sr2port/launcher -B launcher/build -G Ninja`); then choose the program in the
window or copy the launcher next to it.

On Windows the build copies every DLL the launcher and the game need beside them (`copy_dlls.cmake`). Keep them with
the `.exe` files in a release. The C++ runtime of the launcher itself is linked in.

## Files

* `app.cpp`: the wxWidgets application and `--print-command`.
* `launcher.h`, `launcher.cpp`: the window (the main page, the Game settings pages, menus, Preferences) and the
  About box.
* `game.h`, `game.cpp`: the file checks, the options, the command line and starting the game.
* `keys.h`, `keys.cpp`: the rebindable actions (the same names and defaults as `src/keymap.c`), the keys that keep
  their job, key names, `--keys` and the "Press new key" prompt.
* `settings.h`, `settings.cpp`: `settings.ini`.
* `icon.h`, `icon.cpp`, `make_icon.py`, `app.rc`, `app.manifest`, `app.ico`, `version.h`: icon, visual styles, DPI
  awareness, version info.
* `copy_dlls.cmake`: the post-build DLL copy (also used by the game's build).
* `CMakeLists.txt`: the build, standalone or from the main project.
