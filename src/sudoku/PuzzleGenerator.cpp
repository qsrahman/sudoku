#include "sudoku/PuzzleGenerator.h"

#include <algorithm>
#include <array>
#include <numeric>

#include "sudoku/SudokuSolver.h"

namespace sudoku {

namespace {

// Bundled puzzles, produced by this generator and re-verified (unique solution, difficulty level) by the
// test suite. Used only when generation runs out of attempts or time.
constexpr std::array<std::string_view, 3> kEasyFallbacks{
    "908700400417098300052401008723560040000000070809000032094010000000045003005007000",
    "090630205100090000620000007408003000060049702930175000000326081319008604200904573",
    "006501703020000060530097100089040500102050000070169200900038001050010370013475820",
};
constexpr std::array<std::string_view, 3> kMediumFallbacks{
    "908700400407098300052001008723560040000000070809000032090010000000045003005000000",
    "480009050060008100700102060058010007120807503070000600610930800200780000040001306",
    "590320406000046000000900300080610000007502001003870069009065700000280004200000190",
};
constexpr std::array<std::string_view, 3> kHardFallbacks{
    "706050400000140000000900070805700900207000503000000006600470000073000291000001000",
    "024090000008000540103000800000560002000300000906000001030026010200010007700050200",
    "006000000003160090540090080309000070000000000004980032000000008900042007050670100",
};
constexpr std::array<std::string_view, 3> kExpertFallbacks{
    "900000008100004600008060010000700000000002000580400230050200087300050000000600405",
    "040000206206008009000009400003050060650700800700000000401000520900000040000802900",
    "140006000000008190000700000300020060007300000260000430700000020530009807000000905",
};
constexpr std::array<std::string_view, 3> kMasterFallbacks{
    "600000150400001608009080004370000000000406300000870090096000013803050000000007000",
    "050800009000004000001520003536001700040000600000053800005700006704300010300000000",
    "000026740008000000500009000003070010000018007000000000010000000000040025060201089",
};

std::size_t sz(int value) {
    return static_cast<std::size_t>(value);
}

// For each band, a random order of its three lines (bands/stacks) and of the lines inside each band.
std::array<int, kBoardSize> randomLineMap(std::mt19937_64& rng) {
    std::array<int, kBoxSize> bands{ 0, 1, 2 };
    std::shuffle(bands.begin(), bands.end(), rng);
    std::array<int, kBoardSize> map{};
    for (int band = 0; band < kBoxSize; ++band) {
        std::array<int, kBoxSize> inner{ 0, 1, 2 };
        std::shuffle(inner.begin(), inner.end(), rng);
        for (int i = 0; i < kBoxSize; ++i) {
            map[sz(band * kBoxSize + i)] = bands[sz(band)] * kBoxSize + inner[sz(i)];
        }
    }
    return map;
}

// Relabels digits and reorders rows/columns in ways that keep a grid valid.
Board permuteGrid(const Board& grid, std::mt19937_64& rng) {
    std::array<int, kBoardSize> digits{};
    std::iota(digits.begin(), digits.end(), 1);
    std::shuffle(digits.begin(), digits.end(), rng);
    const auto rowMap = randomLineMap(rng);
    const auto colMap = randomLineMap(rng);

    Board permuted;
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const int old = grid.at(cellIndex(rowMap[sz(row)], colMap[sz(col)]));
            permuted.set(cellIndex(row, col), digits[sz(old - 1)]);
        }
    }
    return permuted;
}

// Clue removal stops once the puzzle is down to a random clue count in this range, so easier levels keep a
// fuller board. Difficulty itself is decided by the techniques required, not by clue count; {0, 0} means
// "remove every clue that can go".
struct ClueRange {
    int lowest;
    int highest;
};

ClueRange clueRangeFor(Difficulty target) {
    switch (target) {
        case Difficulty::Easy: return { 34, 40 };
        case Difficulty::Medium: return { 30, 36 };
        case Difficulty::Hard: return { 26, 32 };
        case Difficulty::Expert: return { 0, 0 };
        case Difficulty::Master: return { 0, 0 };
    }
    return { 0, 0 };
}

bool isCancelled(const std::atomic<bool>* cancel) {
    return cancel != nullptr && cancel->load(std::memory_order_relaxed);
}

enum class AttemptStatus { Success, Failed, Cancelled };

// One generation attempt: start from a random solution and remove clues in random order, keeping a removal
// only if the puzzle can still be solved by logical techniques no harder than the target's. Solving by
// sound deductions implies the solution is unique; the result is re-verified with the solver at the end.
AttemptStatus attemptGeneration(Difficulty target, std::mt19937_64& rng, const std::atomic<bool>* cancel,
                                GeneratedPuzzle& out) {
    const Board solution = generateSolvedGrid(rng);
    const Technique limit = hardestTechniqueFor(target);

    std::array<int, kCellCount> order{};
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), rng);

    const ClueRange range = clueRangeFor(target);
    const int stopAt =
        range.lowest + static_cast<int>(rng() % static_cast<std::uint64_t>(range.highest - range.lowest + 1));

    Board puzzle = solution;
    int clues = kCellCount;
    for (const int cell : order) {
        if (isCancelled(cancel)) {
            return AttemptStatus::Cancelled;
        }
        if (clues <= stopAt) {
            break;
        }
        const int value = puzzle.at(cell);
        puzzle.set(cell, 0);
        if (evaluateDifficulty(puzzle, limit).solved) {
            --clues;
        } else {
            puzzle.set(cell, value);
        }
    }

    const DifficultyResult difficulty = evaluateDifficulty(puzzle, limit);
    if (!difficulty.solved || difficulty.level != target) {
        return AttemptStatus::Failed;
    }
    if (!hasUniqueSolution(puzzle) || solve(puzzle) != solution) {
        return AttemptStatus::Failed;  // would indicate a technique bug; never hand out such a puzzle
    }
    out = GeneratedPuzzle{ puzzle, solution, difficulty, false };
    return AttemptStatus::Success;
}

std::optional<GeneratedPuzzle> makeFallback(Difficulty target, std::mt19937_64& rng) {
    const auto fallbacks = fallbackPuzzles(target);
    if (fallbacks.empty()) {
        return std::nullopt;
    }
    const auto puzzle = Board::fromString(fallbacks[rng() % fallbacks.size()]);
    if (!puzzle) {
        return std::nullopt;
    }
    const auto solution = solve(*puzzle);
    const DifficultyResult difficulty = evaluateDifficulty(*puzzle);
    if (!solution || !hasUniqueSolution(*puzzle) || difficulty.level != target) {
        return std::nullopt;
    }
    return GeneratedPuzzle{ *puzzle, *solution, difficulty, true };
}

}  // namespace

Board generateSolvedGrid(std::mt19937_64& rng) {
    // Boxes 0, 4 and 8 share no row, column or box, so they can be filled independently with random
    // permutations; the rest of the grid is then completed by backtracking.
    Board seed;
    for (const int box : { 0, 4, 8 }) {
        std::array<int, kBoardSize> digits{};
        std::iota(digits.begin(), digits.end(), 1);
        std::shuffle(digits.begin(), digits.end(), rng);
        const int firstRow = (box / kBoxSize) * kBoxSize;
        const int firstCol = (box % kBoxSize) * kBoxSize;
        for (int i = 0; i < kBoardSize; ++i) {
            seed.set(cellIndex(firstRow + i / kBoxSize, firstCol + i % kBoxSize), digits[sz(i)]);
        }
    }
    return permuteGrid(solve(seed).value(), rng);
}

std::span<const std::string_view> fallbackPuzzles(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return kEasyFallbacks;
        case Difficulty::Medium: return kMediumFallbacks;
        case Difficulty::Hard: return kHardFallbacks;
        case Difficulty::Expert: return kExpertFallbacks;
        case Difficulty::Master: return kMasterFallbacks;
    }
    return {};
}

std::optional<GeneratedPuzzle> generatePuzzle(Difficulty target, const GeneratorOptions& options,
                                              const std::atomic<bool>* cancel) {
    std::mt19937_64 rng(options.seed);
    const auto deadline = std::chrono::steady_clock::now() + options.timeBudget;

    for (int attempt = 0; attempt < options.maxAttempts; ++attempt) {
        if (isCancelled(cancel)) {
            return std::nullopt;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            break;
        }
        GeneratedPuzzle result;
        switch (attemptGeneration(target, rng, cancel, result)) {
            case AttemptStatus::Success: return result;
            case AttemptStatus::Cancelled: return std::nullopt;
            case AttemptStatus::Failed: break;
        }
    }
    if (isCancelled(cancel)) {
        return std::nullopt;
    }
    return makeFallback(target, rng);
}

}  // namespace sudoku
