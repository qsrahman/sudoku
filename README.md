# Sudoku

An offline desktop Sudoku game written in C++20 with wxWidgets. See [SPECS.md](SPECS.md) for the product
specification and [PLAN.md](PLAN.md) for the development phases and progress.

**Status:** Phases 1-2 done (build foundation, board model and validation). The application opens an empty
window; gameplay is not implemented yet.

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
open build/debug/sudoku.app
```

Release build:

```bash
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

## Project layout

- `sudoku_core` (static library): engine, game controller and persistence. It contains no wxWidgets code.
- `sudoku` (executable): the wxWidgets application. All GUI code lives here.
- `sudoku_tests` (executable): Catch2 tests, linked against `sudoku_core` only and registered with CTest.

## Data location

Settings and saves will be stored under the per-user application data directory (via `wxStandardPaths`).
Nothing is written yet.
