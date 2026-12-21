#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

#include "sudoku/DifficultyEvaluator.h"
#include "sudoku/SudokuBoard.h"

namespace sudoku {

enum class GameStatus { Active, Paused, Completed, Failed };

// Everything that defines the game in progress, with no rendering details. Original clues live only in
// `puzzle`; `playerValues` holds only what the player entered, so clues cannot be overwritten by accident.
// The undo/redo history, the running clock and the notes-mode toggle are controller state, not game state.
struct GameState {
    Board puzzle;    // original clues, 0 = empty
    Board solution;  // the verified unique solution
    Difficulty difficulty = Difficulty::Easy;

    std::array<std::uint8_t, kCellCount> playerValues{};  // 0 = nothing entered
    std::array<CandidateMask, kCellCount> notes{};        // pencil marks; only ever set on empty cells

    std::optional<int> selected;  // selected cell, or none

    // Active time accumulated up to the last time the clock stopped. The controller adds the time of the
    // current running stretch, measured on a monotonic clock, to report the live value.
    std::chrono::steady_clock::duration elapsed{};

    int mistakes = 0;
    int hints = 0;
    // For each cell, the wrong digits already counted as mistakes (same mask layout as notes). This is what
    // keeps a repeated or re-entered wrong value from being counted twice.
    std::array<CandidateMask, kCellCount> countedMistakes{};

    GameStatus status = GameStatus::Active;
};

}  // namespace sudoku
