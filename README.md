# The Golden Septim 1.00 - SKSE plugin source

This is the source of `GoldenSeptim.dll` and its UI pages. You do not need it to play.

## What is inside

| Folder | What it has |
|---|---|
| `src/` | The plugin (C++23, CommonLibSSE-NG). `main.cpp` starts everything; every game or hall has its own file. |
| `src/games/` | The game rules without any Skyrim code (slots, roulette, fights, dice, cards). |
| `src/layout_gen.h` | Generated from `casino_layout.json` by `gen_layout.py`: the tables, seats and spots of the tower. |
| `tests/` | Tests for the game rules and the layout (any C++20 compiler). |
| `assets/` | The ini, the translation template and the Magelight UI pages (HTML / JS). The page images are in the main mod. |
| `xmake.lua` | The build file. |

## Build

1. Install [xmake](https://xmake.io) 3.x and Visual Studio 2022 (C++ workload).
2. Put CommonLibSSE-NG in `lib/commonlibsse-ng` inside this folder.
3. Open a terminal here and run `xmake`.

The DLL and the files to install end up in `dist/GoldenSeptim/`.

## Tests (optional)

```
cl /std:c++20 /EHsc /O2 /Isrc tests\test_games.cpp && test_games.exe
cl /std:c++20 /EHsc /O2 /Isrc tests\test_slots_odds.cpp && test_slots_odds.exe
```

## Requirements to run

SKSE64, Address Library for SKSE Plugins, Magelight UI 1.9.0 or newer, and GoldenSeptim.esp from the main mod.
