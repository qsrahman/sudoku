#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>

#include "sudoku/SudokuBoard.h"
#include "sudoku/SudokuSolver.h"

using namespace sudoku;

namespace {

constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
// A hard puzzle with few givens; the test below checks that it has exactly one solution.
constexpr std::string_view kHardPuzzle =
    "800000000003600000070090200050007000000045700000100030001000068008500010090000400";

Board parse(std::string_view text) {
    auto board = Board::fromString(text);
    REQUIRE(board.has_value());
    return *board;
}

// True when `solution` is a complete valid grid that keeps every given digit of `puzzle`.
bool isValidSolutionOf(const Board& solution, const Board& puzzle) {
    if (!isSolved(solution)) {
        return false;
    }
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (!puzzle.isEmpty(cell) && puzzle.at(cell) != solution.at(cell)) {
            return false;
        }
    }
    return true;
}

// kSolved with every 1 and 2 removed. Swapping the roles of 1 and 2 gives a second valid grid, so this
// board always has at least two solutions.
Board twoDigitsRemoved() {
    Board board = parse(kSolved);
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (board.at(cell) == 1 || board.at(cell) == 2) {
            board.set(cell, 0);
        }
    }
    return board;
}

// Cells 0-7 of row 0 hold 1..8 and cell 17 (row 1, column 8) holds 9: no duplicates, yet cell 8 can take
// no digit (row forbids 1-8, column forbids 9).
Board unsatisfiable() {
    Board board;
    for (int col = 0; col < 8; ++col) {
        board.set(col, col + 1);
    }
    board.set(cellIndex(1, 8), 9);
    return board;
}

}  // namespace

TEST_CASE("known puzzles solve to valid solutions", "[solver]") {
    const Board puzzle = parse(kPuzzle);
    const auto solution = solve(puzzle);
    REQUIRE(solution.has_value());
    REQUIRE(isValidSolutionOf(*solution, puzzle));
    REQUIRE(solution->toString() == kSolved);

    const Board hard = parse(kHardPuzzle);
    const auto hardSolution = solve(hard);
    REQUIRE(hardSolution.has_value());
    REQUIRE(isValidSolutionOf(*hardSolution, hard));
    REQUIRE(solveUnique(hard).has_value());
}

TEST_CASE("an empty board is solvable", "[solver]") {
    const auto solution = solve(Board{});
    REQUIRE(solution.has_value());
    REQUIRE(isSolved(*solution));
}

TEST_CASE("solving is deterministic", "[solver]") {
    const Board board = twoDigitsRemoved();
    REQUIRE(solve(board) == solve(board));
}

TEST_CASE("solver does not modify its input", "[solver]") {
    const Board puzzle = parse(kPuzzle);
    const Board copy = puzzle;
    (void)solve(puzzle);
    (void)countSolutions(puzzle, 2);
    (void)solveUnique(puzzle);
    REQUIRE(puzzle == copy);

    const Board many = twoDigitsRemoved();
    const Board manyCopy = many;
    (void)countSolutions(many, 10);
    REQUIRE(many == manyCopy);
}

TEST_CASE("unsatisfiable boards have no solution", "[solver]") {
    const Board board = unsatisfiable();
    REQUIRE_FALSE(hasConflicts(board));
    REQUIRE_FALSE(solve(board).has_value());
    REQUIRE(countSolutions(board, 2) == 0);
    REQUIRE_FALSE(solveUnique(board).has_value());
}

TEST_CASE("boards with conflicts have no solution", "[solver]") {
    Board board = parse(kPuzzle);
    board.set(1, 5);  // a second 5 in row 0, but the rest of the puzzle is still fine
    REQUIRE(hasConflicts(board));
    REQUIRE_FALSE(solve(board).has_value());
    REQUIRE(countSolutions(board, 2) == 0);
}

TEST_CASE("completed boards", "[solver]") {
    SECTION("a valid completed board has exactly itself as solution") {
        const Board solved = parse(kSolved);
        REQUIRE(countSolutions(solved, 5) == 1);
        REQUIRE(solve(solved) == solved);
        REQUIRE(solveUnique(solved).has_value());
    }
    SECTION("an invalid completed board has none") {
        Board board = parse(kSolved);
        const int first = board.at(0);
        board.set(0, board.at(1));
        board.set(1, first);
        REQUIRE_FALSE(solve(board).has_value());
        REQUIRE(countSolutions(board, 2) == 0);
    }
    SECTION("any single removed cell is restored") {
        const Board solved = parse(kSolved);
        for (int cell = 0; cell < kCellCount; ++cell) {
            Board board = solved;
            board.set(cell, 0);
            REQUIRE(solveUnique(board).has_value());
            REQUIRE(solve(board) == solved);
        }
    }
}

TEST_CASE("solution counting reports zero, one and multiple", "[solver][counting]") {
    REQUIRE(countSolutions(unsatisfiable(), 10) == 0);
    REQUIRE(countSolutions(parse(kPuzzle), 10) == 1);
    REQUIRE(solveUnique(parse(kPuzzle)).has_value());

    const Board many = twoDigitsRemoved();
    REQUIRE(countSolutions(many, 2) == 2);
    REQUIRE_FALSE(solveUnique(many).has_value());
}

TEST_CASE("counting stops at the requested limit", "[solver][counting]") {
    // The empty board has about 6.7e21 solutions, so these return only because the search stops early.
    const Board empty;
    REQUIRE(countSolutions(empty, 0) == 0);
    REQUIRE(countSolutions(empty, 1) == 1);
    REQUIRE(countSolutions(empty, 2) == 2);
    REQUIRE(countSolutions(empty, 7) == 7);

    const Board many = twoDigitsRemoved();
    REQUIRE(countSolutions(many, 1) == 1);
    REQUIRE(countSolutions(many, 2) == 2);
}

TEST_CASE("solveUnique returns a solution only when there is exactly one", "[solver]") {
    const Board puzzle = parse(kPuzzle);
    REQUIRE(solveUnique(puzzle) == solve(puzzle));
    REQUIRE_FALSE(solveUnique(Board{}).has_value());  // many solutions
    Board conflicted = puzzle;
    conflicted.set(2, 5);  // a second 5 in row 1
    REQUIRE_FALSE(solveUnique(conflicted).has_value());
}
