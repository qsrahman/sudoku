#pragma once

// Shared by the test_game_*.cpp files: a controller with a fake clock on a known puzzle.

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
