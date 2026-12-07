# Sudoku Pro

A Sudoku game for Windows, written in C++ with plain Win32 GDI — no external
dependencies.

- Random puzzle generation with a guaranteed unique solution
- Three difficulty levels (Easy / Medium / Hard)
- "Show Solution" toggle (green = correct entries, red = wrong)
- Mouse and keyboard controls, high-DPI aware pixel-perfect rendering

## Controls

| Input | Action |
|---|---|
| Click / arrow keys | select a cell |
| 1-9 (top row or numpad) | fill the selected cell |
| Backspace / Delete / 0 | clear the selected cell |
| R | new random puzzle |
| Esc | reset |

## Build

Requires a MinGW-w64 toolchain (`g++`, `mingw32-make`) on PATH:

```
mingw32-make          # build sudoku.exe and the tests
mingw32-make test     # build and run the logic tests
mingw32-make run      # launch the game
```

A prebuilt `sudoku.exe` is included in the repo — just double-click it.
It is statically linked (no runtime DLLs required), so it runs on any
Windows x64 machine.

## Tests

- `tests/logic_test.cpp` — deterministic tests for the puzzle
  generator/solver: full-grid validity, unique solution, per-difficulty
  given counts, and the built-in puzzles.
- `tests/gridtest.cpp` — renders the grid layout headlessly into
  `gridtest.ppm` for visual verification.

## Author

Pengchao L — https://github.com/pengchaol/sudoku_cpp
