#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "game/BoardView.h"
#include "sudoku/PuzzleGenerator.h"
#include "sudoku/SudokuSolver.h"
#include "support.h"

using namespace sudoku;

namespace {

constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr int kCell = 2;  // empty, solution 4

struct Fixture {
    FakeClock clock;
    GameController game{ clock.fn() };
    DisplayOptions options{ true, true };

    explicit Fixture(std::string_view puzzle = kPuzzle, std::string_view solution = kSolved) {
        REQUIRE(game.startGame(*Board::fromString(puzzle), *Board::fromString(solution), Difficulty::Medium));
    }
    BoardView view() const { return BoardView::of(game, options); }
};

}  // namespace

TEST_CASE("a view of no game is empty", "[boardview]") {
    GameController game;
    const BoardView view = BoardView::of(game, {});
    CHECK_FALSE(view.selected);
    CHECK(view.shaded.none());
    CHECK(view.conflicts.none());
}

TEST_CASE("with nothing highlighted the selected cell's peers are shaded", "[boardview]") {
    Fixture f;
    f.game.selectCell(kCell);
    const BoardView view = f.view();
    CHECK(view.selected == kCell);
    CHECK(view.focusDigit == 0);
    for (int cell = 0; cell < kCellCount; ++cell) {
        const auto& peers = peersOf(kCell);
        const bool peer = std::find(peers.begin(), peers.end(), cell) != peers.end();
        CHECK(view.shaded.test(sz(cell)) == peer);
    }
}

TEST_CASE("a highlighted digit shades the units of every cell holding it instead", "[boardview]") {
    Fixture f;
    f.game.selectCell(0);  // a clue holding 5
    const BoardView view = f.view();
    REQUIRE(view.focusDigit == 5);
    for (int cell = 0; cell < kCellCount; ++cell) {
        bool expected = false;
        for (int other = 0; other < kCellCount; ++other) {
            expected = expected || (other != cell && f.game.valueAt(other) == 5 &&
                                    (rowOf(other) == rowOf(cell) || colOf(other) == colOf(cell) ||
                                     boxOf(other) == boxOf(cell)));
        }
        CHECK(view.shaded.test(sz(cell)) == expected);
    }
}

TEST_CASE("conflicts and incorrect entries follow the display options", "[boardview]") {
    Fixture f;
    f.game.enterValue(kCell, 3);  // repeats the 3 in row 0 and is wrong (solution 4)
    SECTION("shown") {
        const BoardView view = f.view();
        CHECK(view.conflicts.test(sz(kCell)));
        CHECK(view.incorrect.test(sz(kCell)));
    }
    SECTION("hidden") {
        f.options = { false, false };
        const BoardView view = f.view();
        CHECK(view.conflicts.none());
        CHECK(view.incorrect.none());
    }
}

TEST_CASE("a shown placement hint marks its cell as a preview, not a conflict or an error", "[boardview][hint]") {
    Fixture f;
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    const Deduction hint = *f.game.activeHint();
    REQUIRE(hint.placeCell >= 0);
    f.game.enterValue(hint.placeCell, hint.placeDigit == 9 ? 8 : hint.placeDigit + 1);  // a wrong entry
    f.game.requestHint();  // the entry cleared the hint; show it again
    REQUIRE(f.game.activeHint());

    const BoardView view = f.view();
    CHECK(view.previewCell == f.game.activeHint()->placeCell);
    CHECK(view.previewDigit == f.game.activeHint()->placeDigit);
    CHECK(view.hintPattern.test(sz(view.previewCell)));
    CHECK_FALSE(view.conflicts.test(sz(view.previewCell)));
    CHECK_FALSE(view.incorrect.test(sz(view.previewCell)));
}

TEST_CASE("an elimination hint marks its pattern and the cells that lose candidates", "[boardview][hint]") {
    const auto puzzle = fallbackPuzzles(Difficulty::Hard).front();
    const Board board = *Board::fromString(puzzle);
    Fixture f(puzzle, solveUnique(board)->toString());
    for (int step = 0; step < 200; ++step) {
        REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
        if (!f.game.activeHint()->eliminations.empty()) {
            break;
        }
        f.game.requestHint();  // apply the single
    }
    const Deduction& hint = *f.game.activeHint();
    REQUIRE_FALSE(hint.eliminations.empty());

    const BoardView view = f.view();
    CHECK(view.previewCell == -1);
    for (const int cell : hint.cells) {
        CHECK(view.hintPattern.test(sz(cell)));
    }
    for (const Elimination& e : hint.eliminations) {
        CHECK(view.hintEliminated.test(sz(e.cell)));
    }
}
