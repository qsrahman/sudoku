#include "game/BoardView.h"

namespace sudoku {

BoardView BoardView::of(const GameController& controller, const DisplayOptions& options) {
    BoardView view;
    if (!controller.game()) {
        return view;
    }
    view.selected = controller.game()->selected;
    view.focusDigit = controller.highlightedDigit();
    if (options.showConflicts) {
        view.conflicts = controller.conflicts();
    }

    const auto shadePeers = [&](int cell) {
        for (const int peer : peersOf(cell)) {
            view.shaded.set(sz(peer));
        }
    };
    if (view.focusDigit != 0) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (controller.valueAt(cell) == view.focusDigit) {
                shadePeers(cell);
            }
        }
    } else if (view.selected) {
        shadePeers(*view.selected);
    }

    if (const std::optional<Deduction>& hint = controller.activeHint()) {
        for (const int cell : hint->cells) {
            view.hintPattern.set(sz(cell));
        }
        if (hint->placeCell >= 0) {
            view.hintPattern.set(sz(hint->placeCell));
            view.previewCell = hint->placeCell;
            view.previewDigit = hint->placeDigit;
            view.conflicts.reset(sz(hint->placeCell));
        }
        for (const Elimination& e : hint->eliminations) {
            view.hintEliminated.set(sz(e.cell));
        }
    }

    if (options.showIncorrect) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (cell != view.previewCell && controller.isIncorrect(cell)) {
                view.incorrect.set(sz(cell));
            }
        }
    }
    return view;
}

}  // namespace sudoku
