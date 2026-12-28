#include <string>
#include <vector>

#include "sudoku/DifficultyEvaluator.h"

namespace sudoku {

namespace {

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
