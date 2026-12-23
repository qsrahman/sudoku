#include "sudoku/DifficultyEvaluator.h"

#include <algorithm>
#include <bit>

namespace sudoku {

namespace {

constexpr std::size_t sz(int value) {
    return static_cast<std::size_t>(value);
}

// Units are numbered 0-8 rows, 9-17 columns, 18-26 boxes.
constexpr int kUnitCount = 27;
constexpr int kFirstColumnUnit = 9;
constexpr int kFirstBoxUnit = 18;
using Unit = std::array<int, kBoardSize>;

constexpr std::array<Unit, kUnitCount> makeUnits() {
    std::array<Unit, kUnitCount> units{};
    for (int i = 0; i < kBoardSize; ++i) {
        for (int j = 0; j < kBoardSize; ++j) {
            units[sz(i)][sz(j)] = cellIndex(i, j);
            units[sz(kFirstColumnUnit + i)][sz(j)] = cellIndex(j, i);
            units[sz(kFirstBoxUnit + i)][sz(j)] =
                cellIndex((i / kBoxSize) * kBoxSize + j / kBoxSize,
                          (i % kBoxSize) * kBoxSize + j % kBoxSize);
        }
    }
    return units;
}

constexpr std::array<Unit, kUnitCount> kUnits = makeUnits();

constexpr CandidateMask removeDigits(CandidateMask mask, CandidateMask digits) {
    return static_cast<CandidateMask>(mask & ~digits);
}

int digitOf(CandidateMask singleBit) {
    return std::countr_zero(singleBit) + 1;
}

bool isEmptyCell(const CandidateGrid& grid, int cell) {
    return grid.values[sz(cell)] == 0;
}

CandidateMask candidatesAt(const CandidateGrid& grid, int cell) {
    return grid.cands[sz(cell)];
}

bool hasCandidate(const CandidateGrid& grid, int cell, CandidateMask bit) {
    return isEmptyCell(grid, cell) && (candidatesAt(grid, cell) & bit) != 0;
}

// Cells of a unit that still have `bit` as a candidate.
std::vector<int> cellsWithCandidate(const CandidateGrid& grid, int unit, CandidateMask bit) {
    std::vector<int> cells;
    for (const int cell : kUnits[sz(unit)]) {
        if (hasCandidate(grid, cell, bit)) {
            cells.push_back(cell);
        }
    }
    return cells;
}

std::optional<Deduction> findNakedSingle(const CandidateGrid& grid) {
    for (int cell = 0; cell < kCellCount; ++cell) {
        const CandidateMask mask = candidatesAt(grid, cell);
        if (isEmptyCell(grid, cell) && candidateCount(mask) == 1) {
            Deduction d;
            d.technique = Technique::NakedSingle;
            d.cells = { cell };
            d.digits = mask;
            d.placeCell = cell;
            d.placeDigit = digitOf(mask);
            return d;
        }
    }
    return std::nullopt;
}

std::optional<Deduction> findHiddenSingle(const CandidateGrid& grid) {
    for (int unit = 0; unit < kUnitCount; ++unit) {
        for (int digit = 1; digit <= kBoardSize; ++digit) {
            const CandidateMask bit = digitMask(digit);
            const std::vector<int> cells = cellsWithCandidate(grid, unit, bit);
            if (cells.size() == 1) {
                Deduction d;
                d.technique = Technique::HiddenSingle;
                d.unit = unit;
                d.cells = cells;
                d.digits = bit;
                d.placeCell = cells.front();
                d.placeDigit = digit;
                return d;
            }
        }
    }
    return std::nullopt;
}

// Pointing pair/triple: within a box, every candidate cell for a digit lies in one row (or column), so the
// digit cannot be anywhere else in that line.
std::optional<Deduction> findPointing(const CandidateGrid& grid) {
    for (int boxIndex = 0; boxIndex < kBoardSize; ++boxIndex) {
        const int unit = kFirstBoxUnit + boxIndex;
        for (int digit = 1; digit <= kBoardSize; ++digit) {
            const CandidateMask bit = digitMask(digit);
            const std::vector<int> cells = cellsWithCandidate(grid, unit, bit);
            if (cells.size() < 2) {
                continue;
            }
            const bool sameRow = std::all_of(cells.begin(), cells.end(), [&](int c) {
                return rowOf(c) == rowOf(cells.front());
            });
            const bool sameCol = std::all_of(cells.begin(), cells.end(), [&](int c) {
                return colOf(c) == colOf(cells.front());
            });
            if (!sameRow && !sameCol) {
                continue;
            }
            const int line = sameRow ? rowOf(cells.front()) : kFirstColumnUnit + colOf(cells.front());
            Deduction d;
            d.technique = Technique::Pointing;
            d.unit = unit;
            d.cells = cells;
            d.digits = bit;
            for (const int cell : kUnits[sz(line)]) {
                if (boxOf(cell) != boxIndex && hasCandidate(grid, cell, bit)) {
                    d.eliminations.push_back({ cell, bit });
                }
            }
            if (!d.eliminations.empty()) {
                return d;
            }
        }
    }
    return std::nullopt;
}

// Box-line reduction: within a row or column, every candidate cell for a digit lies in one box, so the digit
// cannot be anywhere else in that box.
std::optional<Deduction> findBoxLineReduction(const CandidateGrid& grid) {
    for (int unit = 0; unit < kFirstBoxUnit; ++unit) {
        for (int digit = 1; digit <= kBoardSize; ++digit) {
            const CandidateMask bit = digitMask(digit);
            const std::vector<int> cells = cellsWithCandidate(grid, unit, bit);
            if (cells.size() < 2) {
                continue;
            }
            const int box = boxOf(cells.front());
            if (!std::all_of(cells.begin(), cells.end(), [&](int c) { return boxOf(c) == box; })) {
                continue;
            }
            Deduction d;
            d.technique = Technique::BoxLineReduction;
            d.unit = unit;
            d.cells = cells;
            d.digits = bit;
            for (const int cell : kUnits[sz(kFirstBoxUnit + box)]) {
                const bool inLine = unit < kFirstColumnUnit ? rowOf(cell) == unit
                                                            : colOf(cell) == unit - kFirstColumnUnit;
                if (!inLine && hasCandidate(grid, cell, bit)) {
                    d.eliminations.push_back({ cell, bit });
                }
            }
            if (!d.eliminations.empty()) {
                return d;
            }
        }
    }
    return std::nullopt;
}

// Removes `digits` from every cell of `unit` that is not in `pattern`.
std::vector<Elimination> eliminateFromRest(const CandidateGrid& grid, int unit,
                                           const std::vector<int>& pattern, CandidateMask digits) {
    std::vector<Elimination> result;
    for (const int cell : kUnits[sz(unit)]) {
        if (std::find(pattern.begin(), pattern.end(), cell) != pattern.end() ||
            !isEmptyCell(grid, cell)) {
            continue;
        }
        const CandidateMask hit = static_cast<CandidateMask>(candidatesAt(grid, cell) & digits);
        if (hit != 0) {
            result.push_back({ cell, hit });
        }
    }
    return result;
}

std::optional<Deduction> findNakedPair(const CandidateGrid& grid) {
    for (int unit = 0; unit < kUnitCount; ++unit) {
        std::vector<int> pairs;
        for (const int cell : kUnits[sz(unit)]) {
            if (isEmptyCell(grid, cell) && candidateCount(candidatesAt(grid, cell)) == 2) {
                pairs.push_back(cell);
            }
        }
        for (std::size_t i = 0; i < pairs.size(); ++i) {
            for (std::size_t j = i + 1; j < pairs.size(); ++j) {
                const CandidateMask mask = candidatesAt(grid, pairs[i]);
                if (mask != candidatesAt(grid, pairs[j])) {
                    continue;
                }
                Deduction d;
                d.technique = Technique::NakedPair;
                d.unit = unit;
                d.cells = { pairs[i], pairs[j] };
                d.digits = mask;
                d.eliminations = eliminateFromRest(grid, unit, d.cells, mask);
                if (!d.eliminations.empty()) {
                    return d;
                }
            }
        }
    }
    return std::nullopt;
}

// Hidden pair: two digits whose only candidate cells in a unit are the same two cells, so those cells can
// hold nothing else.
std::optional<Deduction> findHiddenPair(const CandidateGrid& grid) {
    for (int unit = 0; unit < kUnitCount; ++unit) {
        std::array<std::vector<int>, kBoardSize> where;
        for (int digit = 1; digit <= kBoardSize; ++digit) {
            where[sz(digit - 1)] = cellsWithCandidate(grid, unit, digitMask(digit));
        }
        for (int a = 1; a <= kBoardSize; ++a) {
            for (int b = a + 1; b <= kBoardSize; ++b) {
                const auto& cellsA = where[sz(a - 1)];
                if (cellsA.size() != 2 || cellsA != where[sz(b - 1)]) {
                    continue;
                }
                const CandidateMask pair = static_cast<CandidateMask>(digitMask(a) | digitMask(b));
                Deduction d;
                d.technique = Technique::HiddenPair;
                d.unit = unit;
                d.cells = cellsA;
                d.digits = pair;
                for (const int cell : cellsA) {
                    const CandidateMask extra = removeDigits(candidatesAt(grid, cell), pair);
                    if (extra != 0) {
                        d.eliminations.push_back({ cell, extra });
                    }
                }
                if (!d.eliminations.empty()) {
                    return d;
                }
            }
        }
    }
    return std::nullopt;
}

// Naked triple: three cells of a unit whose candidates together are only three digits.
std::optional<Deduction> findNakedTriple(const CandidateGrid& grid) {
    for (int unit = 0; unit < kUnitCount; ++unit) {
        std::vector<int> small;
        for (const int cell : kUnits[sz(unit)]) {
            const int count = candidateCount(candidatesAt(grid, cell));
            if (isEmptyCell(grid, cell) && count >= 2 && count <= 3) {
                small.push_back(cell);
            }
        }
        for (std::size_t i = 0; i < small.size(); ++i) {
            for (std::size_t j = i + 1; j < small.size(); ++j) {
                for (std::size_t k = j + 1; k < small.size(); ++k) {
                    const CandidateMask all = static_cast<CandidateMask>(
                        candidatesAt(grid, small[i]) | candidatesAt(grid, small[j]) |
                        candidatesAt(grid, small[k]));
                    if (candidateCount(all) != 3) {
                        continue;
                    }
                    Deduction d;
                    d.technique = Technique::NakedTriple;
                    d.unit = unit;
                    d.cells = { small[i], small[j], small[k] };
                    d.digits = all;
                    d.eliminations = eliminateFromRest(grid, unit, d.cells, all);
                    if (!d.eliminations.empty()) {
                        return d;
                    }
                }
            }
        }
    }
    return std::nullopt;
}

// X-Wing: a digit appears in exactly two cells of each of two rows, and those cells share the same two
// columns (or the same with rows and columns swapped). The digit must occupy opposite corners of that
// rectangle, so it can be removed from the rest of the two columns (rows).
std::optional<Deduction> findXWing(const CandidateGrid& grid) {
    for (int digit = 1; digit <= kBoardSize; ++digit) {
        const CandidateMask bit = digitMask(digit);
        for (const bool rowBased : { true, false }) {
            const int baseOffset = rowBased ? 0 : kFirstColumnUnit;
            // Position (0-8 along the base unit) of each candidate cell in a base line.
            std::array<std::vector<int>, kBoardSize> positions;
            for (int line = 0; line < kBoardSize; ++line) {
                const auto& unit = kUnits[sz(baseOffset + line)];
                for (int p = 0; p < kBoardSize; ++p) {
                    if (hasCandidate(grid, unit[sz(p)], bit)) {
                        positions[sz(line)].push_back(p);
                    }
                }
            }
            for (int first = 0; first < kBoardSize; ++first) {
                if (positions[sz(first)].size() != 2) {
                    continue;
                }
                for (int second = first + 1; second < kBoardSize; ++second) {
                    if (positions[sz(second)] != positions[sz(first)]) {
                        continue;
                    }
                    const int p1 = positions[sz(first)][0];
                    const int p2 = positions[sz(first)][1];
                    // Always report corners as (r1,c1) (r1,c2) (r2,c1) (r2,c2).
                    const auto corner = [&](int line, int p) {
                        return rowBased ? cellIndex(line, p) : cellIndex(p, line);
                    };
                    Deduction d;
                    d.technique = Technique::XWing;
                    d.unit = baseOffset + first;
                    d.digits = bit;
                    d.cells = rowBased
                                  ? std::vector<int>{ corner(first, p1), corner(first, p2),
                                                      corner(second, p1), corner(second, p2) }
                                  : std::vector<int>{ corner(first, p1), corner(second, p1),
                                                      corner(first, p2), corner(second, p2) };
                    for (const int p : { p1, p2 }) {
                        // The cover line crosses the base lines at position p.
                        for (int line = 0; line < kBoardSize; ++line) {
                            if (line == first || line == second) {
                                continue;
                            }
                            const int cell = corner(line, p);
                            if (hasCandidate(grid, cell, bit)) {
                                d.eliminations.push_back({ cell, bit });
                            }
                        }
                    }
                    if (!d.eliminations.empty()) {
                        return d;
                    }
                }
            }
        }
    }
    return std::nullopt;
}

std::string cellName(int cell) {
    return "R" + std::to_string(rowOf(cell) + 1) + "C" + std::to_string(colOf(cell) + 1);
}

std::string unitName(int unit) {
    if (unit < kFirstColumnUnit) {
        return "row " + std::to_string(unit + 1);
    }
    if (unit < kFirstBoxUnit) {
        return "column " + std::to_string(unit - kFirstColumnUnit + 1);
    }
    return "box " + std::to_string(unit - kFirstBoxUnit + 1);
}

// "1", "1 and 2", "1, 2 and 5".
std::string joinList(const std::vector<std::string>& items) {
    std::string text;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            text += (i + 1 == items.size()) ? " and " : ", ";
        }
        text += items[i];
    }
    return text;
}

std::string digitsText(CandidateMask mask) {
    std::vector<std::string> items;
    for (int digit = 1; digit <= kBoardSize; ++digit) {
        if ((mask & digitMask(digit)) != 0) {
            items.push_back(std::to_string(digit));
        }
    }
    return joinList(items);
}

std::string cellsText(const std::vector<int>& cells) {
    std::vector<std::string> items;
    for (const int cell : cells) {
        items.push_back(cellName(cell));
    }
    return joinList(items);
}

}  // namespace

std::string_view difficultyName(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return "Easy";
        case Difficulty::Medium: return "Medium";
        case Difficulty::Hard: return "Hard";
        case Difficulty::Expert: return "Expert";
        case Difficulty::Master: return "Master";
    }
    return "Unknown";
}

std::optional<Difficulty> difficultyFromName(std::string_view name) {
    for (int d = 0; d < kDifficultyCount; ++d) {
        if (difficultyName(static_cast<Difficulty>(d)) == name) {
            return static_cast<Difficulty>(d);
        }
    }
    return std::nullopt;
}

std::string_view techniqueName(Technique technique) {
    switch (technique) {
        case Technique::NakedSingle: return "Naked single";
        case Technique::HiddenSingle: return "Hidden single";
        case Technique::Pointing: return "Pointing pair/triple";
        case Technique::BoxLineReduction: return "Box-line reduction";
        case Technique::NakedPair: return "Naked pair";
        case Technique::HiddenPair: return "Hidden pair";
        case Technique::NakedTriple: return "Naked triple";
        case Technique::XWing: return "X-Wing";
    }
    return "Unknown";
}

int techniqueWeight(Technique technique) {
    switch (technique) {
        case Technique::NakedSingle: return 1;
        case Technique::HiddenSingle: return 2;
        case Technique::Pointing: return 4;
        case Technique::BoxLineReduction: return 4;
        case Technique::NakedPair: return 5;
        case Technique::HiddenPair: return 7;
        case Technique::NakedTriple: return 8;
        case Technique::XWing: return 12;
    }
    return 0;
}

Difficulty difficultyOf(Technique hardest) {
    switch (hardest) {
        case Technique::NakedSingle: return Difficulty::Easy;
        case Technique::HiddenSingle: return Difficulty::Medium;
        case Technique::Pointing:
        case Technique::BoxLineReduction:
        case Technique::NakedPair: return Difficulty::Hard;
        case Technique::HiddenPair:
        case Technique::NakedTriple: return Difficulty::Expert;
        case Technique::XWing: return Difficulty::Master;
    }
    return Difficulty::Master;
}

Technique hardestTechniqueFor(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return Technique::NakedSingle;
        case Difficulty::Medium: return Technique::HiddenSingle;
        case Difficulty::Hard: return Technique::NakedPair;
        case Difficulty::Expert: return Technique::NakedTriple;
        case Difficulty::Master: return Technique::XWing;
    }
    return Technique::XWing;
}

CandidateGrid CandidateGrid::fromBoard(const Board& board) {
    CandidateGrid grid;
    grid.values = board.cells();
    for (int cell = 0; cell < kCellCount; ++cell) {
        grid.cands[sz(cell)] = sudoku::candidates(board, cell);
    }
    return grid;
}

bool CandidateGrid::solved() const {
    return std::all_of(values.begin(), values.end(), [](std::uint8_t v) { return v != 0; });
}

void CandidateGrid::apply(const Deduction& deduction) {
    if (deduction.placeCell >= 0) {
        const CandidateMask bit = digitMask(deduction.placeDigit);
        values[sz(deduction.placeCell)] = static_cast<std::uint8_t>(deduction.placeDigit);
        cands[sz(deduction.placeCell)] = 0;
        for (const int peer : peersOf(deduction.placeCell)) {
            cands[sz(peer)] = removeDigits(cands[sz(peer)], bit);
        }
    }
    for (const Elimination& e : deduction.eliminations) {
        cands[sz(e.cell)] = removeDigits(cands[sz(e.cell)], e.digits);
    }
}

std::optional<Deduction> findDeduction(const CandidateGrid& grid, Technique technique) {
    switch (technique) {
        case Technique::NakedSingle: return findNakedSingle(grid);
        case Technique::HiddenSingle: return findHiddenSingle(grid);
        case Technique::Pointing: return findPointing(grid);
        case Technique::BoxLineReduction: return findBoxLineReduction(grid);
        case Technique::NakedPair: return findNakedPair(grid);
        case Technique::HiddenPair: return findHiddenPair(grid);
        case Technique::NakedTriple: return findNakedTriple(grid);
        case Technique::XWing: return findXWing(grid);
    }
    return std::nullopt;
}

std::optional<Deduction> findNextDeduction(const CandidateGrid& grid, Technique limit) {
    for (int t = 0; t <= static_cast<int>(limit); ++t) {
        if (auto deduction = findDeduction(grid, static_cast<Technique>(t))) {
            return deduction;
        }
    }
    return std::nullopt;
}

DifficultyResult evaluateDifficulty(const Board& board, Technique limit) {
    DifficultyResult result;
    if (hasConflicts(board)) {
        return result;
    }
    CandidateGrid grid = CandidateGrid::fromBoard(board);
    while (!grid.solved()) {
        const auto deduction = findNextDeduction(grid, limit);
        if (!deduction) {
            return result;  // stuck: needs a technique beyond `limit` or one not implemented
        }
        ++result.steps;
        ++result.techniqueCounts[sz(static_cast<int>(deduction->technique))];
        result.score += techniqueWeight(deduction->technique);
        result.hardest = std::max(result.hardest, deduction->technique);
        grid.apply(*deduction);
    }
    result.solved = true;
    result.level = difficultyOf(result.hardest);
    return result;
}

std::string describe(const Deduction& d) {
    const std::string digits = digitsText(d.digits);
    switch (d.technique) {
        case Technique::NakedSingle:
            return cellName(d.placeCell) + " can only be " + std::to_string(d.placeDigit) +
                   ": every other digit already appears in its row, column or box.";
        case Technique::HiddenSingle:
            return "In " + unitName(d.unit) + ", " + std::to_string(d.placeDigit) +
                   " can only go in " + cellName(d.placeCell) + ".";
        case Technique::Pointing: {
            const bool sameRow = rowOf(d.cells.front()) == rowOf(d.cells.back());
            const std::string line = sameRow ? "row " + std::to_string(rowOf(d.cells.front()) + 1)
                                             : "column " + std::to_string(colOf(d.cells.front()) + 1);
            return "In " + unitName(d.unit) + ", " + digits + " can only go in " + line +
                   ", so it can be removed from the other cells of that " +
                   (sameRow ? "row" : "column") + ".";
        }
        case Technique::BoxLineReduction:
            return "In " + unitName(d.unit) + ", " + digits + " can only go in " +
                   unitName(kFirstBoxUnit + boxOf(d.cells.front())) +
                   ", so it can be removed from the other cells of that box.";
        case Technique::NakedPair:
            return cellsText(d.cells) + " can only hold " + digits + " (naked pair in " +
                   unitName(d.unit) + "), so " + digits +
                   " can be removed from the other cells of that unit.";
        case Technique::HiddenPair:
            return "In " + unitName(d.unit) + ", " + digits + " only appear in " +
                   cellsText(d.cells) +
                   " (hidden pair), so all other candidates can be removed from those cells.";
        case Technique::NakedTriple:
            return cellsText(d.cells) + " hold only " + digits + " between them (naked triple in " +
                   unitName(d.unit) + "), so those digits can be removed from the other cells of that "
                   "unit.";
        case Technique::XWing: {
            const bool rowBased = d.unit < kFirstColumnUnit;
            const std::string base = rowBased
                ? "rows " + std::to_string(rowOf(d.cells[0]) + 1) + " and " +
                      std::to_string(rowOf(d.cells[2]) + 1)
                : "columns " + std::to_string(colOf(d.cells[0]) + 1) + " and " +
                      std::to_string(colOf(d.cells[1]) + 1);
            const std::string cover = rowBased
                ? "columns " + std::to_string(colOf(d.cells[0]) + 1) + " and " +
                      std::to_string(colOf(d.cells[1]) + 1)
                : "rows " + std::to_string(rowOf(d.cells[0]) + 1) + " and " +
                      std::to_string(rowOf(d.cells[2]) + 1);
            return digits + " appears in only two places in each of " + base + ", both times in " +
                   cover + " (X-Wing), so it can be removed from the other cells of " + cover + ".";
        }
    }
    return {};
}

}  // namespace sudoku
