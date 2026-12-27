# Sudoku Desktop Game — Product and Technical Specification

**Document status:** Baseline specification  
**Project type:** Cross-platform desktop application  
**Target release:** Initial offline release  
**Technology baseline:** C++20, wxWidgets 3.4.x, CMake

---

## 1. Product Overview

Build a polished, modern desktop Sudoku game for macOS, Windows, and Linux. The application provides traditional 9×9 Sudoku gameplay, five difficulty levels, configurable assistance, local game persistence, and player statistics.

The product should feel like a finished desktop application rather than a Sudoku solver demo. The playing experience is the primary concern: the board must be clear, responsive, keyboard-friendly, and visually calm.

The application is offline-first. Gameplay, puzzle generation, hints, settings, and statistics must work without an account, network connection, or remote service.

### Product principles

- Keep the game focused on standard Sudoku.
- Make the board the visual center of the application.
- Prefer clear feedback over distracting effects.
- Support both mouse and keyboard interaction.
- Keep game rules and algorithms independent of the GUI framework.
- Keep the implementation small and understandable; do not over-modularize.
- Persist active games so users can close and resume the application.

## 2. Goals and Non-Goals

### 2.1 Initial-release goals

1. Provide a complete, reliable 9×9 Sudoku game.
2. Generate valid puzzles with exactly one solution.
3. Offer Easy, Medium, Hard, Expert, and Master difficulty levels.
4. Provide pencil marks, conflict feedback, hints, undo/redo, pause, and resume.
5. Save an active game and restore it after an application restart.
6. Track basic game statistics and completion times.
7. Provide light and dark application themes.
8. Build and run on macOS, Windows, and Linux.

### 2.2 Out of scope for the initial release

- Online multiplayer or competitive play.
- User accounts, cloud saves, or synchronization.
- Online leaderboards.
- Advertisements or in-app purchases.
- Downloading puzzles from an online service.
- Killer Sudoku, Samurai Sudoku, or other Sudoku variants.
- A scripting system, plugin architecture, or mod support.
- A mobile or browser version.
- Daily challenges and achievements. These may be considered after the initial release.

## 3. Technology and Dependencies

| Area | Choice |
|---|---|
| Language | C++20 |
| GUI | wxWidgets 3.4.x stable series |
| Main window and controls | wxWidgets |
| Custom board drawing | wxGraphicsContext |
| Buffered painting | wxAutoBufferedPaintDC |
| Layout | wxSizer classes |
| Event handling | wxWidgets `Bind()` API |
| Timer | wxTimer, with elapsed-time accounting based on `std::chrono::steady_clock` |
| Build | CMake |
| JSON | nlohmann/json |
| Tests | Catch2 3.x |
| Version control | Git |

Use the stable wxWidgets 3.4 series. The current baseline is 3.4.0; prefer compatible 3.4.x patch releases when available. Do not use the 3.9.x development branch for this project.

The official wxWidgets download and release information is available at:

- https://wxwidgets.org/downloads/
- https://wxwidgets.org/develop/roadmap/

Treat wxWidgets as an installed or separately built system dependency. Do not blindly fetch and build the entire wxWidgets source tree as part of the application's normal CMake configuration. Use CMake's wxWidgets discovery facilities and document any platform-specific setup.

Use CMake `FetchContent` or installed CMake packages for Catch2 and nlohmann/json, with explicit stable versions pinned in the build configuration. Verify the current stable tags when they are first pinned (Phase 1) and record the pinned versions in the README. Do not add a package manager unless there is a concrete need.

## 4. Target Platforms and Runtime

### 4.1 Supported platforms

- macOS
- Windows
- Linux

The macOS release package targets macOS 12 or newer on Apple silicon.

For the initial release, only macOS is built and smoke-tested. Windows and Linux are design targets: the code and CMake setup stay portable, but they are documented as untested until built and verified there (see §18).

Use portable wxWidgets and C++ APIs by default. Any platform-specific code must be isolated and documented.

### 4.2 Offline operation

The released application must not require network access. It must not collect telemetry or contact a remote service.

### 4.3 Application data location

Use `wxStandardPaths` to locate the platform-appropriate per-user application data directory. Do not write saves, settings, or statistics beside the executable or into the installation directory.

## 5. Sudoku Rules and Puzzle Model

The initial release supports standard 9×9 Sudoku only.

- The board contains 81 cells arranged in nine rows and nine columns.
- The board contains nine 3×3 boxes.
- Each row, column, and box must contain the digits 1 through 9 exactly once in a completed solution.
- Zero represents an empty cell in the engine's numeric representation.
- Original puzzle clues are immutable during normal gameplay.
- Player-entered values and pencil marks are separate from original clues.

A puzzle accepted for play must be valid and have exactly one solution.

## 6. Difficulty Levels

Provide five levels:

1. Easy
2. Medium
3. Hard
4. Expert
5. Master

Difficulty must be evaluated primarily by the logical techniques required to solve the puzzle, not by clue count alone.

The difficulty evaluator should record the techniques used and produce a deterministic score/profile for a given puzzle. Initial technique coverage should include:

- Naked singles
- Hidden singles
- Naked pairs
- Hidden pairs
- Pointing pairs and triples
- Box-line reduction
- Naked triples
- At least one advanced technique suitable for the highest level, such as X-Wing

Additional techniques may be added when testing shows they are needed to create meaningful higher difficulty levels. Difficulty score bands must be calibrated using a representative puzzle sample; they should not be presented as universal Sudoku standards.

If the generator cannot produce the requested level within its configured attempt/time budget, it must fail gracefully or use a bundled, verified fallback puzzle for that level. It must never return a puzzle with unknown uniqueness or an incorrect solution.

## 7. Gameplay Requirements

### 7.1 Starting and managing games

The player must be able to:

- Start a new game at a selected difficulty.
- Restart the current puzzle from its original state.
- Pause and resume an active game.
- Abandon the current game and start another, with confirmation when appropriate.
- Resume the saved active game after restarting the application. A saved game is restored in the paused state (board hidden behind the pause overlay); no time is counted until the player resumes.

When the application launches with no saved game, it starts a new game at the default difficulty automatically (showing a brief "Generating…" state while the puzzle is produced).

Restarting the current puzzle does not record an abandoned game. Starting a new game over an unfinished one records the unfinished game as abandoned.

The default new-game difficulty should be Easy unless changed in settings.

### 7.2 Cell selection and navigation

- Click a cell to select it.
- Use the arrow keys to move the selection.
- Selection must remain within the 9×9 board.
- The highlighted digit is the locked digit (§7.3) if one is picked, else the value of the selected cell.
- With a highlighted digit: highlight every occurrence of it and every matching pencil mark, and shade the rows, columns and 3×3 boxes that already contain it, so the unshaded empty cells are where it can still go.
- With no highlighted digit: selecting a cell highlights its row, column, and 3×3 box.
- Original clues must be visibly distinguishable from player-entered values.
- The selected cell must remain visually clear when related-cell and matching-number highlighting are active.

### 7.3 Number entry

- Keys `1` through `9` enter the corresponding digit in the selected editable cell.
- The on-screen number pad provides the same action.
- **Digit lock** (optional, off at launch) reverses the order: a digit key or pad press picks a digit (the same one again drops it), and clicking a cell, or pressing Space or Enter on the board, then enters it there, with the same rules as typing it (notes mode, replacing, erasing, mistakes). A clue is only selected. Right-clicking a cell instead toggles the picked digit as a note there. Entering the last of the picked digit moves the lock to the next digit with places left. Arrow keys move without entering. The lock is not saved, and the picked digit is forgotten when the game is replaced.
- The number pad dims a digit with no places left and shows a tick. With the lock off and an empty cell selected, it also dims the digits already in that cell's row, column or box. Dimmed keys stay usable.
- Backspace and Delete clear the selected editable cell: a player value is erased; if the cell is empty, its notes are cleared.
- Original clues cannot be overwritten or erased.
- Entering a final value clears pencil marks from that cell.
- Entering a value in notes mode adds/removes a candidate instead of replacing the cell value.
- Typing a digit in normal mode on a cell that already holds a player value replaces it with the new digit. Typing the same digit again clears the cell.

### 7.4 Pencil marks

- An empty cell may contain any subset of candidates 1 through 9. Notes exist only in empty cells: notes-mode input on a cell holding a player value or a clue is ignored; the player erases the value first.
- Display candidates in a 3×3 arrangement inside the cell.
- Support manual candidate entry and removal.
- Provide a notes-mode toggle.
- Provide an optional automatic candidate calculation action.
- Entering a digit removes it from the notes of the cell's peers (its row, column and box). Erasing the digit, typing it again, or replacing it with another digit puts it back into exactly the notes it was removed from, unless it is no longer a possible candidate there (another cell in that unit now holds it, or an applied hint ruled it out). The memory of what was removed is not saved, so after a game is restored, erasing a digit restores nothing. Undo and redo move values and notes together as before.
- Automatic candidate calculation must not silently overwrite manually entered final values.

Represent the candidate set with a 9-bit mask or another compact, well-defined value type.

### 7.5 Conflict and mistake feedback

The application must distinguish two concepts:

**Rule conflict:** A duplicate value exists in a row, column, or 3×3 box.  
**Incorrect entry:** A player-entered value differs from the stored solution.

Provide independent settings for conflict highlighting and automatic incorrect-entry checking. The visual treatment must distinguish conflicts from incorrect entries when both are enabled.

Mistake counting should count incorrect player entry actions, not every redraw or repeated validation pass. Re-entering or editing a cell must not accidentally count the same unchanged value multiple times. The exact counting rule must be documented in the implementation and tested.

**Counting rule:** The controller compares every player value entry with the stored solution and increments the mistake count when an entry action places a value that differs from the solution. Mistakes are counted regardless of the automatic incorrect-entry checking setting; that setting controls only whether incorrect entries are displayed. An entry is counted once per (cell, value) pair within a game: clearing a cell and re-entering the same wrong value, or undo/redo of it, does not count again. Replacing a wrong value with a different wrong value counts as a new mistake. Repaints and validation passes never count. The counted set is cleared on restart and Retry. The UI should make clear that mistakes are tracked even when checking is off.

Provide a configurable mistake limit. A value of zero means unlimited mistakes. When a non-zero limit is reached, transition to a failed state: the board becomes read-only, keeps its final contents, and a dialog offers **Retry** (restart the same puzzle from its original state with a reset timer and counters) or **New Game**. Nothing is deleted without that explicit player action. A failed game is recorded with outcome "failed" and resets the winning streak.

### 7.6 Hints

Provide two hint actions:

1. **Logical hint:** Identify a useful next deduction, the technique involved, and the relevant cell or candidates. Use deterministic, locally generated explanations; no LLM or online service is needed. The hint is two-step: the first request highlights the relevant cells and shows the technique and explanation without changing the board; a second request (or an Apply button) applies the deduction. The hint is counted once per deduction, when it is first shown. Applying a single-value deduction enters the value. Applying a candidate-elimination deduction writes the eliminations into the notes of the affected cells; if such a cell's notes are empty, they are first filled with its computed candidates. Applying is undoable like any other edit.
2. **Reveal value:** Enter the correct solution value into the selected editable cell.

A hint must not modify original clues. If no logical hint is available, explain that clearly and offer the reveal action separately.

Track the number of hints used. Undo must not refund a hint.

### 7.7 Undo and redo

- Support undo and redo for player changes to cell values and pencil marks.
- Undo/redo must restore the relevant board-edit state accurately.
- Selection, timer, mistake count, and hint count are not ordinary board-edit history and must not be rolled back by undo.
- Starting, restarting, or loading a different game clears the previous game's undo/redo history.
- Define a reasonable history memory bound; a small snapshot-based history is acceptable for an 81-cell board.

### 7.8 Timer and pause

- Show elapsed game time in hours/minutes/seconds as appropriate.
- Pausing stops elapsed-time accumulation.
- While paused, the board is covered by a "Paused — Resume" overlay and board input is disabled, so the puzzle cannot be studied with the clock stopped.
- Resuming continues from the saved elapsed time.
- Time spent while the application is closed does not count toward the game.
- Use a monotonic clock for active elapsed-time measurement; do not calculate live elapsed time from wall-clock changes.
- The UI timer tick is for display refresh, not the source of elapsed-time truth.

### 7.9 Completion

A game is complete only when all 81 cells contain the correct values and the board passes full Sudoku validation.

Show a completion view/dialog with:

- Difficulty
- Completion time
- Mistakes
- Hints used
- Whether the player achieved a personal best for that difficulty

Prevent further board edits after completion unless the player explicitly starts a new game or reviews the completed board.

The completion dialog offers **New Game** and **Review Board**. Review Board closes the dialog and leaves the finished board read-only. The completed game is already recorded, so starting a new game afterward does not write an abandoned record.

## 8. User Interface and UX

### 8.1 Visual direction

Use a modern, minimalist desktop-game aesthetic. The board is the primary visual element. Avoid a retro/arcade treatment, heavy gradients, decorative clutter, or excessive animation.

Suggested visual language:

- Light theme: cool off-white application background, white board with rounded corners, dark text, subtle gray grid.
- Dark theme: charcoal application background, dark slate board, light text, subtle gray grid.
- Use one restrained accent color for selection and primary actions.
- Use a distinct, accessible warning color for conflicts and incorrect entries.
- Use stronger lines for 3×3 boundaries than for individual cell boundaries.
- Use consistent spacing, typography, and control sizing.
- Use a system sans-serif font by default. Do not bundle a font without checking its license and packaging requirements.

Centralize colors, spacing, font sizes, and board metrics. Avoid scattering literal color values throughout paint code.

### 8.2 Main window layout

Use a `wxFrame` as the application window and wxSizer-based layout management.

The main game screen contains two logical areas; the window title carries the application's identity.

1. **Board area:** The 9×9 Sudoku board, given the greatest visual priority.
2. **Control column:** From the top: difficulty, statistics and settings; timer, mistake/hint counters and pause; the number pad, each digit showing how many places are left (counted from everything on the board, so it never reveals which entries are correct); undo, erase, notes and hint; redo, fill notes, reveal and digit lock; new game; and the shown hint.

When the controls move below the board, new game joins the difficulty row, the number pad becomes one row, and each digit shows the count alone.

Prefer a side-by-side board/control layout when there is sufficient horizontal space. At narrower window sizes, allow the controls to move below the board or otherwise reflow without clipping. Keep the board square.

Use layouts and minimum-size constraints rather than fixed absolute coordinates.

Default window size is 960×640 DIP and minimum size is 420×640 DIP. The layout switches from side-by-side to controls-below-board at roughly 700 DIP width; the exact breakpoint is confirmed by resizing the real window. The window size and position are remembered between runs.

### 8.3 Sudoku board rendering

Implement the board as one custom `wxPanel`; do not create 81 separate child controls.

Use `wxAutoBufferedPaintDC` for buffered painting and `wxGraphicsContext` for vector drawing. Set the panel's background style appropriately for buffered painting. Handle DPI scaling using wxWidgets device-independent sizing APIs such as `FromDIP()`.

The renderer must support:

- Nine rows and nine columns.
- Thicker 3×3 box boundaries.
- Cell backgrounds and selection states.
- Original clues and player-entered values.
- Pencil marks.
- Selected row, column, and box.
- Matching-number highlighting.
- Conflict and incorrect-entry indicators.
- Resizing and high-DPI displays.

Keep drawing code separate from game rules. The board widget may translate pointer coordinates into a selected cell and emit/forward a gameplay action, but it must not implement Sudoku validation or solving algorithms.

### 8.4 Controls and screens

The main screen must expose:

- New Game
- Difficulty selection
- Timer
- Mistake count
- Hint count
- Number pad (1–9)
- Notes toggle
- Digit lock toggle
- Erase
- Undo
- Redo
- Hint
- Pause/resume
- Settings
- Statistics

Provide focused dialogs or panels for:

- Game completion
- Failed game (Retry / New Game)
- Settings
- Statistics
- Confirmation before abandoning or restarting a game

New games are started from the header: a difficulty dropdown (initially set from the default-difficulty setting) and a New Game button. There is no separate difficulty dialog. Pause is the in-board overlay described in §7.8, not a dialog.

The Statistics dialog is modal and shows a per-difficulty table (played, completed, best time, average time) and totals (mistakes, hints, play time, current and longest winning streak). A **Reset statistics** button, after confirmation, deletes the completed-games log; the confirmation must say that this removes the underlying game records.

Use native wxWidgets controls where practical. Custom-draw only the board and any small component that materially benefits from custom rendering.

### 8.5 Themes

Provide System, Light and Dark theme options (see §15); System follows the OS appearance.

The board and application-owned panels must use a centralized theme palette. Controls are wxWidgets' own, so they stay accessible; the palette colours what they draw (icons and digits), not their shape or fill. Use native controls where practical; native-control appearance may vary by operating system. Do not promise identical pixel-level theming of native dialogs across macOS, Windows, and Linux.

Switching themes must update the active window without restarting the application, unless a platform limitation makes that impractical; if so, document the limitation.

### 8.6 Accessibility and usability

- All gameplay actions must be available through the keyboard or a clearly accessible control.
- Show keyboard focus clearly. The board draws no ring of its own: its selected cell is the keyboard cursor.
- Use sufficient text and selection contrast.
- Do not rely on color alone to communicate conflicts or status.
- Give controls meaningful labels and tooltips where useful.
- Ensure board values remain readable at supported window sizes and display scales.
- Avoid flashing or persistent motion. The initial release has no sound.

## 9. Keyboard Shortcuts

| Input | Action |
|---|---|
| `1`–`9` | Enter digit or pencil mark, depending on notes mode |
| Arrow keys | Move selected cell |
| `Backspace` / `Delete` | Clear selected editable cell |
| `N` | Toggle notes mode |
| `L` | Toggle digit lock |
| `Space` / `Enter` | On the board: enter the locked digit, or resume a paused game |
| `Ctrl+Z` / `Cmd+Z` | Undo |
| `Ctrl+Y` / `Cmd+Shift+Z` | Redo, using platform-appropriate convention |
| `H` | Request hint |
| `Escape` | Close a modal dialog or return from a transient interaction |

The application has a menu bar. The Game menu holds New Game, Restart, Pause/Resume and Statistics; the Edit menu holds Undo, Redo, Hint, Notes and Digit Lock; the Help menu holds About. On macOS the application menu holds About, Settings and Quit. Menu commands use native Cmd/Ctrl accelerators. The header buttons remain for mouse users.

Shortcuts must not intercept normal text entry inside dialogs or settings controls. Use wxWidgets accelerators/menu commands where appropriate and handle board-specific keys only when gameplay has focus.

## 10. Application Architecture

Keep the architecture deliberately small. Use logical separation, not a framework of layers and interfaces.

### 10.1 Logical areas

**Application/UI**
- Owns wxApp, the main frame, game panel, board panel, controls, and dialogs.
- Translates UI events into controller actions.
- Renders the current state.

**Game state and controller**
- Owns the active puzzle, player entries, notes, timer state, selection, mistake/hint counts, status, and undo/redo history.
- Exposes straightforward operations such as `startGame`, `enterValue`, `toggleNote`, `undo`, `redo`, `pause`, `resume`, and `requestHint`.
- Does not depend on wxWidgets where practical.

**Sudoku engine**
- Owns board representation, validation, candidates, solving, solution counting, puzzle generation, and difficulty evaluation.
- Must not include wxWidgets headers.

**Persistence and statistics**
- Loads and saves versioned JSON data.
- Stores settings, the active game, and completed-game records; aggregate statistics are derived from those records.

### 10.2 Architecture constraints

Do not introduce:

- Plugin architecture
- Networking or backend services
- Database servers or an embedded database without a demonstrated need
- Dependency-injection frameworks
- Global event buses
- Unnecessary abstract base classes
- A separate library for every small class
- A large generic command framework for undo/redo

Prefer direct ownership and explicit dependencies. A small number of focused classes is sufficient.

## 11. Data Model

The exact class layout may evolve, but the model must preserve these concepts.

### 11.1 Board and cell data

- `Puzzle`: original 81-cell clue grid.
- `Solution`: completed 81-cell solution grid.
- `PlayerValues`: 81 editable cell values; original clues remain protected.
- `Notes`: 81 candidate masks, each representing digits 1–9.

A cell's candidate mask should use only the low nine bits. Document the bit-to-digit mapping.

### 11.2 Game state

The active game state includes:

- Puzzle and solution.
- Player values.
- Pencil-mark masks.
- Difficulty.
- Selected cell index, or no selection.
- Elapsed active time.
- Mistake count.
- The set of (cell, wrong value) pairs already counted as mistakes (see §7.5); persisted with the game so counting is identical after restore.
- Hint count.
- Status (active, paused, completed, or failed).
- Undo/redo history.

Do not persist transient rendering information such as pixel coordinates or calculated highlight rectangles.

## 12. Sudoku Engine Requirements

### 12.1 Validation and candidate calculation

Implement row, column, and box checks using clear, testable functions. Candidate calculation must account for values already present in the cell's row, column, and box. A candidate list is not proof that a puzzle has a unique solution.

### 12.2 Solver

Implement a backtracking solver with constraint checking and a minimum-remaining-values (MRV) cell-selection heuristic.

It must support:

- Solving a valid puzzle.
- Detecting an invalid or unsatisfiable puzzle.
- Counting solutions up to a caller-specified limit.
- Stopping uniqueness checks after the second solution.
- Avoiding mutation of the caller's puzzle input, unless the API explicitly documents output parameters.

### 12.3 Generator

Use a straightforward algorithm:

1. Generate a complete valid grid using randomized backtracking.
2. Apply validity-preserving digit, row, column, band, and stack permutations to diversify grids.
3. Remove clues in a randomized order.
4. Check that each accepted removal preserves a unique solution.
5. Evaluate the resulting puzzle's logical difficulty.
6. Accept the puzzle only when it meets the requested difficulty target.

Generation must be bounded by attempt/time limits and support cancellation. Use a seeded random engine so tests can reproduce failures. Do not use global `rand()`.

A generated puzzle must be accompanied by its verified solution and difficulty result. Do not accept a puzzle if uniqueness verification is inconclusive.

### 12.4 Difficulty evaluator and hints

The logical evaluator should expose the next applicable deduction as structured data: technique, target cell(s), relevant candidate(s), and a short explanation template. Reuse this capability for logical hints so the generator and hint system do not contain separate, inconsistent rule implementations.

A human-readable hint must be deterministic and must not claim a deduction that the evaluator has not verified.

## 13. Persistence and File Formats

Use JSON via nlohmann/json.

Suggested files under the `wxStandardPaths` application data directory:

```text
Sudoku/
├── settings.json
└── saves/
    ├── current-game.json
    └── completed-games.json
```

`completed-games.json` is the single source of truth for statistics (see §14). It holds one record per finished game with an outcome of `completed`, `failed`, or `abandoned`. There is no separate statistics file.

The implementation may adjust filenames or combine small files if the resulting format remains clear and maintainable.

Requirements:

- Include a schema/version field in persisted documents.
- Validate dimensions, value ranges, enum values, candidate masks, and puzzle/solution consistency when loading.
- Handle missing, corrupt, truncated, or unsupported-version files without crashing.
- Preserve the previous valid save if a new write fails.
- Use temporary-file plus replacement/rename logic where supported, handling platform differences safely.
- Save the active game after each value, note, or undo/redo change, on pause, before normal shutdown, and every 30 seconds while running for elapsed-time recovery.
- Do not write to disk on every display timer tick.

The timer must resume from the stored elapsed duration. Time while the application is closed is not counted.

## 14. Statistics

Track at least:

- Games started.
- Games completed.
- Games abandoned.
- Total completed play time.
- Best completion time per difficulty.
- Average completion time per difficulty.
- Total mistakes.
- Total hints used.
- Current winning streak.
- Longest winning streak.

Statistics are derived, not stored: aggregates are recomputed from the records in `completed-games.json` on load. Each record includes outcome (completed, failed, abandoned), difficulty, elapsed time, mistakes, and hints used. "Games started" is the number of records plus the active game, if any. Restarting a puzzle does not create a record. Failed and abandoned games both reset the current winning streak; only completed games extend it. Keep calculations deterministic and protect against corrupt or inconsistent records (skip or reject invalid records without crashing).

## 15. Settings

Provide these settings:

- Theme: System / Light / Dark. System follows the OS appearance, including live changes. An explicit Light or Dark choice applies to the whole application, native controls and dialogs included, where the toolkit supports switching appearance (macOS, GTK). Elsewhere it recolors application-owned surfaces (board, panels, overlay) and native controls follow the OS.
- Window size and position (stored in `settings.json`, not shown in the Settings dialog).
- Default difficulty.
- Conflict highlighting on/off.
- Automatic incorrect-entry checking on/off.
- Mistake limit; zero means unlimited.
- Timer visibility on/off.
- Confirm before abandoning or restarting a game.

Use sensible defaults: Easy difficulty, System theme, conflict highlighting enabled, automatic incorrect-entry checking disabled and unlimited mistakes. Users may change these defaults.

## 16. Performance and Concurrency

- Keep normal gameplay and board validation responsive.
- Run potentially expensive puzzle generation and difficulty evaluation away from the UI thread.
- Use one small, owned background-work mechanism; do not introduce a general-purpose job system.
- Never access wxWindow objects from a worker thread.
- Deliver results to the UI thread through a safe wxWidgets event/callback mechanism.
- Cancel or finish outstanding work and join workers before destroying their event targets.
- Ignore stale results if the user has started a different game or closed the relevant dialog.
- While a new puzzle is being generated, the current game stays playable and its timer keeps running until the new puzzle arrives. A new-game request cancels any older outstanding request. Closing the window cancels and joins the worker before the window is destroyed.
- If a result arrives while the failed-game dialog is open, hold it as the next game for "New Game"; discard it if the player retries or starts a different game.
- Redraw only what is needed where practical, but prefer correctness and simple paint code over premature optimization.

## 17. Testing and Quality

Use Catch2 for automated tests.

### 17.1 Sudoku engine tests

- Row, column, and box validation.
- Duplicate detection.
- Candidate calculation.
- Solving known puzzles.
- Invalid and unsatisfiable puzzles.
- Solution counting (zero, one, and multiple solutions).
- Generator validity and uniqueness.
- Seeded reproducibility.
- Difficulty evaluator behavior.
- Hint deduction correctness.

### 17.2 Game-state tests

- Clue immutability.
- Value entry and erase.
- Notes entry and removal.
- Automatic note cleanup.
- Undo/redo of values and notes.
- Mistake and hint counting.
- Pause/resume timer accounting.
- Completion and failure transitions.

### 17.3 Persistence tests

- Settings round trip.
- Active-game round trip.
- Completed-game/statistics round trip.
- Missing files.
- Corrupt and truncated JSON.
- Unsupported schema version.
- Invalid values and inconsistent puzzle/solution data.

Keep engine and model tests independent of wxWidgets. Add a small number of GUI-level smoke/manual tests for event routing, resizing, keyboard interaction, and rendering.

## 18. Build, Packaging, and Delivery

Use CMake with Debug and Release configurations. Require C++20 and enable useful compiler warnings. Provide clear setup instructions for wxWidgets on all supported platforms.

The repository must provide:

- Reproducible configure/build instructions.
- A test target integrated with CTest.
- Debug and Release build support.
- Resource packaging for icons. Sound effects are not part of the initial release.
- Platform-specific packaging instructions.
- A README describing features, controls, requirements, and build/run steps.

Do not claim a platform is supported until it has been built and smoke-tested on that platform.

## 19. Definition of Done

The initial release is complete when:

1. The application builds in Debug and Release on the declared target platforms.
2. A player can start, play, pause, save, close, and resume a game.
3. All five difficulty levels produce valid, uniquely solvable puzzles.
4. Number entry, notes, selection, highlighting, hints, undo/redo, and completion work correctly.
5. Settings and statistics persist locally.
6. Light and dark themes are usable.
7. Automated tests pass.
8. The UI remains responsive during puzzle generation.
9. No known critical data-loss, solver, or gameplay defects remain.
10. Build, run, control, and data-location instructions are documented.
