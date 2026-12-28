#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <string_view>
#include <vector>

#include "game/GameController.h"
#include "game/TimeFormat.h"
#include "sudoku/PuzzleGenerator.h"
#include "sudoku/SudokuSolver.h"
#include "support.h"

using namespace sudoku;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";

// Row 0 of the puzzle is "530070000" and of the solution "534678912": cells 0, 1 and 4 are clues; cell 2
// is empty with solution 4, cell 3 solution 6, cell 7 solution 1.
constexpr int kClue = 0;
constexpr int kCell = 2;

Board parse(std::string_view text) {
    auto board = Board::fromString(text);
    REQUIRE(board.has_value());
    return *board;
}

struct Fixture {
    FakeClock clock;
    GameController game{ clock.fn() };

    Fixture() { REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Medium)); }

    const GameState& state() const { return *game.game(); }
    int solutionAt(int cell) const { return state().solution.at(cell); }
    // A digit that is wrong for the cell.
    int wrongFor(int cell, int which = 0) const {
        int found = 0;
        for (int digit = 1; digit <= 9; ++digit) {
            if (digit != solutionAt(cell) && found++ == which) {
                return digit;
            }
        }
        return 0;
    }
    void fillEverythingCorrectly(int skipCell = -1) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (cell != skipCell && !game.isClue(cell)) {
                REQUIRE(game.enterValue(cell, solutionAt(cell)));
            }
        }
    }
};

}  // namespace

TEST_CASE("startGame validates the puzzle", "[game]") {
    FakeClock clock;
    GameController game(clock.fn());
    REQUIRE_FALSE(game.hasGame());

    SECTION("accepts a valid puzzle and starts clean") {
        REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Hard));
        const GameState& s = *game.game();
        REQUIRE(s.status == GameStatus::Active);
        REQUIRE(s.difficulty == Difficulty::Hard);
        REQUIRE(s.mistakes == 0);
        REQUIRE(s.hints == 0);
        REQUIRE_FALSE(s.selected.has_value());
        REQUIRE(game.elapsed() == 0s);
        REQUIRE_FALSE(game.canUndo());
    }
    SECTION("accepts a generated puzzle") {
        GeneratorOptions options;
        options.seed = 3;
        const auto generated = generatePuzzle(Difficulty::Easy, options);
        REQUIRE(generated.has_value());
        REQUIRE(game.startGame(*generated));
        REQUIRE(game.game()->difficulty == Difficulty::Easy);
    }
    SECTION("rejects a solution that is not a valid grid") {
        Board bad = parse(kSolved);
        bad.set(0, 1);
        REQUIRE_FALSE(game.startGame(parse(kPuzzle), bad, Difficulty::Easy));
        REQUIRE_FALSE(game.hasGame());
    }
    SECTION("rejects a solution that disagrees with the clues") {
        Board puzzle = parse(kPuzzle);
        puzzle.set(kCell, 9);  // a clue the solution does not contain
        REQUIRE_FALSE(game.startGame(puzzle, parse(kSolved), Difficulty::Easy));
    }
    SECTION("rejects a puzzle with several solutions") {
        Board puzzle = parse(kSolved);
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (puzzle.at(cell) == 1 || puzzle.at(cell) == 2) {
                puzzle.set(cell, 0);
            }
        }
        REQUIRE_FALSE(game.startGame(puzzle, parse(kSolved), Difficulty::Easy));
    }
    SECTION("rejects an already completed puzzle") {
        REQUIRE_FALSE(game.startGame(parse(kSolved), parse(kSolved), Difficulty::Easy));
    }
    SECTION("a failed start leaves the current game alone") {
        REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE(game.enterValue(kCell, 4));
        Board bad = parse(kSolved);
        bad.set(0, 1);
        REQUIRE_FALSE(game.startGame(parse(kPuzzle), bad, Difficulty::Easy));
        REQUIRE(game.valueAt(kCell) == 4);
    }
}

TEST_CASE("every operation is refused without a game", "[game]") {
    GameController game;
    REQUIRE_FALSE(game.enterValue(kCell, 4));
    REQUIRE_FALSE(game.toggleNote(kCell, 4));
    REQUIRE_FALSE(game.eraseCell(kCell));
    REQUIRE_FALSE(game.inputDigit(4));
    REQUIRE_FALSE(game.eraseSelected());
    REQUIRE_FALSE(game.selectCell(kCell));
    REQUIRE_FALSE(game.moveSelection(1, 0));
    REQUIRE_FALSE(game.undo());
    REQUIRE_FALSE(game.redo());
    REQUIRE_FALSE(game.pause());
    REQUIRE_FALSE(game.resume());
    REQUIRE_FALSE(game.restart());
    REQUIRE(game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(game.elapsed() == 0s);
}

TEST_CASE("original clues are immutable", "[game]") {
    Fixture f;
    REQUIRE(f.game.isClue(kClue));
    const Board before = f.game.currentBoard();

    REQUIRE_FALSE(f.game.enterValue(kClue, 9));
    REQUIRE_FALSE(f.game.enterValue(kClue, f.game.valueAt(kClue)));  // not even the same digit
    REQUIRE_FALSE(f.game.toggleNote(kClue, 9));
    REQUIRE_FALSE(f.game.eraseCell(kClue));
    f.game.selectCell(kClue);
    REQUIRE_FALSE(f.game.inputDigit(9));
    REQUIRE_FALSE(f.game.eraseSelected());

    REQUIRE(f.game.currentBoard() == before);
    REQUIRE(f.state().mistakes == 0);
    REQUIRE_FALSE(f.game.canUndo());
}

TEST_CASE("value entry, replacement and erase", "[game]") {
    Fixture f;
    REQUIRE(f.game.enterValue(kCell, 4));
    REQUIRE(f.game.valueAt(kCell) == 4);

    SECTION("a different digit replaces the value") {
        REQUIRE(f.game.enterValue(kCell, 1));
        REQUIRE(f.game.valueAt(kCell) == 1);
    }
    SECTION("the same digit again clears the cell") {
        REQUIRE(f.game.enterValue(kCell, 4));
        REQUIRE(f.game.valueAt(kCell) == 0);
    }
    SECTION("erase clears the value") {
        REQUIRE(f.game.eraseCell(kCell));
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE_FALSE(f.game.eraseCell(kCell));  // nothing left to erase
    }
    SECTION("invalid arguments are rejected") {
        REQUIRE_FALSE(f.game.enterValue(kCell, 0));
        REQUIRE_FALSE(f.game.enterValue(kCell, 10));
        REQUIRE_FALSE(f.game.enterValue(-1, 4));
        REQUIRE_FALSE(f.game.enterValue(81, 4));
        REQUIRE_FALSE(f.game.toggleNote(81, 4));
        REQUIRE_FALSE(f.game.eraseCell(-1));
        REQUIRE(f.game.valueAt(kCell) == 4);
    }
}

TEST_CASE("notes and values stay separate", "[game][notes]") {
    Fixture f;

    SECTION("notes toggle on and off") {
        REQUIRE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.game.toggleNote(kCell, 4));
        REQUIRE(f.state().notes[kCell] == (digitMask(1) | digitMask(4)));
        REQUIRE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.state().notes[kCell] == digitMask(4));
        REQUIRE(f.game.valueAt(kCell) == 0);
    }
    SECTION("entering a value clears the cell's notes") {
        f.game.toggleNote(kCell, 1);
        f.game.toggleNote(kCell, 4);
        REQUIRE(f.game.enterValue(kCell, 4));
        REQUIRE(f.state().notes[kCell] == 0);
    }
    SECTION("notes cannot be added to a filled cell") {
        f.game.enterValue(kCell, 4);
        REQUIRE_FALSE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.state().notes[kCell] == 0);
    }
    SECTION("erase clears the value first, then the notes") {
        f.game.toggleNote(kCell, 1);
        REQUIRE(f.game.eraseCell(kCell));
        REQUIRE(f.state().notes[kCell] == 0);
        REQUIRE_FALSE(f.game.eraseCell(kCell));
    }
    SECTION("notes mode routes digits to pencil marks") {
        f.game.selectCell(kCell);
        f.game.toggleNotesMode();
        REQUIRE(f.game.notesMode());
        REQUIRE(f.game.inputDigit(7));
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(7));
        f.game.toggleNotesMode();
        REQUIRE(f.game.inputDigit(4));
        REQUIRE(f.game.valueAt(kCell) == 4);
    }
    SECTION("input needs a selected cell") {
        REQUIRE_FALSE(f.game.inputDigit(4));
        REQUIRE_FALSE(f.game.eraseSelected());
    }
}

TEST_CASE("entering a digit removes it from its peers' notes, and clearing it puts it back", "[game][notes]") {
    Fixture f;
    // One peer in each unit of cell 2 where a 4 is still possible, so that a restored 4 is a genuine candidate
    // (the 9 is just a second note to leave alone).
    const auto peerWhere = [&](auto inUnit) {
        for (const int peer : peersOf(kCell)) {
            const CandidateMask open = candidates(f.game.currentBoard(), peer);
            if (inUnit(peer) && (open & digitMask(4)) != 0) {
                return peer;
            }
        }
        FAIL("no suitable peer");
        return -1;
    };
    const int sameRow = peerWhere([](int c) { return rowOf(c) == rowOf(kCell); });
    const int sameColumn = peerWhere([](int c) { return colOf(c) == colOf(kCell); });
    const int emptyInBox = peerWhere([](int c) { return boxOf(c) == boxOf(kCell) && rowOf(c) != rowOf(kCell) &&
                                                         colOf(c) != colOf(kCell); });
    const int unrelated = cellIndex(4, 1);  // empty; shares no unit with cell 2
    REQUIRE_FALSE(f.game.isClue(unrelated));
    for (const int cell : { sameRow, sameColumn, emptyInBox, unrelated }) {
        f.game.toggleNote(cell, 4);
        f.game.toggleNote(cell, 9);
    }
    const auto notesAt = [&](int cell) { return f.state().notes[static_cast<std::size_t>(cell)]; };
    const auto peersLoseTheFour = [&] {
        for (const int cell : { sameRow, sameColumn, emptyInBox }) {
            REQUIRE(notesAt(cell) == digitMask(9));
        }
        REQUIRE(notesAt(unrelated) == (digitMask(4) | digitMask(9)));
    };
    const auto allNotesBack = [&] {
        for (const int cell : { sameRow, sameColumn, emptyInBox, unrelated }) {
            REQUIRE(notesAt(cell) == (digitMask(4) | digitMask(9)));
        }
    };

    f.game.enterValue(kCell, 4);
    SECTION("the digit leaves every peer's notes and only theirs") {
        peersLoseTheFour();
    }
    SECTION("undo brings the peers' notes back along with the value") {
        REQUIRE(f.game.undo());
        REQUIRE(f.game.valueAt(kCell) == 0);
        allNotesBack();
    }
    SECTION("erasing the digit restores the notes it removed") {
        REQUIRE(f.game.eraseCell(kCell));
        allNotesBack();
        // Undo of the erase and a second erase keep the same result.
        REQUIRE(f.game.undo());
        peersLoseTheFour();
        REQUIRE(f.game.eraseCell(kCell));
        allNotesBack();
    }
    SECTION("typing the same digit again restores them too") {
        f.game.enterValue(kCell, 4);
        allNotesBack();
    }
    SECTION("replacing the digit restores the old one and removes the new one") {
        f.game.enterValue(kCell, 9);
        for (const int cell : { sameRow, sameColumn, emptyInBox }) {
            REQUIRE(notesAt(cell) == digitMask(4));
        }
    }
    SECTION("a note the player had already removed stays removed") {
        f.game.eraseCell(kCell);
        f.game.toggleNote(sameRow, 4);  // the player drops the 4 by hand
        f.game.enterValue(kCell, 4);
        f.game.eraseCell(kCell);
        REQUIRE(notesAt(sameRow) == digitMask(9));
    }
    SECTION("a candidate another digit now rules out is not restored") {
        // A 4 elsewhere in sameRow's row, so the 4 is no longer possible there once cell 2 is cleared.
        const int other = cellIndex(rowOf(sameRow), colOf(sameRow) == 8 ? 7 : 8);
        REQUIRE_FALSE(f.game.isClue(other));
        f.game.enterValue(other, 4);
        f.game.eraseCell(kCell);
        REQUIRE((notesAt(sameRow) & digitMask(4)) == 0);
    }
}

TEST_CASE("mistakes are counted once per wrong entry", "[game][mistakes]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);

    SECTION("a correct entry is not a mistake") {
        f.game.enterValue(kCell, f.solutionAt(kCell));
        REQUIRE(f.state().mistakes == 0);
    }
    SECTION("a wrong entry counts once") {
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("clearing and re-entering the same wrong digit does not count again") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, wrong);  // clears
        f.game.enterValue(kCell, wrong);
        f.game.eraseCell(kCell);
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("a different wrong digit is a new mistake") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, f.wrongFor(kCell, 1));
        REQUIRE(f.state().mistakes == 2);
    }
    SECTION("replacing a wrong digit with the correct one keeps the count") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, f.solutionAt(kCell));
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("undo and redo never change the count") {
        f.game.enterValue(kCell, wrong);
        f.game.undo();
        REQUIRE(f.state().mistakes == 1);
        f.game.redo();
        REQUIRE(f.state().mistakes == 1);
        f.game.undo();
        f.game.enterValue(kCell, wrong);  // same wrong entry again after undo
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("the same digit in another cell is its own mistake") {
        f.game.enterValue(kCell, wrong);
        const int other = 3;
        f.game.enterValue(other, f.wrongFor(other));
        REQUIRE(f.state().mistakes == 2);
    }
    SECTION("notes and erasing never count") {
        f.game.toggleNote(kCell, wrong);
        f.game.eraseCell(kCell);
        REQUIRE(f.state().mistakes == 0);
    }
}

TEST_CASE("rule conflicts and incorrect entries are distinct", "[game][mistakes]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);  // 1 is wrong for cell 2 and does not clash with its peers
    REQUIRE(wrong == 1);

    SECTION("wrong but conflict-free") {
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().none());
    }
    SECTION("conflicting and wrong") {
        f.game.enterValue(kCell, 5);  // a 5 already sits at cell 0 in the same row
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().test(kCell));
        REQUIRE(f.game.conflicts().test(kClue));
        REQUIRE_FALSE(f.game.isIncorrect(kClue));
    }
    SECTION("a correct entry can be flagged because another entry is wrong") {
        f.game.enterValue(kCell, wrong);  // wrong 1 in row 0
        f.game.enterValue(7, 1);          // the correct 1 for cell 7, same row
        REQUIRE_FALSE(f.game.isIncorrect(7));
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().test(7));
        REQUIRE(f.game.conflicts().test(kCell));
    }
    SECTION("a correct, unclashing entry is neither") {
        f.game.enterValue(kCell, 4);
        REQUIRE_FALSE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().none());
    }
}

TEST_CASE("the mistake limit fails the game without deleting progress", "[game][mistakes]") {
    Fixture f;
    GameRules rules;
    rules.mistakeLimit = 2;
    f.game.setRules(rules);

    f.game.enterValue(kCell, f.wrongFor(kCell));  // first mistake
    REQUIRE(f.state().status == GameStatus::Active);
    f.game.enterValue(3, f.wrongFor(3));  // second mistake reaches the limit
    REQUIRE(f.state().mistakes == 2);
    REQUIRE(f.state().status == GameStatus::Failed);

    // Progress stays on the board, but the board is now read-only.
    REQUIRE(f.game.valueAt(kCell) == f.wrongFor(kCell));
    REQUIRE(f.game.valueAt(3) == f.wrongFor(3));
    REQUIRE_FALSE(f.game.enterValue(7, 1));
    REQUIRE_FALSE(f.game.toggleNote(7, 1));
    REQUIRE_FALSE(f.game.eraseCell(kCell));
    REQUIRE_FALSE(f.game.undo());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE_FALSE(f.game.pause());

    SECTION("retry restarts the same puzzle") {
        REQUIRE(f.game.restart());
        REQUIRE(f.state().status == GameStatus::Active);
        REQUIRE(f.state().mistakes == 0);
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.game.currentBoard() == parse(kPuzzle));
    }
}

TEST_CASE("unlimited mistakes never fail the game", "[game][mistakes]") {
    Fixture f;  // default rules: limit 0
    int mistakes = 0;
    for (int cell = 2; cell < 9; ++cell) {
        if (!f.game.isClue(cell)) {
            f.game.enterValue(cell, f.wrongFor(cell));
            ++mistakes;
        }
    }
    REQUIRE(f.state().mistakes == mistakes);
    REQUIRE(f.state().status == GameStatus::Active);
}

TEST_CASE("hints are counted and never refunded", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.state().hints == 2);

    f.game.enterValue(kCell, 4);
    f.game.undo();
    f.game.restart();
    REQUIRE(f.state().hints == 0);  // only an explicit restart starts the counters afresh

    f.game.requestHint();
    f.game.enterValue(kCell, 4);
    f.game.undo();
    f.game.redo();
    f.game.undo();
    REQUIRE(f.state().hints == 1);

    f.game.pause();
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("undo and redo restore values and notes only", "[game][undo]") {
    Fixture f;
    f.game.toggleNote(kCell, 1);
    f.game.enterValue(3, f.wrongFor(3));
    f.game.selectCell(5);
    f.game.requestHint();
    f.clock.advance(7s);

    SECTION("undo and redo walk through the edits") {
        REQUIRE(f.game.canUndo());
        REQUIRE_FALSE(f.game.canRedo());
        REQUIRE(f.game.undo());  // the wrong value in cell 3
        REQUIRE(f.game.valueAt(3) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(1));
        REQUIRE(f.game.undo());  // the note in cell 2
        REQUIRE(f.state().notes[kCell] == 0);
        REQUIRE_FALSE(f.game.undo());
        REQUIRE(f.game.redo());
        REQUIRE(f.state().notes[kCell] == digitMask(1));
        REQUIRE(f.game.redo());
        REQUIRE(f.game.valueAt(3) == f.wrongFor(3));
        REQUIRE_FALSE(f.game.redo());
    }
    SECTION("a new edit discards the redo steps") {
        f.game.undo();
        REQUIRE(f.game.canRedo());
        f.game.toggleNote(7, 2);
        REQUIRE_FALSE(f.game.canRedo());
    }
    SECTION("selection, timer, mistakes and hints are not rolled back") {
        f.game.undo();
        f.game.undo();
        REQUIRE(f.state().selected == 5);
        REQUIRE(f.game.elapsed() == 7s);
        REQUIRE(f.state().mistakes == 1);
        REQUIRE(f.state().hints == 1);
    }
    SECTION("values and notes are restored together") {
        f.game.toggleNote(kCell, 5);
        f.game.enterValue(kCell, 4);  // clears the cell-2 note
        REQUIRE(f.state().notes[kCell] == 0);
        f.game.undo();
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(5));
    }
    SECTION("starting or restarting clears the history") {
        f.game.restart();
        REQUIRE_FALSE(f.game.canUndo());
        REQUIRE_FALSE(f.game.canRedo());
        f.game.toggleNote(kCell, 1);
        f.game.undo();
        REQUIRE(f.game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE_FALSE(f.game.canRedo());
        REQUIRE_FALSE(f.game.canUndo());
    }
}

TEST_CASE("undo history is bounded", "[game][undo]") {
    Fixture f;
    for (std::size_t i = 0; i < GameController::kMaxHistory + 50; ++i) {
        REQUIRE(f.game.toggleNote(kCell, 1));
    }
    std::size_t undone = 0;
    while (f.game.undo()) {
        ++undone;
    }
    REQUIRE(undone == GameController::kMaxHistory);
}

TEST_CASE("the clock counts only active time", "[game][timer]") {
    Fixture f;
    REQUIRE(f.game.elapsed() == 0s);

    f.clock.advance(10s);
    REQUIRE(f.game.elapsed() == 10s);

    REQUIRE(f.game.pause());
    REQUIRE(f.state().status == GameStatus::Paused);
    f.clock.advance(100s);
    REQUIRE(f.game.elapsed() == 10s);

    REQUIRE(f.game.resume());
    f.clock.advance(5s);
    REQUIRE(f.game.elapsed() == 15s);

    SECTION("pausing and resuming repeatedly loses nothing") {
        for (int i = 0; i < 100; ++i) {
            f.game.pause();
            f.clock.advance(1s);
            f.game.resume();
            f.clock.advance(1ms);
        }
        REQUIRE(f.game.elapsed() == 15s + 100ms);
    }
    SECTION("pause and resume only apply in the right states") {
        REQUIRE_FALSE(f.game.resume());
        REQUIRE(f.game.pause());
        REQUIRE_FALSE(f.game.pause());
    }
    SECTION("edits are refused while paused") {
        f.game.pause();
        REQUIRE_FALSE(f.game.enterValue(kCell, 4));
        REQUIRE_FALSE(f.game.toggleNote(kCell, 4));
        REQUIRE_FALSE(f.game.undo());
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.game.selectCell(kCell));  // selection is not an edit
    }
    SECTION("restart zeroes the clock and runs it again") {
        f.game.restart();
        REQUIRE(f.game.elapsed() == 0s);
        f.clock.advance(3s);
        REQUIRE(f.game.elapsed() == 3s);
    }
    SECTION("a new game starts at zero") {
        REQUIRE(f.game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE(f.game.elapsed() == 0s);
    }
}

TEST_CASE("completion requires the whole board to be correct", "[game][completion]") {
    Fixture f;

    SECTION("a full board with a wrong cell is not complete") {
        f.fillEverythingCorrectly(kCell);
        f.game.enterValue(kCell, f.wrongFor(kCell));
        REQUIRE(f.state().status == GameStatus::Active);

        SECTION("fixing the last cell completes it") {
            f.game.enterValue(kCell, f.solutionAt(kCell));
            REQUIRE(f.state().status == GameStatus::Completed);
        }
    }
    SECTION("the last correct entry completes the game and stops the clock") {
        f.fillEverythingCorrectly(kCell);
        REQUIRE(f.state().status == GameStatus::Active);
        f.clock.advance(42s);
        REQUIRE(f.game.enterValue(kCell, f.solutionAt(kCell)));
        REQUIRE(f.state().status == GameStatus::Completed);
        REQUIRE(f.game.currentBoard() == parse(kSolved));

        f.clock.advance(1000s);
        REQUIRE(f.game.elapsed() == 42s);

        // The finished board is read-only.
        REQUIRE_FALSE(f.game.enterValue(kCell, 1));
        REQUIRE_FALSE(f.game.eraseCell(kCell));
        REQUIRE_FALSE(f.game.toggleNote(kCell, 1));
        REQUIRE_FALSE(f.game.undo());
        REQUIRE_FALSE(f.game.pause());
        REQUIRE(f.game.currentBoard() == parse(kSolved));

        REQUIRE(f.game.restart());
        REQUIRE(f.state().status == GameStatus::Active);
    }
}

TEST_CASE("restart resets progress but keeps the puzzle", "[game]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);
    f.game.enterValue(kCell, wrong);
    f.game.toggleNote(3, 2);
    f.game.requestHint();
    f.game.selectCell(kCell);
    f.clock.advance(30s);

    REQUIRE(f.game.restart());
    REQUIRE(f.game.currentBoard() == parse(kPuzzle));
    REQUIRE(f.state().notes[3] == 0);
    REQUIRE(f.state().mistakes == 0);
    REQUIRE(f.state().hints == 0);
    REQUIRE_FALSE(f.state().selected.has_value());
    REQUIRE(f.state().difficulty == Difficulty::Medium);

    // The counted-wrong-entries memory is reset too: the same wrong entry counts again.
    f.game.enterValue(kCell, wrong);
    REQUIRE(f.state().mistakes == 1);
}

TEST_CASE("selection stays on the board", "[game][selection]") {
    Fixture f;
    REQUIRE_FALSE(f.state().selected.has_value());

    SECTION("arrow keys with no selection start at the first cell") {
        REQUIRE(f.game.moveSelection(1, 0));
        REQUIRE(f.state().selected == 0);
    }
    SECTION("movement is clamped at every edge") {
        f.game.selectCell(0);
        f.game.moveSelection(-1, 0);
        REQUIRE(f.state().selected == 0);
        f.game.moveSelection(0, -1);
        REQUIRE(f.state().selected == 0);
        f.game.selectCell(80);
        f.game.moveSelection(1, 0);
        REQUIRE(f.state().selected == 80);
        f.game.moveSelection(0, 1);
        REQUIRE(f.state().selected == 80);
        f.game.selectCell(8);
        f.game.moveSelection(0, 1);
        REQUIRE(f.state().selected == 8);  // does not wrap to the next row
        f.game.moveSelection(1, 0);
        REQUIRE(f.state().selected == 17);
    }
    SECTION("invalid cells are rejected") {
        REQUIRE_FALSE(f.game.selectCell(-1));
        REQUIRE_FALSE(f.game.selectCell(81));
        REQUIRE_FALSE(f.state().selected.has_value());
    }
    SECTION("selection can be cleared and clues can be selected") {
        REQUIRE(f.game.selectCell(kClue));
        f.game.clearSelection();
        REQUIRE_FALSE(f.state().selected.has_value());
    }
}

TEST_CASE("elapsed time is formatted for display", "[game][timer]") {
    REQUIRE(formatElapsed(0s) == "0:00");
    REQUIRE(formatElapsed(9s) == "0:09");
    REQUIRE(formatElapsed(65s) == "1:05");
    REQUIRE(formatElapsed(59min + 59s) == "59:59");
    REQUIRE(formatElapsed(1h) == "1:00:00");
    REQUIRE(formatElapsed(3h + 7min + 4s) == "3:07:04");
    REQUIRE(formatElapsed(1500ms) == "0:01");  // sub-second parts are dropped, not rounded
    REQUIRE(formatElapsed(-5s) == "0:00");
}

TEST_CASE("logical hints are two-step and verified", "[game][hints]") {
    Fixture f;
    const Board before = f.game.currentBoard();

    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.activeHint().has_value());
    REQUIRE(f.state().hints == 1);
    REQUIRE(f.game.currentBoard() == before);  // the first step changes nothing

    const Deduction hint = *f.game.activeHint();
    REQUIRE(hint.placeCell >= 0);  // this puzzle starts with a single
    REQUIRE(hint.placeDigit == f.solutionAt(hint.placeCell));

    REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    REQUIRE_FALSE(f.game.activeHint().has_value());
    REQUIRE(f.game.valueAt(hint.placeCell) == hint.placeDigit);
    REQUIRE(f.state().hints == 1);  // applying is not a second hint

    REQUIRE(f.game.undo());
    REQUIRE(f.game.valueAt(hint.placeCell) == 0);
    REQUIRE(f.state().hints == 1);  // undo never refunds
}

TEST_CASE("an edit discards a shown hint and the same deduction is not recounted", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    const Deduction hint = *f.game.activeHint();

    REQUIRE(f.game.toggleNote(kCell, 4));  // unrelated edit
    REQUIRE_FALSE(f.game.activeHint().has_value());

    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(*f.game.activeHint() == hint);
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("a wrong entry never produces a misleading hint", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    const Deduction hint = *f.game.activeHint();
    if (hint.placeCell >= 0) {
        REQUIRE(hint.placeDigit == f.solutionAt(hint.placeCell));
    }
}

TEST_CASE("hints are unavailable outside an active game", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.pause());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(f.state().hints == 0);
}

TEST_CASE("repeated hints solve the puzzle", "[game][hints]") {
    Fixture f;
    for (int i = 0; i < 500 && f.state().status == GameStatus::Active; ++i) {
        REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
        REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    }
    REQUIRE(f.state().status == GameStatus::Completed);
    REQUIRE(f.state().mistakes == 0);
}

TEST_CASE("elimination hints write into notes and undo restores them", "[game][hints]") {
    GameController game;
    const Board puzzle = parse(fallbackPuzzles(Difficulty::Expert).front());
    const auto solution = solve(puzzle);
    REQUIRE(solution.has_value());
    REQUIRE(game.startGame(puzzle, *solution, Difficulty::Expert));

    bool found = false;
    for (int i = 0; i < 500 && game.game()->status == GameStatus::Active && !found; ++i) {
        REQUIRE(game.requestHint() == GameController::HintResult::Shown);
        const Deduction hint = *game.activeHint();
        const auto notesBefore = game.game()->notes;
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
        if (hint.placeCell >= 0) {
            continue;
        }
        found = true;
        for (const Elimination& e : hint.eliminations) {
            const CandidateMask notes = game.game()->notes[static_cast<std::size_t>(e.cell)];
            REQUIRE((notes & e.digits) == 0);
            REQUIRE(notes != 0);
        }
        REQUIRE(game.undo());
        REQUIRE(game.game()->notes == notesBefore);
    }
    REQUIRE(found);
}

TEST_CASE("reveal enters the solution digit and counts a hint, not a mistake", "[game][hints]") {
    Fixture f;
    REQUIRE_FALSE(f.game.revealSelected());  // nothing selected
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE_FALSE(f.game.revealSelected());

    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.state().mistakes == 1);
    REQUIRE(f.game.revealSelected());
    REQUIRE(f.game.valueAt(kCell) == f.solutionAt(kCell));
    REQUIRE(f.state().hints == 1);
    REQUIRE(f.state().mistakes == 1);
    REQUIRE_FALSE(f.game.revealSelected());  // already correct
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("fill candidates computes notes for empty cells in one undo step", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.fillCandidates());
    const Board board = f.game.currentBoard();
    for (int cell = 0; cell < kCellCount; ++cell) {
        const CandidateMask expected = board.isEmpty(cell) ? candidates(board, cell) : CandidateMask{ 0 };
        REQUIRE(f.state().notes[static_cast<std::size_t>(cell)] == expected);
    }
    REQUIRE(f.game.undo());
    REQUIRE(f.state().notes[static_cast<std::size_t>(kCell)] == 0);
}

namespace {

// Starts a bundled puzzle, so hint tests can use boards that are known to need eliminations.
void startBundled(GameController& game, Difficulty difficulty, std::string_view text) {
    const Board puzzle = parse(text);
    const auto solution = solve(puzzle);
    REQUIRE(solution.has_value());
    REQUIRE(game.startGame(puzzle, *solution, difficulty));
}

// Applies hints until the next one is an elimination, and leaves that one shown.
Deduction advanceToElimination(GameController& game) {
    for (int i = 0; i < 100; ++i) {
        REQUIRE(game.requestHint() == GameController::HintResult::Shown);
        const Deduction hint = *game.activeHint();
        if (hint.placeCell < 0) {
            return hint;
        }
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
    }
    FAIL("no elimination hint found");
    return {};
}

}  // namespace

TEST_CASE("every bundled puzzle can be finished by hints alone", "[game][hints]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto difficulty = static_cast<Difficulty>(d);
        for (const std::string_view text : fallbackPuzzles(difficulty)) {
            CAPTURE(difficultyName(difficulty), text);
            GameController game;
            startBundled(game, difficulty, text);
            for (int i = 0; i < 500 && game.game()->status == GameStatus::Active; ++i) {
                REQUIRE(game.requestHint() == GameController::HintResult::Shown);
                REQUIRE(game.requestHint() == GameController::HintResult::Applied);
            }
            REQUIRE(game.game()->status == GameStatus::Completed);
        }
    }
}

TEST_CASE("undoing an applied elimination offers it again", "[game][hints]") {
    GameController game;
    startBundled(game, Difficulty::Expert, fallbackPuzzles(Difficulty::Expert).front());
    const Deduction elimination = advanceToElimination(game);

    REQUIRE(game.requestHint() == GameController::HintResult::Applied);
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE_FALSE(*game.activeHint() == elimination);  // progress was remembered

    REQUIRE(game.undo());
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(*game.activeHint() == elimination);
}

TEST_CASE("an elimination hint over a wrong entry leaves a loadable game", "[game][hints]") {
    GameController game;
    startBundled(game, Difficulty::Expert, fallbackPuzzles(Difficulty::Expert).front());
    const Deduction elimination = advanceToElimination(game);

    const int cell = elimination.eliminations.front().cell;
    const int wrong = game.game()->solution.at(cell) % 9 + 1;
    REQUIRE(game.enterValue(cell, wrong));
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(game.requestHint() == GameController::HintResult::Applied);

    REQUIRE(game.game()->notes[static_cast<std::size_t>(cell)] == 0);
    GameController restored;
    REQUIRE(restored.loadGame(*game.game()));
}

TEST_CASE("remaining digits count everything on the board, right or wrong", "[game]") {
    Fixture f;
    REQUIRE(f.game.remaining(5) == 6);  // three 5s are clues
    f.game.enterValue(kCell, 5);        // wrong, but it still takes up a place
    REQUIRE(f.game.remaining(5) == 5);
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (!f.game.isClue(cell) && f.game.valueAt(cell) != 5) {
            f.game.enterValue(cell, 5);
        }
    }
    REQUIRE(f.game.remaining(5) == 0);
}

TEST_CASE("filling notes keeps the eliminations from applied hints", "[game][hints]") {
    GameController game;
    const auto puzzle = Board::fromString(fallbackPuzzles(Difficulty::Hard).front());
    REQUIRE(puzzle.has_value());
    REQUIRE(game.startGame(*puzzle, *solve(*puzzle), Difficulty::Hard));

    std::optional<Elimination> removed;
    while (!removed && game.requestHint() == GameController::HintResult::Shown) {
        const Deduction hint = *game.activeHint();
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
        if (hint.placeCell < 0) {
            removed = hint.eliminations.front();
        }
    }
    REQUIRE(removed.has_value());

    REQUIRE(game.fillCandidates());
    REQUIRE((game.game()->notes[static_cast<std::size_t>(removed->cell)] & removed->digits) == 0);
}

TEST_CASE("filling notes that are already filled changes nothing", "[game][notes]") {
    Fixture f;
    REQUIRE(f.game.fillCandidates());
    REQUIRE(f.game.undo());
    REQUIRE(f.game.redo());

    REQUIRE_FALSE(f.game.fillCandidates());
    REQUIRE(f.game.undo());  // the one real fill
    REQUIRE_FALSE(f.game.canUndo());


    // A call that changes nothing keeps the redo step and the shown hint.
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.redo());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE_FALSE(f.game.fillCandidates());
    REQUIRE(f.game.activeHint().has_value());
}

TEST_CASE("pause toggles and reveal is offered only where it would change something", "[game]") {
    Fixture f;
    REQUIRE_FALSE(f.game.canReveal());  // nothing selected
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE_FALSE(f.game.canReveal());
    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.canReveal());
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.game.canReveal());

    REQUIRE(f.game.togglePause());
    REQUIRE(f.state().status == GameStatus::Paused);
    REQUIRE_FALSE(f.game.canReveal());
    REQUIRE(f.game.togglePause());
    REQUIRE(f.state().status == GameStatus::Active);

    REQUIRE(f.game.revealSelected());
    REQUIRE_FALSE(f.game.canReveal());
}

TEST_CASE("digit lock picks a digit and applies it to activated cells", "[game][input]") {
    Fixture f;
    f.game.toggleDigitLock();
    const int digit = f.solutionAt(kCell);
    REQUIRE(f.game.pressDigit(digit));
    REQUIRE(f.game.lockedDigit() == digit);
    REQUIRE(f.game.highlightedDigit() == digit);
    REQUIRE(f.game.valueAt(kCell) == 0);  // picking enters nothing

    REQUIRE(f.game.activateCell(kCell));
    REQUIRE(f.game.valueAt(kCell) == digit);
    REQUIRE(f.game.activateCell(kClue));  // a clue is only selected
    REQUIRE(f.game.valueAt(kCell) == digit);

    REQUIRE(f.game.pressDigit(digit));  // the same digit again drops it
    REQUIRE(f.game.lockedDigit() == 0);

    REQUIRE(f.game.pressDigit(digit));
    REQUIRE(f.game.restart());
    REQUIRE(f.game.lockedDigit() == 0);
    REQUIRE(f.game.digitLock());  // the mode itself stays
}

TEST_CASE("without the digit lock a press acts on the selected cell", "[game][input]") {
    Fixture f;
    REQUIRE(f.game.activateCell(kCell));
    REQUIRE(f.game.valueAt(kCell) == 0);
    REQUIRE(f.game.pressDigit(4));
    REQUIRE(f.game.valueAt(kCell) == 4);
    REQUIRE(f.game.highlightedDigit() == 4);
}

TEST_CASE("playable digits exclude those in the selected cell's units", "[game][input]") {
    Fixture f;
    REQUIRE(f.game.playableDigits() == kAllCandidates);  // nothing selected
    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.playableDigits() == candidates(f.game.currentBoard(), kCell));
    REQUIRE((f.game.playableDigits() & digitMask(f.solutionAt(kCell))) != 0);
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE(f.game.playableDigits() == kAllCandidates);
}

TEST_CASE("the digit lock moves on once its digit is finished", "[game][input]") {
    Fixture f;
    f.game.toggleDigitLock();
    const int digit = f.solutionAt(kCell);
    REQUIRE(f.game.pressDigit(digit));
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (f.solutionAt(cell) == digit && f.game.valueAt(cell) == 0) {
            REQUIRE(f.game.lockedDigit() == digit);
            REQUIRE(f.game.activateCell(cell));
        }
    }
    REQUIRE(f.game.remaining(digit) == 0);
    REQUIRE(f.game.lockedDigit() != digit);
    REQUIRE(f.game.remaining(f.game.lockedDigit()) > 0);
}

TEST_CASE("noting a cell toggles the picked digit without notes mode", "[game][input]") {
    Fixture f;
    REQUIRE_FALSE(f.game.noteCell(kCell));  // no digit picked
    f.game.toggleDigitLock();
    REQUIRE(f.game.pressDigit(4));
    REQUIRE(f.game.noteCell(kCell));
    REQUIRE(f.game.game()->notes[kCell] == digitMask(4));
    REQUIRE(f.game.valueAt(kCell) == 0);
    REQUIRE(f.game.noteCell(kCell));
    REQUIRE(f.game.game()->notes[kCell] == 0);
    REQUIRE_FALSE(f.game.noteCell(kClue));
}

TEST_CASE("undo and redo keep erase restoring the right notes after a digit was replaced", "[game][undo]") {
    Fixture f;
    f.game.fillCandidates();
    const auto filled = f.state().notes;
    const CandidateMask options = candidates(f.game.currentBoard(), kCell);
    std::vector<int> digits;
    for (int digit = 1; digit <= 9; ++digit) {
        if ((options & digitMask(digit)) != 0) {
            digits.push_back(digit);
        }
    }
    REQUIRE(digits.size() >= 2);
    const int first = digits[0];
    const int second = digits[1];

    f.game.enterValue(kCell, first);
    f.game.enterValue(kCell, second);  // replaces the first digit
    f.game.undo();                     // the first digit is back
    REQUIRE(f.game.eraseCell(kCell));

    auto expected = filled;
    expected[kCell] = 0;  // an erased cell keeps no notes
    auto actual = f.state().notes;
    actual[kCell] = 0;
    CHECK(actual == expected);

    // Replace again, undo, redo: erasing restores what the second digit had removed.
    f.game.undo();  // the erase
    f.game.enterValue(kCell, second);
    f.game.undo();
    f.game.redo();
    CHECK(f.game.valueAt(kCell) == second);
    REQUIRE(f.game.eraseCell(kCell));
    actual = f.state().notes;
    actual[kCell] = 0;
    CHECK(actual == expected);
}
