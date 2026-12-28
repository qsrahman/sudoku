# Sudoku

An offline desktop Sudoku game written in C++20 with wxWidgets. See [SPECS.md](SPECS.md) for the product
specification and [PLAN.md](PLAN.md) for the development phases and progress.

**Status:** Phases 1-10 done (macOS). The game is playable with logical hints (H), reveal, auto-filled notes, a Settings dialog,
completion/failure dialogs, automatic saving (your game resumes paused at launch), persisted settings, light/dark themes and a Statistics
dialog.

![The Sudoku game in the dark theme, with pencil notes and a selected cell](docs/screenshot.png)

## Requirements

| Dependency | Version | How it is provided |
|---|---|---|
| C++ compiler | C++20 | Apple clang on macOS |
| CMake | 3.27 or newer | Installed on the system |
| wxWidgets | 3.4.x (3.4.0 tested) | Installed on the system; never fetched by CMake |
| nlohmann/json | v3.12.0 | `FetchContent`, pinned in `CMakeLists.txt` |
| Catch2 | v3.16.1 | `FetchContent`, pinned in `CMakeLists.txt` |

The first configure downloads nlohmann/json and Catch2 from GitHub, so it needs network access. The game itself
never uses the network.

### Platform support

Only **macOS** is built and smoke-tested. Windows and Linux are design targets; the code and CMake setup are kept
portable, but they are untested and not claimed as supported.

### Installing wxWidgets (macOS)

```bash
brew install wxwidgets
wx-config --version   # expect 3.4.x
```

CMake finds it through `wx-config`. For a wxWidgets installed elsewhere, point CMake at its `wx-config`:

```bash
cmake -S . -B build/debug -DwxWidgets_CONFIG_EXECUTABLE=/path/to/wx-config
```

## Build and run

```bash
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
open build/debug/Sudoku.app
```

Release build:

```bash
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

Sanitizer build (AddressSanitizer and UndefinedBehaviorSanitizer):

```bash
cmake -S . -B build/sanitize -DCMAKE_BUILD_TYPE=Debug -DSUDOKU_SANITIZE=ON
cmake --build build/sanitize
ctest --test-dir build/sanitize --output-on-failure
```

GitHub Actions ([.github/workflows/ci.yml](.github/workflows/ci.yml)) builds and tests Release and sanitizer
configurations on macOS.

## Release package (macOS)

```bash
./scripts/package-macos.sh
```

This produces `build/package/Sudoku-0.2.5-macos-arm64.dmg`, a self-contained app for **macOS 12 or newer on Apple
silicon**. Homebrew's wxWidgets cannot be bundled for this, because it only runs on the macOS version it was built
on. The script therefore downloads the wxWidgets 3.4.0 source release (34 MB, checksum-verified), builds it as
static libraries under `build/deps` the first time, then builds, tests and packages the game. Third-party licences
are in [resources/THIRD-PARTY-NOTICES.txt](resources/THIRD-PARTY-NOTICES.txt) and on the disk image.

To install, open the disk image and drag Sudoku to Applications. The app is signed ad hoc and **not notarized** (that
needs a paid Apple Developer ID), so on another Mac Gatekeeper blocks the first launch: open it once, then choose
**System Settings > Privacy & Security > Open Anyway**.

Intel Macs are not supported by the package. Versions of macOS older than the one it is built on have not been
tested.

## Project layout

- `sudoku_core` (static library): engine, game controller and session, and persistence. It contains no wxWidgets code.
- `sudoku` (executable): the wxWidgets application. All GUI code lives here.
- `sudoku_tests` (executable): Catch2 tests, linked against `sudoku_core` only and registered with CTest.

## Difficulty calibration (evaluator version 1)

Difficulty is decided by the hardest logical technique a puzzle needs, applying the simplest applicable technique
first (naked single, hidden single, pointing, box-line reduction, naked pair, hidden pair, naked triple, X-Wing).
The bands are contiguous runs of that order:

| Level | Hardest technique required |
|---|---|
| Easy | naked singles only |
| Medium | hidden singles |
| Hard | pointing, box-line reduction or naked pairs |
| Expert | hidden pairs or naked triples |
| Master | X-Wing |

Generation removes clues in random order, keeping a removal only while the puzzle stays solvable with techniques
up to the target's, so every puzzle is logically solvable and therefore has a unique solution (also re-checked
with the solver). Easy, Medium and Hard additionally stop at a random clue count (34-40, 30-36 and 26-32) so the
easier levels keep a fuller board; Expert and Master remove every clue that can go.

Measured on 3000 generation attempts per level (a one-off run of a throwaway harness, release build, Apple
silicon; not part of the repository):

| Level | Attempts that hit the target | Clues (avg, range) | Score (avg, range) | Cost per attempt |
|---|---|---|---|---|
| Easy | 100% | 37.0 (34-40) | 44.0 (41-47) | ~0.1 ms |
| Medium | 42% | 32.0 (30-36) | 56.1 (46-78) | ~0.2 ms |
| Hard | 10% | 27.6 (26-32) | 76.7 (59-104) | ~0.5 ms |
| Expert | 4% | 24.4 (21-27) | 96.5 (72-140) | ~2.6 ms |
| Master | 0.4% | 24.2 (22-26) | 102.6 (82-122) | ~2.8 ms |

"Score" is the sum of per-step technique weights. It overlaps heavily between levels, so the band is decided by
technique, not score. The generator therefore retries (default 3000 attempts or 10 s): Master needs about 230
attempts on average, roughly 0.7 s. If the budget runs out it returns a bundled, re-verified puzzle for the level.

These bands are calibrated on this generator's output only. They are not universal Sudoku difficulty standards, and
other solvers or sites will rate the same puzzle differently. Changing a technique, weight or band requires bumping
`kEvaluatorVersion`.

## Themes and accessibility

- Theme is System (default), Light or Dark. System follows the OS appearance live. On macOS and GTK, forcing Light or
  Dark switches the whole application, native controls and dialogs included, through `wxApp::SetAppearance`. On a
  toolkit without that support only the board, panel and labels are recolored and native controls keep the system look.
- All gameplay works from the keyboard: arrows move the selection, `1`-`9` enter digits or notes, `N` toggles notes,
  `L` locks a digit (pick it with `1`-`9`, then Space or Enter, or a click, enters it; right-click notes it),
  `H` requests a hint, Backspace/Delete erase, Tab moves between controls. Warnings use shapes (borders, a mark) as
  well as colour.
- The board is a custom-drawn control and is not exposed to screen readers; the surrounding controls are native.
- There are no animations and no sound.

## Data location

Everything is stored locally under the per-user application data directory (`wxStandardPaths`; on macOS
`~/Library/Application Support/Sudoku/`):

| File | Contents |
|------|----------|
| `settings.json` | Settings and window size/position |
| `saves/current-game.json` | The game in progress (restored paused at launch) |
| `saves/completed-games.json` | One record per finished game (completed, failed, abandoned); statistics are computed from it |

Files are versioned JSON, written to a temporary file and renamed into place. An unreadable file is moved aside to
`<name>.corrupt` and the app starts from defaults. A statistics log with some invalid records is copied there
before those records are dropped. Deleting the folder resets everything.
