# 52 Cards

An incremental game about the most unlikely shuffle there is. Deal a 52-card
deck until it lands in perfect order: Hearts 2 to Ace, then Diamonds, Clubs
and Spades. Every deal pays for the cards that land in the right place, and
the points buy upgrades that bend the shuffle until the impossible (1 in
8.07×10⁶⁷) becomes likely.

You play at a table by a window on a rainy night. The cards flip down onto
the table in four rows, one per suit, with Hearts at the back and Spades
nearest you. A candle flickers, the tea steams, and Mochi the cat naps by
the window. Mochi sleeps through most deals, looks up for a new record and
sits up for a perfect deck, and purrs if you stroke them. The odds are
written in the mist on the glass, and the upgrades and records are kept in a
notebook beside you.

![The table mid-game](docs/screenshots/mid-game.png)

It is a native PC game written in C++17 on [raylib](https://www.raylib.com)
5.5. raylib is bundled in `external/`, so there is nothing else to install.
It runs on Windows, Linux and macOS (and the Steam Deck), and it plays with
mouse, keyboard or gamepad. Design notes and a review of every part of the
game are in [DESIGN.md](DESIGN.md).

## Playing

| Input | Action |
|---|---|
| Mouse | Click **Shuffle** (or the deck) and the upgrades in the notebook; hold an upgrade to keep buying; hover over anything for details; click the writing on the window for another comparison |
| Space | Shuffle and deal |
| 1–8 | Buy suit (1–4) and court-card (5–8) upgrades |
| 9 / 0 | Quick Hands (deal speed) / Tidy Piles (sorts strays into their suit) |
| A | Auto-Deal: buy it, then switch it on and off |
| S | Open a sticker pack (buy one, or open a found one) |
| Arrows, Tab, Enter | Move between buttons and press them |
| Esc / Backspace | Menu / back |
| F11 or Alt+Enter | Full screen |
| F5 | Reload your own art from the `art` folder |
| Gamepad | Stick/D-pad to move, A select, B back, X shuffle, Y Auto-Deal, LB stickers, Start menu |

**Stickers** bend the rules for one deck. A pack shows three; keep one
and stick it on a card's place on the table. A Magnet helps the card under it and its
neighbours, a Spotlight multiplies an exact card's points, and Rainbow
doubles a deal that lands cards in every suit. Some care where they sit and
some work from anywhere. You start with 3 spots and can have up to 8.
Click a sticker to move it. Packs cost points, and a few are found free
along the way. Every kind you keep goes into the Sticker album.

**After the first perfect deck** you can keep shuffling, or *seal* the deck
(from the win screen or the Esc menu). Sealing starts a new deck from zero
and pays Seals, which buy permanent talents in the Workshop: bigger points,
cheaper upgrades, a head start. After three sealed decks, House Rules offer
optional challenges with bigger rewards. Sealed decks and the card backs you
earn are kept in the Collection. The design is in
[docs/ENDGAME.md](docs/ENDGAME.md).

The game saves on its own every 30 seconds, shortly after purchases and on
quit. A copy of the previous save is kept as `save.txt.bak`.

| OS | Save folder |
|---|---|
| Windows | `%APPDATA%\52 Cards\` |
| Linux | `$XDG_DATA_HOME/52cards/` (normally `~/.local/share/52cards/`) |
| macOS | `~/Library/Application Support/52 Cards/` |

## Your own art

Most of the game's pictures can be swapped for your own pixel art. That covers
the cards and their backs, Mochi, the table, the view from the window, the
candle, the mug, the stickers, the icons and the menu paper. Draw a PNG at
the given size, save it in the `art` folder, and press F5 in the game.
Anything you haven't drawn yet keeps the built-in look.

[art/README.md](art/README.md) lists all 22 pictures with their sizes and
explains what to draw in each. The kit sits beside it:

| Folder | What's in it |
|---|---|
| `art/templates/` | A blank template with guide lines for each picture |
| `art/current/` | The built-in art, to paint over |
| `art/guides/` | A labelled sheet for each picture |
| `art/palette/` | The game's colours for your editor |

## Building

You need CMake 3.16+ and a C++17 compiler. Ninja is optional but quick.

### Linux

Install the compiler and the X11/OpenGL headers that GLFW builds against.

Debian / Ubuntu / SteamOS (desktop mode with a dev setup):

```bash
sudo apt install build-essential cmake ninja-build libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
```

Fedora:

```bash
sudo dnf install gcc-c++ cmake ninja-build libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel
```

Arch:

```bash
sudo pacman -S base-devel cmake ninja libx11 libxrandr libxinerama libxcursor libxi mesa
```

Then configure, build and run:

```bash
cmake -S . -B build -G Ninja
```

```bash
cmake --build build
```

```bash
./build/52Cards
```

The game uses X11, which also works on Wayland desktops through XWayland.
`cmake --install build` installs the binary, a menu entry and an icon.

### Windows

With Visual Studio 2022 (the CMake setup supports MSVC, but only the MinGW
build below was compiled for this release):

```bash
cmake -S . -B build
```

```bash
cmake --build build --config Release
```

With MSYS2 (UCRT64 shell: `pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja`):

```bash
cmake -S . -B build -G Ninja
```

```bash
cmake --build build
```

MinGW builds produce a single static `52Cards.exe` (about 3 MB) with its icon
and version info. It needs no DLLs beyond those Windows ships.

### Cross-compiling for Windows from Linux

```bash
sudo apt install g++-mingw-w64-x86-64
```

```bash
cmake -S . -B build/windows -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake
```

```bash
cmake --build build/windows
```

### macOS

```bash
cmake -S . -B build -G Ninja
```

```bash
cmake --build build
```

This makes `build/52Cards.app` with its icon. The macOS build is set up but
has not been tested yet; see "Platforms" in DESIGN.md.

### Release packages

```bash
scripts/package.sh
```

This writes everything to `dist/`: a Linux tarball, a Windows zip (when the
MinGW cross compiler is installed), a source zip and `SHA256SUMS.txt`.

A Linux binary built the usual way needs at least the glibc of the machine
that built it. When [zig](https://ziglang.org) is available (on the PATH, or
via `ZIG=/path/to/zig`), the script uses it as the C/C++ compiler and targets
glibc 2.28. The binary then runs on any distribution from 2019 on, and it
links nothing but glibc (X11, OpenGL and audio are loaded at run time).
`pip install ziglang` is an easy way to get zig: then use
`ZIG="python3 -m ziglang" scripts/package.sh`.

## Testing

```bash
ctest --test-dir build --output-on-failure
```

| Test | What it does |
|---|---|
| `core_rules` | 8,200+ checks on the rules: deals are always valid permutations, the shuffle is uniform with no upgrades, the exact perfect-deal formula matches simulation (with and without stickers), scoring, prices, saves, number formatting, sealing, talents, House Rules, Tidy Piles, stickers and packs, and the odd-facts picker at every magnitude |
| `game_smoke` | Starts the real game and plays it from `tests/smoke.txt` with clicks and keys: deal, buy, auto-deal, pause, settings, title screen, a perfect deck, the win screen, found sticker packs, placing and moving a sticker, and the album (41 checks) |
| `game_endgame` | Plays the endgame from `tests/endgame.txt`: seal decks, buy talents, play a House Rule, pick a card back, and reload it all from the save (39 checks) |
| `game_soak` | A long session (`tests/soak.txt`): every screen and menu, ten window sizes, full screen, tooltips everywhere, extreme numbers (25 checks; about 2 minutes, labelled `soak`; skip it with `ctest -LE soak`) |

On Linux the game tests need a display, so CMake registers them only when
`xvfb-run` is installed (`sudo apt install xvfb`). They run the game under a
virtual X server.

For memory errors and undefined behaviour, build with sanitizers and run the
same tests:

```bash
cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="-fsanitize=address,undefined" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
```

```bash
cmake --build build/asan && ctest --test-dir build/asan --output-on-failure
```

## Tools

**Command line.** `52Cards --help` lists the options:

| Option | Use |
|---|---|
| `--window WxH` | Open a window of this size |
| `--data DIR` | Keep the save and settings in DIR (a separate profile, or tests) |
| `--seed N` | Seed the shuffles so runs repeat exactly |
| `--fixed-dt` | Advance exactly 1/60 s per frame |
| `--script FILE` | Drive the game from a script (implies `--fixed-dt`); the commands are listed in `src/game/script.hpp` |
| `--no-audio` | Don't open an audio device |
| `--export-audio DIR` | Write every sound effect, the music loop and the rain loop as WAV files |
| `--art DIR` | Take your own art from DIR in place of the `art` folder |
| `--no-art` | Use only the built-in art |
| `--export-art DIR` | Write the art kit (templates, built-in art, guide sheets, palette) into DIR; `--export-art art` remakes the one in the repository |

Scripts click, press keys, set up game states, check them (`expect ...`) and
take screenshots (`shot file.png 2`). The game tests and the screenshots in
`docs/` are made this way. A failed check makes the game exit with code 2.

**Balance simulator.** `52cards_sim` plays the game thousands of times with a
scripted player and reports when the milestones happen:

```bash
./build/52cards_sim --runs 200 --strategy value
```

`--strategy cheapest` changes the buying strategy. `--timeline` prints one run
minute by minute, and `--table` prints the odds and income at every upgrade
level. `--set name=value` tries a balance change without rebuilding, for
example `--set suitCostGrowth=1.8`. The names are the fields of `Balance` in
`src/core/rules.hpp`.

**Icon.** `tools/make_icon.py` (needs Pillow) redraws the 16×16 pixel icon
into `assets/` as .ico, .icns and .png.

**Cat.** `tools/make_cat.py` (needs Pillow) draws Mochi's ten frames
(asleep, looking round, sitting up) and writes them into
`src/game/cat_frames.inc`, with a preview image:

```bash
python3 tools/make_cat.py cat-preview.png src/game/cat_frames.inc
```

## Layout

```
src/core/      rules, shuffle, scoring, prices, saves: plain C++, no graphics
src/game/      the game: screens, rendering, UI, sound, input (uses raylib)
tools/         balance simulator, icon and cat generators
tests/         unit tests and game scripts
assets/        icons, Windows resource, Linux .desktop file, player README
cmake/         MinGW-w64 toolchain file
scripts/       release packaging
docs/          screenshots, the endgame design (ENDGAME.md)
art/           the art kit: templates, built-in art, guide sheets, palette (art/README.md)
external/      raylib 5.5, unmodified (zlib license)
```

`src/core` has no dependency on raylib. The tests and the simulator use it,
and a port to another engine or platform can reuse it unchanged.

## License

The game's own code doesn't have a license yet. Choose one before
publishing. raylib is under the zlib/libpng license
(`external/raylib/LICENSE`), and the release packages include that file.
