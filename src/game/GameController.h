#pragma once

#include <bitset>
#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <optional>

#include "game/GameState.h"
#include "sudoku/DifficultyEvaluator.h"
#include "sudoku/PuzzleGenerator.h"
#include "sudoku/SudokuBoard.h"

namespace sudoku {

struct GameRules {
    // 0 = unlimited. Checked when a mistake is counted, so lowering it mid-game does not fail a game by
    // itself.
    int mistakeLimit = 0;
};

// Owns the active game and enforces its rules. It does not depend on wxWidgets, and every mutating
// operation returns whether it changed anything.
//
// Mistake rule: entering a digit that differs from the stored solution counts one mistake, but only the
// first time that (cell, digit) pair is entered in the game. Clearing and re-entering the same wrong digit,
// undo/redo, repaints and validation never count again. Restarting forgets which pairs were counted.
//
// Edits (values, notes, erase, undo, redo, hints) are accepted only while the game is Active. Reaching the
// mistake limit makes the game Failed; filling the board correctly makes it Completed. Either stops the clock.
class GameController {
public:
    using NowFn = std::function<std::chrono::steady_clock::time_point()>;
    static constexpr std::size_t kMaxHistory = 256;  // undo steps kept (a snapshot is ~400 bytes)

    // `now` is the monotonic time source; it defaults to std::chrono::steady_clock and exists so tests can
    // control time.
    explicit GameController(NowFn now = {});

    // --- Lifecycle ---
    // Starts a game, replacing any current one. Returns false (leaving the current game alone) unless the
    // puzzle has an empty cell, no conflicts, matches `solution`, and has exactly that one solution.
    bool startGame(const Board& puzzle, const Board& solution, Difficulty difficulty);
    bool startGame(const GeneratedPuzzle& generated);
    // Resets the same puzzle to its original state with a fresh clock and counters (also the "Retry" after
    // a failed game).
    bool restart();
    // Installs a saved game, replacing any current one, after checking it is internally consistent (valid
    // unique puzzle, clues untouched, masks in range). The game is always restored Paused with a stopped
    // clock and no undo history. Returns false, leaving the current game alone, if the state is invalid or
    // already finished.
    bool loadGame(GameState state);
    bool pause();
    bool resume();
    bool togglePause();  // resumes a paused game, else pauses

    // --- Selection (allowed in any state while a game exists) ---
    bool selectCell(int cell);
    // Moves the selection by whole rows/columns, staying inside the board. With no selection it selects
    // the first cell.
    bool moveSelection(int rowDelta, int colDelta);
    void clearSelection();

    // --- Editing (Active games only) ---
    // Enters `digit` in an empty or player-filled cell; the same digit again clears it. Clears the cell's
    // notes. Returns false for clues, invalid arguments or a non-Active game.
    bool enterValue(int cell, int digit);
    // Adds or removes a pencil mark. Only valid on empty, non-clue cells.
    bool toggleNote(int cell, int digit);
    // Clears a player value, or if the cell is empty, its notes.
    bool eraseCell(int cell);
    // The same actions on the selected cell: a digit key or number-pad press (a note in notes mode).
    bool inputDigit(int digit);
    bool eraseSelected();
    void toggleNotesMode() { input_.notes = !input_.notes; }
    bool notesMode() const { return input_.notes; }

    // --- Digit-first input ---
    // While the digit lock is on, a digit is picked first and then applied to each cell activated. Like notes
    // mode it is not part of the saved game; the picked digit is forgotten when the game is replaced.
    void toggleDigitLock() {
        input_.digitLock = !input_.digitLock;
        input_.lockedDigit = 0;
    }
    bool digitLock() const { return input_.digitLock; }
    int lockedDigit() const { return input_.lockedDigit; }  // 0 = none
    // A digit key or number-pad press: picks (or, if already picked, drops) the digit while the lock is on,
    // else inputDigit().
    bool pressDigit(int digit);
    // A click on a cell (or Space/Enter): selects it, and applies the picked digit if there is one.
    // Entering the last of the picked digit moves the lock on to the next unfinished one.
    bool activateCell(int cell);
    // A right-click while a digit is picked: selects the cell and toggles that digit's note there.
    bool noteCell(int cell);

    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;

    // --- Hints (Active games only) ---
    // Hints used are never refunded, by undo or otherwise.
    enum class HintResult { Unavailable, Shown, Applied };
    // Two-step logical hint. The first call finds the next deduction, keeps it as activeHint() without
    // touching the board, and counts one hint (not again for the same deduction). The next call applies it:
    // a single places its value; an elimination writes into the notes of the affected cells, first filling
    // empty notes with computed candidates. Applying is one undo step. Any other edit, undo, redo or restart
    // discards a shown hint. Unavailable means no logical deduction exists (nothing is counted).
    //
    // Applied eliminations are remembered, so the next hint builds on them; undo and redo move that memory
    // with the board. It is not saved: after a restore an elimination may be offered (and counted) again.
    //
    // Deductions are computed from the clues plus the player's *correct* entries only, so a wrong entry can
    // never produce a misleading hint.
    HintResult requestHint();
    const std::optional<Deduction>& activeHint() const { return hint_; }
    // Enters the stored solution digit in the selected cell (counts one hint, never a mistake). False, as
    // canReveal() says, for clues, no selection, a cell that is already correct, or a non-Active game.
    bool revealSelected();
    bool canReveal() const;
    // Fills every empty cell's notes with its computed candidates, less those ruled out by applied hints, as
    // one undo step. False, adding no step, if the notes already hold exactly that.
    bool fillCandidates();

    void setRules(const GameRules& rules) { rules_ = rules; }

    // --- Queries ---
    bool hasGame() const { return game_.has_value(); }
    // Edits are accepted only while a game is Active; a Paused one waits to be resumed.
    bool isActive() const { return game_ && game_->status == GameStatus::Active; }
    bool isPaused() const { return game_ && game_->status == GameStatus::Paused; }
    const std::optional<GameState>& game() const { return game_; }
    std::chrono::steady_clock::duration elapsed() const;

    // How many more of `digit` the board has room for: 9 minus those on it, right or wrong (so the number
    // never reveals which entries are correct), and never below 0.
    int remaining(int digit) const;
    bool isClue(int cell) const;
    // The displayed value: the clue, else the player's value, else 0.
    int valueAt(int cell) const;
    // The digit to emphasise: the picked one, else the selected cell's value, else 0.
    int highlightedDigit() const;
    // Digits not already in the selected cell's row, column or box, if it is an empty cell; otherwise all.
    CandidateMask playableDigits() const;
    // Clues plus player values as a board.
    Board currentBoard() const;
    // A player value that differs from the solution.
    bool isIncorrect(int cell) const;
    // Filled cells that duplicate a digit in their row, column or box (independent of correctness).
    std::bitset<kCellCount> conflicts() const;

private:
    struct EditSnapshot {
        std::array<std::uint8_t, kCellCount> playerValues;
        std::array<CandidateMask, kCellCount> notes;
        std::array<CandidateMask, kCellCount> eliminated;
        // removedNotes_ of the one cell an edit changes (-1: none), so undo/redo keep it in step with the value.
        int removedCell = -1;
        std::bitset<kCellCount> removed;
    };

    EditSnapshot snapshot(int removedCell = -1) const;
    void restore(const EditSnapshot& edit);
    void recordEdit(int removedCell = -1);  // push an undo step before a change and drop any redo steps
    void startClock();
    void stopClock();
    void finish(GameStatus status);
    void placeValue(int cell, int digit);
    bool countMistake(int cell, int digit);
    void clearHistory();  // forgets undo/redo, everything about hints and the picked digit
    void advanceLockedDigit();  // once the picked digit is finished, picks the next unfinished one

    Board hintBoard() const;
    void clearValue(int cell);

    NowFn now_;
    GameRules rules_;
    std::optional<Deduction> hint_;
    std::optional<Deduction> lastCountedHint_;
    // Candidates ruled out by applied elimination hints. Deductions use only correct values, so these stay
    // true of the solution whatever the player does next.
    std::array<CandidateMask, kCellCount> eliminated_{};
    // For each cell the player filled: the peers whose notes lost its digit (see clearValue()).
    std::array<std::bitset<kCellCount>, kCellCount> removedNotes_{};
    std::optional<GameState> game_;
    // How digits are entered. Like the clock these belong to the controller, not to the saved game.
    struct InputMode {
        bool notes = false;
        bool digitLock = false;
        int lockedDigit = 0;
    } input_;
    bool running_ = false;
    std::chrono::steady_clock::time_point runningSince_;
    std::deque<EditSnapshot> undo_;
    std::deque<EditSnapshot> redo_;
};

}  // namespace sudoku
