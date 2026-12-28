#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "sudoku/SudokuBoard.h"

namespace sudoku {

enum class Difficulty { Easy, Medium, Hard, Expert, Master };
inline constexpr int kDifficultyCount = 5;

std::string_view difficultyName(Difficulty difficulty);
// The inverse of difficultyName(); nullopt for any other text.
std::optional<Difficulty> difficultyFromName(std::string_view name);

// Logical techniques, ordered from simplest to hardest. The evaluator always applies the simplest
// applicable technique first, so "the hardest technique a puzzle needs" is well defined and deterministic.
enum class Technique {
    NakedSingle,
    HiddenSingle,
    Pointing,          // pointing pairs and triples (a box's candidates for a digit lie on one line)
    BoxLineReduction,  // a line's candidates for a digit lie in one box
    NakedPair,
    HiddenPair,
    NakedTriple,
    XWing,
};
inline constexpr int kTechniqueCount = 8;

std::string_view techniqueName(Technique technique);
int techniqueWeight(Technique technique);

// Bump when technique behaviour, ordering, weights or difficulty bands change, since results are only
// comparable for the same evaluator version.
inline constexpr int kEvaluatorVersion = 1;

// The difficulty band of a puzzle whose hardest required technique is `hardest`, and the hardest technique
// a puzzle of the given difficulty may require. The bands are contiguous runs of the Technique ordering:
//   Easy: naked singles                       Medium: + hidden singles
//   Hard: + pointing, box-line, naked pairs   Expert: + hidden pairs, naked triples
//   Master: + X-Wing
// These bands were calibrated on generated samples (see README); they are not universal Sudoku standards.
Difficulty difficultyOf(Technique hardest);
Technique hardestTechniqueFor(Difficulty difficulty);

// Units are numbered 0-8 rows, 9-17 columns, 18-26 boxes.
inline constexpr int kFirstColumnUnit = 9;
inline constexpr int kFirstBoxUnit = 18;

struct Elimination {
    int cell = -1;
    CandidateMask digits = 0;  // digits removed from the cell's candidates

    bool operator==(const Elimination&) const = default;
};

// One verified logical step: either a digit placement or a set of candidate eliminations.
struct Deduction {
    Technique technique = Technique::NakedSingle;
    // The unit the pattern is in, numbered as above. For X-Wing it is the first base line.
    // -1 when no single unit applies (naked single).
    int unit = -1;
    // The cells forming the pattern: the single's cell, the pair/triple cells, the cells of a pointing or
    // box-line group, or the four X-Wing corners (r1c1, r1c2, r2c1, r2c2).
    std::vector<int> cells;
    CandidateMask digits = 0;  // the digit(s) the pattern is about
    int placeCell = -1;        // singles only: the cell to fill ...
    int placeDigit = 0;        // ... and the digit to put in it
    std::vector<Elimination> eliminations;

    bool operator==(const Deduction&) const = default;
};

// A deterministic, human-readable explanation of a deduction (DeductionText.cpp).
std::string describe(const Deduction& deduction);

// Cell values plus the candidates still possible in each empty cell. Candidates are computed from the
// puzzle's rules, not from a player's notes. Filled cells have an empty candidate mask.
struct CandidateGrid {
    std::array<std::uint8_t, kCellCount> values{};
    std::array<CandidateMask, kCellCount> cands{};

    static CandidateGrid fromBoard(const Board& board);

    bool solved() const;

    // Places a digit (removing it from its peers' candidates) and/or removes the listed candidates.
    void apply(const Deduction& deduction);
};

// Looks for one deduction of exactly the given technique.
std::optional<Deduction> findDeduction(const CandidateGrid& grid, Technique technique);

// The simplest applicable deduction, trying techniques in order up to and including `limit`.
std::optional<Deduction> findNextDeduction(const CandidateGrid& grid, Technique limit = Technique::XWing);

struct DifficultyResult {
    bool solved = false;                  // fully solved using only the implemented techniques
    std::optional<Difficulty> level;      // set only when solved
    Technique hardest = Technique::NakedSingle;
    int steps = 0;
    int score = 0;                        // sum of technique weights over all steps
    std::array<int, kTechniqueCount> techniqueCounts{};
    int evaluatorVersion = kEvaluatorVersion;

    bool operator==(const DifficultyResult&) const = default;
};

// Solves the board with logical deductions only (simplest first, never beyond `limit`) and reports the
// techniques it needed. Deterministic for a given board, limit and evaluator version. A board with a
// conflict is never solved. A solved result means the puzzle has exactly one solution.
DifficultyResult evaluateDifficulty(const Board& board, Technique limit = Technique::XWing);

}  // namespace sudoku
