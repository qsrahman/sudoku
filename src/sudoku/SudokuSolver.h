#pragma once

#include <cstddef>
#include <optional>

#include "sudoku/SudokuBoard.h"

namespace sudoku {

// Backtracking solver using constraint checking and the minimum-remaining-values heuristic (always branch
// on the empty cell with the fewest candidates). None of these functions modify the board passed in.
//
// A board that already contains a conflict (see hasConflicts) has no solutions. A conflict-free board that
// is already complete has exactly one solution: itself.

// Counts solutions, stopping as soon as `limit` have been found, so the result is min(actual, limit).
// A limit of 0 returns 0 without searching.
std::size_t countSolutions(const Board& board, std::size_t limit);

// Returns the first solution found, or nullopt if the board is invalid or unsatisfiable. For a puzzle with
// several solutions, which one is returned is deterministic but otherwise unspecified.
std::optional<Board> solve(const Board& board);

// The solution, only if the board has exactly one. The search stops after finding a second one.
std::optional<Board> solveUnique(const Board& board);

}  // namespace sudoku
