#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <string_view>

#include "sudoku/DifficultyEvaluator.h"
#include "sudoku/SudokuBoard.h"

namespace sudoku {

struct GeneratorOptions {
    std::uint64_t seed = 1;
    // Generation stops trying after this many attempts or this much time, whichever comes first, and
    // returns a bundled fallback puzzle instead. With a fixed seed the result is reproducible as long as
    // the attempt limit (not the time limit) is what ends the search. Typical cost per attempt is a few
    // milliseconds; Master puzzles need about 230 attempts on average (see the README's calibration notes).
    int maxAttempts = 3000;
    std::chrono::milliseconds timeBudget{ 10000 };
};

// A puzzle together with its verified solution and difficulty. A GeneratedPuzzle is only ever produced
// after the puzzle was checked to have exactly one solution, equal to `solution`.
struct GeneratedPuzzle {
    Board puzzle;
    Board solution;
    DifficultyResult difficulty;
    bool usedFallback = false;
};

// A random completed valid grid: randomized diagonal boxes completed by backtracking, then shuffled with
// validity-preserving digit, row-within-band, band, column-within-stack and stack permutations.
Board generateSolvedGrid(std::mt19937_64& rng);

// Generates a puzzle of the requested difficulty. Returns nullopt only if `cancel` becomes true; otherwise it
// always returns a verified puzzle whose difficulty level equals `target` (a bundled fallback if the budget
// ran out). Safe to call from a worker thread: it touches no shared state, and `cancel` is polled between
// units of work (at most a few milliseconds apart).
std::optional<GeneratedPuzzle> generatePuzzle(Difficulty target, const GeneratorOptions& options = {},
                                              const std::atomic<bool>* cancel = nullptr);

// The bundled, pre-verified puzzles (81-character strings) used when generation falls short.
std::span<const std::string_view> fallbackPuzzles(Difficulty difficulty);

}  // namespace sudoku
