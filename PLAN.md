# Sudoku Desktop Game — Development Plan

**Technology:** C++20, wxWidgets 3.4.x, CMake  
**Product scope:** Offline, cross-platform, standard 9×9 Sudoku  
**Planning principle:** Deliver a playable and testable application incrementally; do not over-modularize.

---

## 1. Project Structure

Use the following as a starting point, not as a requirement to create every file immediately. Add files when an implementation needs them. Keep classes together when splitting them would add indirection without improving clarity.

```text
sudoku/
├── CMakeLists.txt
├── CMakePresets.json                 # Add when platform presets are useful
├── README.md
├── SPECS.md
├── AGENTS.md
├── PLAN.md
│
├── assets/
│   └── icons/
│
├── src/
│   ├── app/
│   │   ├── SudokuApp.cpp
│   │   ├── MainFrame.h
│   │   └── MainFrame.cpp
│   ├── sudoku/
│   │   ├── SudokuBoard.h
│   │   ├── SudokuSolver.h
│   │   ├── SudokuSolver.cpp
│   │   ├── PuzzleGenerator.h
│   │   ├── PuzzleGenerator.cpp
│   │   ├── DifficultyEvaluator.h
│   │   └── DifficultyEvaluator.cpp
│   ├── game/
│   │   ├── GameState.h
│   │   ├── GameController.h
│   │   └── GameController.cpp
│   ├── ui/
│   │   ├── GamePanel.h
│   │   ├── GamePanel.cpp
│   │   ├── SudokuBoardPanel.h
│   │   ├── SudokuBoardPanel.cpp
│   │   ├── GameDialogs.h
│   │   ├── GameDialogs.cpp
│   │   └── Theme.h
│   └── data/
│       ├── SaveManager.h
│       ├── SaveManager.cpp
│       ├── SettingsManager.h
│       ├── SettingsManager.cpp
│       ├── StatisticsManager.h       # Pure calculator over completed-game records
│       └── StatisticsManager.cpp
│
├── tests/
│   ├── CMakeLists.txt
│   ├── test_board.cpp
│   ├── test_solver.cpp
│   ├── test_generator.cpp
│   ├── test_difficulty.cpp
│   ├── game_fixture.h                # shared by the test_game_*.cpp files
│   ├── test_game_lifecycle.cpp
│   ├── test_game_editing.cpp
│   ├── test_game_rules.cpp
│   ├── test_game_hints.cpp
│   ├── test_game_input.cpp
│   └── test_persistence.cpp
│
└── resources/                         # Only if platform resource files are needed
```

CMake targets: one static library `sudoku_core` (engine, game controller, persistence; no wxWidgets headers; links nlohmann/json) is linked by both the `sudoku` app executable and the Catch2 test executable. wxWidgets code lives only in the app target.

A smaller initial tree is expected. For example, settings and statistics persistence may begin in one `DataStore` implementation if that is simpler. Avoid creating one class or directory per trivial responsibility.

## 2. Architecture Boundaries

Keep four logical areas:

1. **Application/UI:** wxApp, wxFrame, panels, dialogs, controls, painting, and input events.
2. **Game state/controller:** active session, player actions, timer state, mistakes, hints, and undo/redo.
3. **Sudoku engine:** board constraints, candidate calculation, solver, generator, and difficulty evaluation. No wxWidgets dependencies.
4. **Persistence:** versioned JSON serialization, settings, current game, completed records, and statistics.

The UI observes and displays game state. It must not independently implement Sudoku rules. The controller coordinates the engine and persistence without becoming a generic application framework.

## 3. Development Phases

Each phase has a concrete deliverable and acceptance criteria. A phase is complete only after the application builds and the relevant tests pass.

### Phase 1 — Repository and Build Foundation

**Objectives**

- Create the CMake project and set C++20.
- Discover and link wxWidgets 3.4.x (`core` and `base` components as required).
- Add Catch2 and nlohmann/json via `FetchContent`, pinned to the current stable tags verified at this phase and recorded in the README.
- Create the `sudoku_core` static library target and link it from the app and tests.
- Target the Homebrew wxWidgets 3.4.0 installation on macOS.
- Configure compiler warnings.
- Create `wxApp` application entry point and a basic `wxFrame`.
- Add a minimal test executable and register it with CTest.
- Add initial README build instructions.

**Deliverable**

A small application that configures, builds, launches, and runs its smoke test.

**Acceptance criteria**

- CMake configuration succeeds with a documented wxWidgets installation.
- Debug and Release builds work.
- The main window opens and closes cleanly.
- CTest discovers and runs the test executable.
- No gameplay implementation is mixed into the initial window scaffold.

### Phase 2 — Sudoku Board Model and Validation

**Objectives**

- Define the 81-cell board representation.
- Define clear row, column, box, and cell-index helpers.
- Implement duplicate/conflict checks.
- Implement candidate calculation.
- Implement completed-board validation.
- Add test fixtures for valid, invalid, partial, and completed boards.

**Deliverable**

A GUI-independent Sudoku model with comprehensive validation tests.

**Acceptance criteria**

- Row, column, and box checks cover boundaries and all 81 cells.
- Candidate calculation excludes values in the cell's row, column, and box.
- Invalid values and malformed inputs are handled safely.
- The engine target does not include or link wxWidgets.

### Phase 3 — Solver and Solution Counting

**Objectives**

- Implement a backtracking solver.
- Use MRV to select the next empty cell.
- Add solution counting with a caller-provided limit.
- Stop uniqueness checks as soon as a second solution is found.
- Ensure solver calls do not corrupt their input puzzle.

**Deliverable**

A tested solver capable of solving puzzles and determining whether they have zero, one, or multiple solutions.

**Acceptance criteria**

- Known puzzles solve to valid solutions.
- Unsolvable puzzles are detected.
- Multiple-solution puzzles are detected.
- A uniqueness check does not enumerate beyond its requested limit.
- Tests include already-completed and invalid boards.

### Phase 4 — Puzzle Generation and Difficulty Evaluation

**Objectives**

- Generate complete valid grids using randomized backtracking.
- Diversify grids using valid digit/row/column/band/stack permutations.
- Remove clues while checking uniqueness.
- Implement a logical technique evaluator.
- Define and calibrate five difficulty bands. Start with the SPECS §6 techniques; add XY-Wing, Swordfish, or similar only if Expert/Master cannot otherwise be generated.
- Add generation limits and cancellation.
- Include a small set of verified fallback puzzles if generation cannot satisfy a requested level within its budget.

**Deliverable**

A generator that returns a puzzle, its verified solution, and a difficulty result.

**Acceptance criteria**

- Every returned puzzle has exactly one solution.
- Returned solutions pass full board validation.
- Difficulty evaluation is deterministic for the same puzzle and evaluator version.
- A fixed random seed makes failures reproducible.
- Generation has bounded work and can be cancelled.
- Tests cover all supported difficulty levels, or document any level still under calibration.

### Phase 5 — Game State and Controller

**Objectives**

- Define active game state and status transitions.
- Implement start, restart, pause, resume, and abandon operations.
- Implement value entry, erase, and notes operations.
- Protect original clues from edits.
- Implement mistakes and hint counters.
- Implement undo/redo for values and notes.
- Implement elapsed-time accounting using a monotonic clock.
- Implement completion and the mistake-limit failed state (including Retry).

**Deliverable**

A GUI-independent game controller that can play a puzzle through tests.

**Acceptance criteria**

- Controller actions enforce game rules and clue immutability.
- Undo/redo restores values and notes without rewinding timer, mistakes, or hints.
- Pause/resume elapsed time is correct.
- Incorrect values and rule conflicts are distinguishable.
- Completion requires a fully correct, valid board.

### Phase 6 — Main Window and Playable UI

**Objectives**

- Build the main `wxFrame` and game layout using wxSizer.
- Implement one custom-drawn `SudokuBoardPanel`.
- Draw the grid, clues, entries, and pencil marks.
- Support mouse selection and keyboard navigation.
- Implement number-pad controls and keyboard digit entry.
- Display selection, peer, matching-number, conflict, and incorrect-entry states.
- Add timer, counters, notes, erase, undo, redo, and pause controls. Hint and Settings controls and menu items are added in Phase 7 and the Statistics control in Phase 8, when their features work.
- Add the header difficulty dropdown and New Game button; auto-start a new game at launch when there is no saved game.
- Add the pause overlay (board hidden, input disabled).
- Add the menu bar (Game, Edit, Help, plus the macOS app menu) with native accelerators.
- Default window 960×640, minimum 420×640, reflow below roughly 700 DIP (remembering size and position arrives with persistence in Phase 8).
- Handle new-game requests and window close while generation is running (cancel, join, stale-result discard).
- Handle resizing and high-DPI scaling.
- Add working completion (New Game / Review Board) and failed-game (Retry / New Game) dialogs, including the read-only Review Board state. The completion dialog shows difficulty, time, mistakes and hints; the personal-best line is added in Phase 8, once completed-game records exist.

**Deliverable**

A complete playable game using generated or bundled puzzles.

**Acceptance criteria**

- A player can start and complete a puzzle using mouse and keyboard, and sees the completion dialog.
- Reaching the mistake limit shows the failed-game dialog, and Retry and New Game work.
- The board remains square and legible while resizing.
- The board is implemented as one custom panel, not 81 child controls.
- Rendering occurs in the paint event with buffered drawing.
- UI code does not duplicate engine validation or solver logic.

### Phase 7 — Hints and Assistance

**Objectives**

- Reuse the logical evaluator to produce structured next-step hints.
- Add deterministic human-readable hint explanations.
- Add reveal-value hints.
- Add the Hint and Reveal controls and the Edit-menu Hint item; Apply writes values or note eliminations.
- Add the Settings dialog with its header button and menu item (the app-menu Settings item on macOS), exposing the settings that exist by this phase (default difficulty, conflict highlighting, incorrect-entry checking, mistake limit, timer visibility, confirm before abandoning or restarting). Theme selection is added in Phase 9 with the palettes.
- Add automatic candidate calculation.
- Add peer-note cleanup.
- Add configurable conflict and incorrect-entry checking.
- Add configurable mistake limit and retry state.

**Deliverable**

A complete, configurable assistance system.

**Acceptance criteria**

- Logical hints correspond to a verified deduction.
- Reveal hints use the stored verified solution.
- Hint usage is counted and is not refunded by undo.
- Mistake counting follows one documented rule and is covered by tests.
- Settings correctly enable and disable each assistance behavior, and the Settings dialog changes them in the running game.

### Phase 8 — Persistence and Statistics

**Objectives**

- Define versioned JSON schemas.
- Implement active-game save and restore.
- Implement settings persistence.
- Record completed, failed, and abandoned games in `completed-games.json` (no separate statistics file).
- Derive statistics from those records: best and average times by difficulty.
- Track games started/completed/abandoned, mistakes, hints, total play time, and streaks.
- Implement safe writes and corrupt-file recovery.
- Save after each value, note or undo/redo change, on pause, on shutdown, and every 30 s while running for elapsed-time recovery.
- Persist window size and position in settings; restore a saved game in the paused state.
- Add the Statistics dialog (per-difficulty table, totals, confirmed Reset statistics), its header button and Game-menu item, and the personal-best line in the completion dialog.

**Deliverable**

Reliable local persistence and statistics.

**Acceptance criteria**

- A game survives normal application restart.
- Time spent while the application is closed is not added to the game.
- Malformed or unsupported data does not crash the app.
- Failed saves do not destroy the previous valid save.
- Statistics survive application restart and are consistent with records.

### Phase 9 — Visual Polish, Themes, and Accessibility

**Objectives**

- Implement centralized light and dark palettes.
- Refine typography, spacing, board grid, selection, and conflict indicators.
- Add the Theme (System / Light / Dark) option to the Settings dialog, and polish the Settings, completion, failed-game and statistics dialogs. New games start from the header dropdown and button; pause is the board overlay.
- Ensure controls reflow at smaller window sizes.
- Add accessible labels, tooltips, and visible focus states.
- Add restrained transitions only where they do not obstruct play.

**Deliverable**

A cohesive, polished desktop application.

**Acceptance criteria**

- Themes are usable and consistent for application-owned UI.
- Native control appearance differences are documented where relevant.
- The board and controls do not clip at supported window sizes.
- Keyboard-only gameplay is possible.
- No sound in the initial release; animation is absent or restrained.

### Phase 10 — Integration, Packaging, and Release Readiness

**Objectives**

- Run the full test suite.
- Test long generation runs and cancellation.
- Test save recovery and application shutdown.
- Review resource and worker-thread lifetimes.
- Produce Debug and Release builds.
- Prepare platform-specific packaging instructions and packages.
- Complete README documentation.

**Deliverable**

A tested release candidate with reproducible build instructions.

**Acceptance criteria**

- All automated tests pass.
- No known critical solver, data-loss, or gameplay defects remain.
- Worker threads cannot post into destroyed UI objects.
- Release builds launch on each platform claimed as supported (initially macOS only; Windows and Linux are documented as untested).
- Packaging includes required resources and runtime dependencies.

## 4. Cross-Phase Engineering Rules

- Keep the Sudoku engine independent of wxWidgets.
- Keep the board as one custom-drawn panel.
- Prefer direct method calls and a small number of clear classes.
- Do not add frameworks or abstractions merely to anticipate future requirements.
- Use seeded randomness in generator tests.
- Keep generated puzzles and their solutions together as a verified result.
- Do not block the UI thread with generation or expensive difficulty analysis.
- Add each button and menu item in the phase where its feature works; do not ship visible inert controls.
- Do not access wxWindow objects from worker threads.
- Add tests with the feature, not at the end of the project.
- Update README and this plan when actual commands, dependencies, or phase status change.

## 5. Suggested Development Sequence

The sequence above is intentional. The engine and game-state model should be correct before extensive UI polish. A basic playable UI can be delivered before the final themes and dialogs. Persistence should be added after the game-state schema has stabilized, while leaving room for explicit JSON schema versioning.

Do not start the next phase merely because files have been created. Start it when the previous phase's acceptance criteria are met.

## 6. Progress Tracking

Update this section as implementation proceeds.

| Phase | Status | Notes |
|---|---|---|
| 1. Build foundation | Done (macOS) | Debug and Release build warning-free; 3 smoke tests pass via CTest. App launches and quits cleanly. Pins: nlohmann/json v3.12.0, Catch2 v3.16.1. |
| 2. Board model and validation | Done (macOS) | `Board` model, index/peer helpers, candidates, conflict detection and `isSolved` in `sudoku_core`. 12 board tests (15 total) pass in Debug and Release with no warnings; the test binary has no wxWidgets symbols. |
| 3. Solver and solution counting | Done (macOS) | MRV backtracking `solve`, `countSolutions(limit)` and `solveUnique` in `sudoku_core`; input never modified. 9 solver tests (24 total) pass in Debug and Release with no warnings. |
| 4. Generator and difficulty | Done (macOS) | Logical evaluator (8 techniques, structured `Deduction`s reusable for hints), generator with diagonal-box/permutation grids and constrained clue removal, seeded RNG, attempt/time limits, cancellation, 15 bundled fallback puzzles. 20 new tests (44 total) pass in Debug and Release with no warnings, including a soundness test that checks every deduction against the unique solution. Calibration numbers are in the README. Master takes ~230 attempts (~0.7 s) on average. |
| 5. Game state and controller | Done (macOS) | `GameState` and `GameController` in `sudoku_core` (no wx): start/restart/pause/resume/abandon, value/notes/erase with clue immutability, once-per-(cell,value) mistake rule with limit and Failed state, hint counter, bounded snapshot undo/redo (256), injectable monotonic clock, completion, selection, peer-note cleanup rule. 18 new tests (62 total) pass in Debug and Release with no warnings. Hint actions, auto-candidates, persistence and the abandoned/failed records are later phases. |
| 6. Playable UI | Done (macOS) | Verified by driving the running app: board drawing, selection, conflict highlight, notes, mistake count, pause overlay. Completion/failed dialogs and resize reflow built but not exercised by hand. |
| 7. Hints and assistance | Done (macOS) | Two-step logical hints, reveal, fill notes, Settings dialog (in memory until Phase 8). Verified in the running app: hint show/apply, Settings dialog, live mistake limit and incorrect-entry marks, failed dialog and Retry. Elimination-hint highlighting not eyeballed (covered by controller tests). |
| 8. Persistence and statistics | Done (macOS) | Versioned JSON for settings, current game and game log; atomic writes; corrupt files quarantined; statistics derived from the log. Verified in the running app: restore after quit (paused, closed time not counted), abandoned record, Statistics dialog, window geometry saved. Reset confirmation, periodic 30 s save, window restore on a moved/disconnected display and the personal-best line were not exercised by hand. |
| 9. UI polish and accessibility | Done (macOS) | Light/dark palettes, Theme setting (System follows the OS live), compact narrow layout, keyboard navigation. Verified in the running app: System dark, forced Light and Dark switching live, narrow window (no clipping at ~467 px wide), arrow keys + Tab with visible focus. Not verified: System theme following a live OS change, VoiceOver, Windows/Linux. No animations were added. |
| 10. Integration and release | Done (macOS) | `scripts/package-macos.sh` builds wxWidgets 3.4.0 statically and produces a self-contained disk image (macOS 12+, arm64; system libraries only, ad-hoc signed, not notarized). 92 tests pass in Debug, Release and ASan/UBSan. 200 generations per level: no failures or fallbacks, worst 3.0 s (Master); a running generation cancels within 1 ms; quitting mid-generation exits cleanly. Not verified: the package has only been launched on macOS 27, not on 12; CI has never run (no remote). |

After Phase 10: digit highlighting (matching notes, shaded units), digit lock and dimmed or ticked number-pad keys were added from research into other Sudoku games. Checked on screen in dark and light themes, wide and narrow. Not checked: Enter placing a locked digit (Space, which shares its code, was). A follow-up added right-click notes, moving the lock on from a finished digit, lock-aware number-pad tooltips and peer-note removal on by default; the tooltips were not seen on screen. A later change made peer-note removal always on (the setting was dropped, and an old `removePeerNotes` key in a settings file is ignored) and made erasing or replacing a digit restore the notes it removed.
