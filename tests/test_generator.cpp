#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <set>
#include <string>
#include <thread>

#include "sudoku/DifficultyEvaluator.h"
#include "sudoku/PuzzleGenerator.h"
#include "sudoku/SudokuBoard.h"
#include "sudoku/SudokuSolver.h"

using namespace sudoku;
using namespace std::chrono_literals;

namespace {

// The properties every returned puzzle must have, however it was produced.
void requireVerified(const GeneratedPuzzle& g, Difficulty target) {
    REQUIRE_FALSE(hasConflicts(g.puzzle));
    REQUIRE(isSolved(g.solution));
    REQUIRE(solveUnique(g.puzzle).has_value());
    REQUIRE(solve(g.puzzle) == g.solution);
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (!g.puzzle.isEmpty(cell)) {
            REQUIRE(g.puzzle.at(cell) == g.solution.at(cell));
        }
    }
    REQUIRE(g.difficulty == evaluateDifficulty(g.puzzle));
    REQUIRE(g.difficulty.solved);
    REQUIRE(g.difficulty.level == target);
}

GeneratorOptions quickOptions(std::uint64_t seed, int attempts) {
    GeneratorOptions options;
    options.seed = seed;
    options.maxAttempts = attempts;
    options.timeBudget = 60s;  // keep the attempt limit, not the clock, in charge so tests are reproducible
    return options;
}

}  // namespace

TEST_CASE("generated solved grids are valid and varied", "[generator]") {
    std::set<std::string> grids;
    for (std::uint64_t seed = 1; seed <= 50; ++seed) {
        std::mt19937_64 rng(seed);
        const Board grid = generateSolvedGrid(rng);
        REQUIRE(isSolved(grid));
        grids.insert(grid.toString());
    }
    REQUIRE(grids.size() == 50);
}

TEST_CASE("puzzles are generated for every difficulty", "[generator]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto target = static_cast<Difficulty>(d);
        INFO("difficulty: " << difficultyName(target));
        for (std::uint64_t seed = 1; seed <= 3; ++seed) {
            // Master needs hundreds of attempts on average; a small cap keeps the test fast and lets a
            // fallback stand in, which must satisfy exactly the same guarantees.
            const int attempts = target == Difficulty::Master ? 40 : 3000;
            const auto result = generatePuzzle(target, quickOptions(seed, attempts));
            REQUIRE(result.has_value());
            requireVerified(*result, target);
        }
    }
}

TEST_CASE("generation by search (not fallback) works for the lower levels", "[generator]") {
    for (const Difficulty target : { Difficulty::Easy, Difficulty::Medium, Difficulty::Hard }) {
        const auto result = generatePuzzle(target, quickOptions(7, 3000));
        REQUIRE(result.has_value());
        REQUIRE_FALSE(result->usedFallback);
        requireVerified(*result, target);
    }
}

TEST_CASE("a fixed seed reproduces the same puzzle", "[generator]") {
    const auto a = generatePuzzle(Difficulty::Medium, quickOptions(42, 3000));
    const auto b = generatePuzzle(Difficulty::Medium, quickOptions(42, 3000));
    const auto c = generatePuzzle(Difficulty::Medium, quickOptions(43, 3000));
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    REQUIRE(c.has_value());
    REQUIRE(a->puzzle == b->puzzle);
    REQUIRE(a->solution == b->solution);
    REQUIRE(a->puzzle != c->puzzle);
}

TEST_CASE("bundled fallback puzzles are verified", "[generator]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto target = static_cast<Difficulty>(d);
        const auto fallbacks = fallbackPuzzles(target);
        REQUIRE_FALSE(fallbacks.empty());
        for (const std::string_view text : fallbacks) {
            const auto puzzle = Board::fromString(text);
            REQUIRE(puzzle.has_value());
            const auto solution = solve(*puzzle);
            REQUIRE(solution.has_value());
            requireVerified({ *puzzle, *solution, evaluateDifficulty(*puzzle), true }, target);
        }
    }
}

TEST_CASE("exhausting the budget returns a verified fallback", "[generator]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto target = static_cast<Difficulty>(d);
        SECTION("no attempts allowed") {
            const auto result = generatePuzzle(target, quickOptions(1, 0));
            REQUIRE(result.has_value());
            REQUIRE(result->usedFallback);
            requireVerified(*result, target);
        }
        SECTION("no time allowed") {
            GeneratorOptions options = quickOptions(1, 3000);
            options.timeBudget = 0ms;
            const auto result = generatePuzzle(target, options);
            REQUIRE(result.has_value());
            REQUIRE(result->usedFallback);
            requireVerified(*result, target);
        }
    }
}

TEST_CASE("generation can be cancelled", "[generator]") {
    SECTION("before it starts") {
        std::atomic<bool> cancel{ true };
        for (int d = 0; d < kDifficultyCount; ++d) {
            REQUIRE_FALSE(
                generatePuzzle(static_cast<Difficulty>(d), quickOptions(1, 3000), &cancel).has_value());
        }
    }
    SECTION("while running") {
        // An effectively unlimited Master search; the flag is the only thing that stops it. The search
        // may legitimately succeed first, so accept either outcome but require it to return promptly.
        std::atomic<bool> cancel{ false };
        std::thread canceller([&cancel] {
            std::this_thread::sleep_for(30ms);
            cancel = true;
        });
        const auto start = std::chrono::steady_clock::now();
        const auto result = generatePuzzle(Difficulty::Master, quickOptions(5, 1'000'000), &cancel);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        canceller.join();

        REQUIRE(elapsed < 5s);
        if (result) {
            REQUIRE_FALSE(result->usedFallback);
            requireVerified(*result, Difficulty::Master);
        }
    }
}
