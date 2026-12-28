#pragma once

#include <bitset>
#include <optional>

#include "game/GameController.h"
#include "sudoku/SudokuBoard.h"

namespace sudoku {

// Which assistance is shown on the board. These are display choices only; the controller always counts
// mistakes.
struct DisplayOptions {
    bool showConflicts = true;
    bool showIncorrect = false;
};

// What the board has to highlight, worked out from the controller. It holds no pixels or colours, so the
// widget only decides how each flag looks, and the choice of cells can be tested without wxWidgets.
struct BoardView {
    std::optional<int> selected;
    int focusDigit = 0;  // the digit whose cells and notes are emphasised, 0 = none
    // Filled cells that repeat a digit in their row, column or box (empty unless shown).
    std::bitset<kCellCount> conflicts;
    // Player entries that differ from the solution (empty unless shown, and never the hint's preview cell).
    std::bitset<kCellCount> incorrect;
    // Cells where the highlighted digit cannot go (the rows, columns and boxes already holding it), or, with no
    // digit to highlight, the selected cell's row, column and box.
    std::bitset<kCellCount> shaded;
    // Cells of a shown hint: the pattern cells, and the cells that lose candidates.
    std::bitset<kCellCount> hintPattern;
    std::bitset<kCellCount> hintEliminated;
    // The cell a shown hint would fill, and the digit it would put there; the cell shows only that digit,
    // whatever is in it now, and is never a conflict. -1 and 0 when there is no such hint.
    int previewCell = -1;
    int previewDigit = 0;

    // Empty when there is no game.
    static BoardView of(const GameController& controller, const DisplayOptions& options);
};

}  // namespace sudoku
