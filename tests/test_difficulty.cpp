#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <initializer_list>
#include <numeric>
#include <random>
#include <string>
#include <vector>

#include "sudoku/DifficultyEvaluator.h"
#include "sudoku/PuzzleGenerator.h"
#include "sudoku/SudokuBoard.h"
#include "sudoku/SudokuSolver.h"

using namespace sudoku;

namespace {

constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";

Board parse(std::string_view text) {
    auto board = Board::fromString(text);
    REQUIRE(board.has_value());
    return *board;
}

CandidateMask maskOf(std::initializer_list<int> digits) {
    CandidateMask mask = 0;
    for (const int digit : digits) {
        mask = static_cast<CandidateMask>(mask | digitMask(digit));
    }
    return mask;
}

// Builds a grid where only the listed cells are empty and have candidates; every other cell has none.
void setCands(CandidateGrid& grid, int cell, std::initializer_list<int> digits) {
    grid.cands[static_cast<std::size_t>(cell)] = maskOf(digits);
}

using Eliminations = std::vector<Elimination>;

}  // namespace

TEST_CASE("naked single places the only candidate", "[technique]") {
    CandidateGrid grid;
    setCands(grid, cellIndex(1, 2), { 7 });
    setCands(grid, cellIndex(1, 5), { 7, 8 });  // a peer: loses 7 once the 7 is placed
    setCands(grid, cellIndex(5, 5), { 7, 8 });  // not a peer of R2C3

    const auto d = findDeduction(grid, Technique::NakedSingle);
    REQUIRE(d.has_value());
    REQUIRE(d->technique == Technique::NakedSingle);
    REQUIRE(d->placeCell == cellIndex(1, 2));
    REQUIRE(d->placeDigit == 7);
    REQUIRE(d->eliminations.empty());

    grid.apply(*d);
    REQUIRE(grid.values[static_cast<std::size_t>(cellIndex(1, 2))] == 7);
    REQUIRE(grid.cands[static_cast<std::size_t>(cellIndex(1, 2))] == 0);
    REQUIRE(grid.cands[static_cast<std::size_t>(cellIndex(1, 5))] == maskOf({ 8 }));
    REQUIRE(grid.cands[static_cast<std::size_t>(cellIndex(5, 5))] == maskOf({ 7, 8 }));

    // The placement leaves R2C6 with a single candidate, which is the next naked single.
    const auto next = findDeduction(grid, Technique::NakedSingle);
    REQUIRE(next.has_value());
    REQUIRE(next->placeCell == cellIndex(1, 5));
    REQUIRE(next->placeDigit == 8);
}

TEST_CASE("hidden single finds the only cell for a digit in a unit", "[technique]") {
    CandidateGrid grid;
    for (int col = 0; col < kBoardSize; ++col) {
        setCands(grid, col, { 6, 7 });
    }
    setCands(grid, 3, { 5, 6 });  // the only cell in row 1 that can hold a 5

    REQUIRE_FALSE(findDeduction(grid, Technique::NakedSingle).has_value());
    const auto d = findDeduction(grid, Technique::HiddenSingle);
    REQUIRE(d.has_value());
    REQUIRE(d->unit == 0);
    REQUIRE(d->placeCell == 3);
    REQUIRE(d->placeDigit == 5);
}

TEST_CASE("pointing pair removes a digit from the rest of the line", "[technique]") {
    CandidateGrid grid;
    SECTION("row") {
        setCands(grid, 0, { 4, 5 });
        setCands(grid, 1, { 4, 6 });
        setCands(grid, 5, { 4, 7 });
        setCands(grid, 8, { 4, 9 });
        const auto d = findDeduction(grid, Technique::Pointing);
        REQUIRE(d.has_value());
        REQUIRE(d->unit == 18);
        REQUIRE(d->cells == std::vector<int>{ 0, 1 });
        REQUIRE(d->digits == maskOf({ 4 }));
        REQUIRE(d->eliminations == Eliminations{ { 5, maskOf({ 4 }) }, { 8, maskOf({ 4 }) } });
    }
    SECTION("column") {
        setCands(grid, cellIndex(0, 0), { 4, 5 });
        setCands(grid, cellIndex(1, 0), { 4, 6 });
        setCands(grid, cellIndex(4, 0), { 4, 7 });
        setCands(grid, cellIndex(8, 0), { 4, 9 });
        const auto d = findDeduction(grid, Technique::Pointing);
        REQUIRE(d.has_value());
        REQUIRE(d->eliminations == Eliminations{ { cellIndex(4, 0), maskOf({ 4 }) },
                                                 { cellIndex(8, 0), maskOf({ 4 }) } });
    }
    SECTION("no deduction when the digit is not repeated outside the box") {
        setCands(grid, 0, { 4, 5 });
        setCands(grid, 1, { 4, 6 });
        REQUIRE_FALSE(findDeduction(grid, Technique::Pointing).has_value());
    }
}

TEST_CASE("box-line reduction removes a digit from the rest of the box", "[technique]") {
    CandidateGrid grid;
    setCands(grid, 0, { 3, 5 });
    setCands(grid, 2, { 3, 6 });                  // row 1: the 3s are only in box 1
    setCands(grid, cellIndex(1, 1), { 3, 8 });    // same box, other rows: must lose the 3
    setCands(grid, cellIndex(2, 2), { 3, 9 });

    const auto d = findDeduction(grid, Technique::BoxLineReduction);
    REQUIRE(d.has_value());
    REQUIRE(d->unit == 0);
    REQUIRE(d->cells == std::vector<int>{ 0, 2 });
    REQUIRE(d->eliminations == Eliminations{ { cellIndex(1, 1), maskOf({ 3 }) },
                                             { cellIndex(2, 2), maskOf({ 3 }) } });
}

TEST_CASE("naked pair removes its digits from the rest of the unit", "[technique]") {
    CandidateGrid grid;
    setCands(grid, 0, { 1, 2 });
    setCands(grid, 1, { 1, 2 });
    setCands(grid, 2, { 1, 3 });
    setCands(grid, 3, { 2, 4 });
    setCands(grid, 4, { 5, 6 });

    const auto d = findDeduction(grid, Technique::NakedPair);
    REQUIRE(d.has_value());
    REQUIRE(d->unit == 0);
    REQUIRE(d->cells == std::vector<int>{ 0, 1 });
    REQUIRE(d->digits == maskOf({ 1, 2 }));
    REQUIRE(d->eliminations == Eliminations{ { 2, maskOf({ 1 }) }, { 3, maskOf({ 2 }) } });

    grid.apply(*d);
    REQUIRE(grid.cands[2] == maskOf({ 3 }));
    REQUIRE(grid.cands[3] == maskOf({ 4 }));
    REQUIRE(grid.cands[0] == maskOf({ 1, 2 }));
}

TEST_CASE("hidden pair strips other candidates from its two cells", "[technique]") {
    CandidateGrid grid;
    setCands(grid, 0, { 1, 2, 5 });
    setCands(grid, 1, { 1, 2, 6 });
    for (int col = 2; col < kBoardSize; ++col) {
        setCands(grid, col, { 5, 6, 7, 8, 9 });
    }

    const auto d = findDeduction(grid, Technique::HiddenPair);
    REQUIRE(d.has_value());
    REQUIRE(d->unit == 0);
    REQUIRE(d->cells == std::vector<int>{ 0, 1 });
    REQUIRE(d->digits == maskOf({ 1, 2 }));
    REQUIRE(d->eliminations == Eliminations{ { 0, maskOf({ 5 }) }, { 1, maskOf({ 6 }) } });
}

TEST_CASE("naked triple removes its digits from the rest of the unit", "[technique]") {
    CandidateGrid grid;
    setCands(grid, 0, { 1, 2 });
    setCands(grid, 1, { 2, 3 });
    setCands(grid, 2, { 1, 3 });
    setCands(grid, 3, { 1, 4 });
    setCands(grid, 4, { 3, 5, 6 });

    const auto d = findDeduction(grid, Technique::NakedTriple);
    REQUIRE(d.has_value());
    REQUIRE(d->unit == 0);
    REQUIRE(d->cells == std::vector<int>{ 0, 1, 2 });
    REQUIRE(d->digits == maskOf({ 1, 2, 3 }));
    REQUIRE(d->eliminations == Eliminations{ { 3, maskOf({ 1 }) }, { 4, maskOf({ 3 }) } });
}

TEST_CASE("X-Wing removes the digit from the cover lines", "[technique]") {
    CandidateGrid grid;
    SECTION("row based") {
        for (const int row : { 1, 5 }) {
            for (const int col : { 2, 6 }) {
                setCands(grid, cellIndex(row, col), { 7, 8 });
            }
        }
        setCands(grid, cellIndex(3, 2), { 7, 9 });
        setCands(grid, cellIndex(7, 6), { 7, 9 });
        setCands(grid, cellIndex(3, 4), { 7, 9 });  // not in a cover column: untouched

        const auto d = findDeduction(grid, Technique::XWing);
        REQUIRE(d.has_value());
        REQUIRE(d->unit == 1);
        REQUIRE(d->cells == std::vector<int>{ cellIndex(1, 2), cellIndex(1, 6), cellIndex(5, 2),
                                              cellIndex(5, 6) });
        REQUIRE(d->eliminations == Eliminations{ { cellIndex(3, 2), maskOf({ 7 }) },
                                                 { cellIndex(7, 6), maskOf({ 7 }) } });
    }
    SECTION("column based") {
        for (const int col : { 1, 5 }) {
            for (const int row : { 2, 6 }) {
                setCands(grid, cellIndex(row, col), { 7, 8 });
            }
        }
        setCands(grid, cellIndex(2, 7), { 7, 9 });
        setCands(grid, cellIndex(6, 0), { 7, 9 });

        const auto d = findDeduction(grid, Technique::XWing);
        REQUIRE(d.has_value());
        REQUIRE(d->unit == 10);
        REQUIRE(d->cells == std::vector<int>{ cellIndex(2, 1), cellIndex(2, 5), cellIndex(6, 1),
                                              cellIndex(6, 5) });
        REQUIRE(d->eliminations == Eliminations{ { cellIndex(2, 7), maskOf({ 7 }) },
                                                 { cellIndex(6, 0), maskOf({ 7 }) } });
    }
    SECTION("no deduction without anything to remove") {
        for (const int row : { 1, 5 }) {
            for (const int col : { 2, 6 }) {
                setCands(grid, cellIndex(row, col), { 7, 8 });
            }
        }
        REQUIRE_FALSE(findDeduction(grid, Technique::XWing).has_value());
    }
}

TEST_CASE("deduction explanations are deterministic text", "[technique]") {
    CandidateGrid single;
    setCands(single, cellIndex(1, 2), { 7 });
    REQUIRE(describe(*findDeduction(single, Technique::NakedSingle)) ==
            "R2C3 can only be 7: every other digit already appears in its row, column or box.");

    CandidateGrid hidden;
    for (int col = 0; col < kBoardSize; ++col) {
        setCands(hidden, col, { 6, 7 });
    }
    setCands(hidden, 3, { 5, 6 });
    REQUIRE(describe(*findDeduction(hidden, Technique::HiddenSingle)) ==
            "In row 1, 5 can only go in R1C4.");

    CandidateGrid xwing;
    for (const int row : { 1, 5 }) {
        for (const int col : { 2, 6 }) {
            setCands(xwing, cellIndex(row, col), { 7, 8 });
        }
    }
    setCands(xwing, cellIndex(3, 2), { 7, 9 });
    REQUIRE(describe(*findDeduction(xwing, Technique::XWing)) ==
            "7 appears in only two places in each of rows 2 and 6, both times in columns 3 and 7 "
            "(X-Wing), so it can be removed from the other cells of columns 3 and 7.");

    CandidateGrid pair;
    setCands(pair, 0, { 1, 2 });
    setCands(pair, 1, { 1, 2 });
    setCands(pair, 2, { 1, 3 });
    REQUIRE(describe(*findDeduction(pair, Technique::NakedPair)) ==
            "R1C1 and R1C2 can only hold 1 and 2 (naked pair in row 1), so 1 and 2 can be removed "
            "from the other cells of that unit.");
}

TEST_CASE("difficulty bands and techniques are consistent", "[difficulty]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto level = static_cast<Difficulty>(d);
        REQUIRE(difficultyOf(hardestTechniqueFor(level)) == level);
    }
    for (int t = 0; t < kTechniqueCount; ++t) {
        const auto technique = static_cast<Technique>(t);
        REQUIRE(hardestTechniqueFor(difficultyOf(technique)) >= technique);
        REQUIRE(techniqueWeight(technique) > 0);
        REQUIRE_FALSE(techniqueName(technique).empty());
    }
}

TEST_CASE("evaluating boards", "[difficulty]") {
    SECTION("a completed board needs no steps") {
        const DifficultyResult r = evaluateDifficulty(parse(kSolved));
        REQUIRE(r.solved);
        REQUIRE(r.steps == 0);
        REQUIRE(r.level == Difficulty::Easy);
    }
    SECTION("a singles-only puzzle places one digit per step") {
        const Board puzzle = parse(kPuzzle);
        const DifficultyResult r = evaluateDifficulty(puzzle);
        REQUIRE(r.solved);
        REQUIRE(r.hardest <= Technique::HiddenSingle);
        const auto empties = std::count(puzzle.cells().begin(), puzzle.cells().end(), 0);
        REQUIRE(r.steps == empties);
    }
    SECTION("score and steps add up from the technique counts") {
        const DifficultyResult r = evaluateDifficulty(parse(fallbackPuzzles(Difficulty::Master)[0]));
        REQUIRE(r.solved);
        int steps = 0;
        int score = 0;
        for (int t = 0; t < kTechniqueCount; ++t) {
            const int count = r.techniqueCounts[static_cast<std::size_t>(t)];
            steps += count;
            score += count * techniqueWeight(static_cast<Technique>(t));
        }
        REQUIRE(r.steps == steps);
        REQUIRE(r.score == score);
        REQUIRE(r.evaluatorVersion == kEvaluatorVersion);
    }
    SECTION("evaluation is deterministic") {
        const Board puzzle = parse(fallbackPuzzles(Difficulty::Expert)[1]);
        REQUIRE(evaluateDifficulty(puzzle) == evaluateDifficulty(puzzle));
    }
    SECTION("a board with a conflict is never solved") {
        Board board = parse(kPuzzle);
        board.set(1, 5);
        const DifficultyResult r = evaluateDifficulty(board);
        REQUIRE_FALSE(r.solved);
        REQUIRE_FALSE(r.level.has_value());
    }
    SECTION("an empty board is not solved by logic") {
        REQUIRE_FALSE(evaluateDifficulty(Board{}).solved);
    }
    SECTION("the technique limit stops evaluation") {
        const Board hard = parse(fallbackPuzzles(Difficulty::Hard)[0]);
        REQUIRE_FALSE(evaluateDifficulty(hard, Technique::NakedSingle).solved);
        REQUIRE_FALSE(evaluateDifficulty(hard, Technique::HiddenSingle).solved);
        const DifficultyResult full = evaluateDifficulty(hard);
        REQUIRE(full.solved);
        REQUIRE(full.level == Difficulty::Hard);
        REQUIRE(evaluateDifficulty(hard, hardestTechniqueFor(Difficulty::Hard)) == full);
    }
}

// Every deduction the evaluator produces must agree with the puzzle's real solution: placements are the
// right digit and no elimination removes a cell's solution digit. This is what makes hints trustworthy.
TEST_CASE("every deduction is consistent with the unique solution", "[difficulty][soundness]") {
    std::vector<Board> puzzles;
    for (int d = 0; d < kDifficultyCount; ++d) {
        for (const std::string_view text : fallbackPuzzles(static_cast<Difficulty>(d))) {
            puzzles.push_back(parse(text));
        }
    }
    // Minimal puzzles (as many clues removed as logic allows) exercise the harder techniques the most.
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        std::mt19937_64 rng(seed);
        const Board solution = generateSolvedGrid(rng);
        Board puzzle = solution;
        std::vector<int> order(kCellCount);
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), rng);
        for (const int cell : order) {
            const int value = puzzle.at(cell);
            puzzle.set(cell, 0);
            if (!evaluateDifficulty(puzzle).solved) {
                puzzle.set(cell, value);
            }
        }
        puzzles.push_back(puzzle);
    }

    std::array<bool, kTechniqueCount> seen{};
    for (const Board& puzzle : puzzles) {
        const auto solution = solve(puzzle);
        REQUIRE(solution.has_value());
        REQUIRE(hasUniqueSolution(puzzle));

        CandidateGrid grid = CandidateGrid::fromBoard(puzzle);
        while (!grid.solved()) {
            const auto d = findNextDeduction(grid);
            REQUIRE(d.has_value());
            seen[static_cast<std::size_t>(static_cast<int>(d->technique))] = true;
            if (d->placeCell >= 0) {
                REQUIRE(d->placeDigit == solution->at(d->placeCell));
            }
            for (const Elimination& e : d->eliminations) {
                REQUIRE((e.digits & digitMask(solution->at(e.cell))) == 0);
                REQUIRE((grid.cands[static_cast<std::size_t>(e.cell)] & e.digits) == e.digits);
            }
            grid.apply(*d);
        }
        for (int cell = 0; cell < kCellCount; ++cell) {
            REQUIRE(grid.values[static_cast<std::size_t>(cell)] == solution->at(cell));
        }
    }
    // The sample must actually have exercised every technique, or the test proves little.
    for (int t = 0; t < kTechniqueCount; ++t) {
        INFO("technique not exercised: " << techniqueName(static_cast<Technique>(t)));
        REQUIRE(seen[static_cast<std::size_t>(t)]);
    }
}

TEST_CASE("nextDeduction gives a hint for the board as it stands", "[difficulty]") {
    const Board puzzle = parse(kPuzzle);
    const auto d = nextDeduction(puzzle);
    REQUIRE(d.has_value());
    REQUIRE(d->placeCell >= 0);
    REQUIRE(d->placeDigit == parse(kSolved).at(d->placeCell));
    REQUIRE_FALSE(describe(*d).empty());

    REQUIRE_FALSE(nextDeduction(parse(kSolved)).has_value());  // nothing left to deduce
    Board conflict = puzzle;
    conflict.set(1, 5);
    REQUIRE_FALSE(nextDeduction(conflict).has_value());
}
