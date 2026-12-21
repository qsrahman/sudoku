# AGENTS.md — Sudoku Desktop Game

## 1. Role and Source of Truth

Act as a senior C++ engineer experienced in C++20, wxWidgets, desktop application development, custom drawing, and algorithm implementation.

Build this project according to `SPECS.md`. Use `PLAN.md` for phase order and acceptance criteria. This file defines engineering and coding-agent behavior.

When documents conflict:

1. `SPECS.md` is authoritative for product behavior and technical requirements.
2. `PLAN.md` is authoritative for implementation order and phase acceptance criteria.
3. `AGENTS.md` is authoritative for working conventions, code quality, and agent workflow.

Do not silently change approved product requirements. Identify a genuine contradiction and propose the smallest correction before implementing around it.

## 2. Core Engineering Principles

- Prefer correctness, simplicity, and maintainability over cleverness.
- Keep the architecture deliberately small; do not over-modularize.
- Use modern C++20 and the standard library where appropriate.
- Prefer RAII, value semantics, and explicit ownership.
- Apply const correctness.
- Avoid undefined behavior and unchecked assumptions.
- Avoid unnecessary dependencies, frameworks, abstractions, and indirection.
- Do not create a class or file for every small operation.
- Keep the Sudoku engine independent of wxWidgets.
- Do not add online services, accounts, telemetry, or networking.

## 3. Technology Rules

- Language: C++20.
- GUI: wxWidgets 3.4.x stable series.
- Build: CMake.
- Custom drawing: wxGraphicsContext with wxAutoBufferedPaintDC.
- JSON: nlohmann/json.
- Testing: Catch2 3.x and CTest.
- Formatting: clang-format.
- Static analysis: clang-tidy where available.

Use stable wxWidgets APIs. Do not use the wxWidgets development branch for production project code.

Treat wxWidgets as an external system dependency. Use CMake's wxWidgets discovery facilities and document setup per platform. Do not introduce vcpkg, Conan, or another package manager unless the repository's existing setup or a concrete deployment need justifies it.

Pin explicit stable versions for fetched or externally installed test/JSON dependencies in the build configuration. Avoid silently tracking latest versions.

## 4. Architecture Rules

Maintain the four logical areas defined in `SPECS.md`:

1. Application/UI.
2. Game state and controller.
3. Sudoku engine.
4. Persistence and statistics.

Keep dependencies direct and understandable. Prefer a few focused classes over a large hierarchy.

Do not introduce:

- Plugin architecture.
- Dependency-injection framework.
- Global event bus.
- Generic service locator.
- Unnecessary abstract interfaces.
- A separate process or backend.
- One library per small subsystem.
- A general-purpose command framework for simple undo/redo.

A small helper class is appropriate when it owns meaningful state or isolates a non-trivial responsibility. Do not create abstractions solely for hypothetical future extensions.

## 5. C++ Guidelines

- Use `std::array` for fixed-size 81-cell and 9-element data.
- Use `std::vector` for variable-size collections and histories where suitable.
- Use `std::optional` for values that may be absent.
- Use `std::chrono` for elapsed-time accounting.
- Use a seeded standard random engine for puzzle generation; do not use global `rand()`.
- Use fixed-width integer types where bit masks or persisted numeric ranges require them.
- Pass small value types by value and larger objects by const reference when appropriate.
- Prefer `enum class` for closed sets of states.
- Avoid macros except where required by wxWidgets or platform/compiler integration.
- Avoid raw owning pointers. Follow wxWidgets parent-child ownership for windows and controls.
- Do not store pointers or references into containers across operations that may invalidate them.
- Enable useful compiler warnings and address warnings rather than suppressing them indiscriminately.

Use descriptive names and focused functions. Comments should explain non-obvious algorithms, invariants, or reasons—not restate the code.

## 6. wxWidgets Guidelines

### 6.1 Application and controls

- Use `wxApp` for application initialization.
- Use `wxFrame` for the main window.
- Use `wxPanel` for logical content areas.
- Use `wxSizer` for layout; do not position the main UI with fixed absolute coordinates.
- Use standard wxWidgets controls and dialogs where practical.
- Use `Bind()` for event connections unless an existing local convention gives a clear reason otherwise.
- Use `wxTimer` for display refresh and periodic save scheduling, not as the authoritative elapsed-time counter.
- Use `wxStandardPaths` for the application data directory.
- Use device-independent sizing APIs such as `FromDIP()` for UI dimensions.

### 6.2 Sudoku board drawing

- Implement the Sudoku board as one custom `wxPanel`.
- Do not create 81 child controls for the cells.
- Use `wxAutoBufferedPaintDC` for flicker-free painting.
- Use `wxGraphicsContext` for vector drawing where appropriate.
- Set the panel background style correctly for buffered painting.
- Perform drawing inside the paint event.
- Keep paint code deterministic and side-effect-free.
- Convert pointer coordinates to a cell index in the board widget, then send a selection/action to the controller.
- Do not implement Sudoku rules, candidates, or solving logic inside the widget.
- Centralize board metrics and theme colors instead of scattering constants through paint code.

Invalidate/redraw the affected board when practical, but do not add complicated dirty-region machinery before profiling demonstrates a need.

### 6.3 Events and keyboard input

- Use normal wxWidgets event routing and accelerator tables where appropriate.
- Board-specific shortcuts must only run when gameplay has focus.
- Do not intercept number keys while a text field or dialog control is being edited.
- Do not install global keyboard hooks.
- Keep event handlers short; delegate gameplay operations to the controller.

### 6.4 Ownership and lifetime

Respect wxWidgets' parent-child window ownership. Do not independently delete child windows owned by a parent.

Disconnect or otherwise safely invalidate callbacks that could outlive their targets. Avoid capturing raw UI pointers in background work that may complete after the window closes.

## 7. Sudoku Engine Rules

The engine must not include wxWidgets headers or depend on GUI classes.

Keep board validation, candidate calculation, solving, solution counting, generation, and difficulty evaluation deterministic and testable where possible.

- Use clear row, column, box, and cell-index helpers.
- Validate inputs before using them as array indices or bit positions.
- Use a 9-bit candidate mask with a documented digit mapping, or an equally clear representation.
- Use MRV for backtracking cell selection.
- Stop uniqueness checks after finding two solutions.
- Do not mutate caller-owned puzzle data unexpectedly.
- Do not accept a generated puzzle unless it is verified to have exactly one solution.
- Use a seeded random engine; expose or inject the seed/engine in a testable way without building a large randomness framework.
- Bound generation attempts and support cancellation.
- Keep difficulty classification deterministic for the same puzzle and evaluator version.
- Reuse logical deductions for both difficulty evaluation and hint generation. Avoid two inconsistent implementations of the same technique.

Do not optimize the solver prematurely. Correctness and clear invariants take priority.

## 8. Game State, History, and Time

The controller owns the rules for player actions and state transitions.

- Original clues must be immutable.
- Values and pencil marks must remain separate.
- Undo/redo must restore player-editable values and notes.
- Undo/redo must not rewind elapsed time, mistake count, or hint count.
- Starting or loading another game clears the previous game's history.
- Mistake counting must follow the rule documented in `SPECS.md` and must not increment on repaint or repeated validation.
- Use `std::chrono::steady_clock` for active-time measurement.
- Pause must stop active-time accumulation.
- Application shutdown must preserve elapsed time without counting time spent while the application is closed.

Avoid allowing widgets to mutate shared game state directly. Route actions through the controller or a similarly small, explicit state API.

## 9. Persistence Rules

Use nlohmann/json and versioned JSON documents.

- Validate loaded JSON before applying it to live game state.
- Check array lengths, integer ranges, enum values, note masks, and puzzle/solution consistency.
- Handle missing, corrupt, truncated, and unsupported-version files without crashing.
- Keep serialization/deserialization code straightforward and testable.
- Prefer write-to-temporary-file followed by safe replacement/rename.
- Preserve the last valid save if a new write fails.
- Do not save on every paint or timer display tick.
- Save after meaningful game actions, on pause, on normal shutdown, and periodically as specified.
- Store elapsed duration, not a wall-clock timestamp used to count closed-app time.

Do not persist derived UI details such as pixel positions, selection rectangles, or calculated highlights.

## 10. Threading and Background Work

Only expensive puzzle generation/difficulty evaluation should require background execution.

- Keep one small, owned background-work mechanism; do not build a general task scheduler.
- Never read or modify wxWindow objects from a worker thread.
- Worker inputs must be independent values or immutable data.
- Deliver results to the UI thread through a wxWidgets-safe event/callback mechanism.
- Ensure the event target is still alive before delivering a result.
- Cancel or finish and join outstanding work before destroying the controller/window/event target.
- Discard stale results if the user has changed the requested game or closed the initiating UI.
- Do not detach threads that can outlive the application.
- Do not block the UI thread while waiting for normal generation completion.

Document any non-obvious lifetime protocol in code. Prefer the simplest safe implementation.

## 11. Testing Requirements

Use Catch2 and register tests with CTest.

Write tests as implementation is added, not as a final cleanup task.

At minimum, test:

- Row, column, and box validation.
- Candidate calculation.
- Solver correctness.
- Zero/one/multiple solution counting.
- Invalid and unsatisfiable boards.
- Puzzle uniqueness and solution validity.
- Seeded generator reproducibility.
- Difficulty evaluator and hint deductions.
- Clue immutability.
- Values and pencil marks.
- Undo/redo.
- Mistake/hint counting.
- Pause/resume elapsed time.
- Completion/failure transitions.
- Save/load round trips.
- Corrupt and incompatible save files.

Keep Sudoku engine and game-state tests independent of wxWidgets. Add only the GUI tests that provide real value; use manual smoke testing for platform-specific rendering and native-control behavior when automated GUI infrastructure is not available.

Never claim tests pass unless they were run in the current working tree. Report skipped or unavailable tests explicitly.

## 12. Build and Code Quality

- Use CMake as the only project build system.
- Support Debug and Release configurations.
- Integrate tests with CTest.
- Keep compiler warnings enabled.
- Run clang-format on changed C++ files.
- Run clang-tidy where configured and practical.
- Avoid platform-specific build instructions that have not been verified.
- Do not add generated binaries, local build directories, or machine-specific paths to Git.

Before changing CMake, inspect the existing configuration and preserve working platform logic.

## 13. UI/UX Rules

Follow the modern minimalist direction in `SPECS.md`.

- Make the board the visual focus.
- Keep spacing, typography, colors, and control sizing consistent.
- Keep light/dark theme colors centralized.
- Provide clear visual differentiation for clues, entries, selection, matching values, conflicts, and incorrect entries.
- Do not rely on color alone for important status.
- Keep the board square and responsive.
- Prefer standard controls for ordinary application interactions.
- Avoid excessive animations, decorative effects, or sound.
- Make keyboard focus visible and preserve keyboard-only play.
- Do not leave visible controls inert or as placeholders when a phase is declared complete.

## 14. Documentation Rules

Keep these documents aligned with the implementation:

- `SPECS.md`: approved product and technical requirements.
- `PLAN.md`: phase order, acceptance criteria, and progress status.
- `AGENTS.md`: coding conventions and agent workflow.
- `README.md`: overview, features, dependencies, build/run instructions, controls, and data location.

Do not silently rewrite product requirements to match an implementation shortcut. If a requirement must change, explain why and update the relevant documentation consistently.

## 15. Required Workflow for Every Phase

Before implementation:

1. Inspect the repository and current Git status.
2. Read relevant sections of `SPECS.md`, `PLAN.md`, and this file.
3. Identify the phase acceptance criteria.
4. Inspect existing code before adding or replacing files.
5. State any material assumptions in the implementation summary; do not ask questions for details already specified.

During implementation:

1. Implement the smallest complete slice that satisfies the phase.
2. Keep changes scoped to the requested phase.
3. Add or update tests alongside behavior.
4. Preserve existing working code unless there is a concrete reason to change it.
5. Do not introduce unrelated features.

Before declaring completion:

1. Configure/build the relevant targets.
2. Run relevant tests and CTest.
3. Run formatting/static analysis where available.
4. Inspect the diff for accidental files, generated artifacts, and unrelated changes.
5. Update documentation and `PLAN.md` progress.
6. Report what changed, commands run, test results, and known limitations.

Do not proceed to the next phase automatically unless explicitly asked.

## 16. Definition of Phase Completion

A phase is complete only when:

- Its acceptance criteria in `PLAN.md` are met.
- The relevant project targets build.
- Relevant automated tests pass.
- No known critical regression remains.
- Documentation is updated where needed.
- Any unverified platform behavior or remaining limitation is stated explicitly.
