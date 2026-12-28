// The hint, reveal and fill-notes parts of GameController. They share its state (values, notes, the undo
// history and the applied eliminations), so they are member functions in a file of their own, not a class.
#include "game/GameController.h"

namespace sudoku {

Board GameController::hintBoard() const {
    Board board;
    for (int cell = 0; cell < kCellCount; ++cell) {
        const int value = valueAt(cell);
        if (value != 0 && value == game_->solution.at(cell)) {
            board.set(cell, value);
        }
    }
    return board;
}

GameController::HintResult GameController::requestHint() {
    if (!isActive()) {
        return HintResult::Unavailable;
    }
    GameState& state = *game_;
    // hintBoard() holds only correct values, so it never has conflicts.
    CandidateGrid grid = CandidateGrid::fromBoard(hintBoard());
    for (std::size_t i = 0; i < grid.cands.size(); ++i) {
        grid.cands[i] = static_cast<CandidateMask>(grid.cands[i] & ~eliminated_[i]);
    }

    if (!hint_) {
        hint_ = findNextDeduction(grid);
        if (!hint_) {
            return HintResult::Unavailable;
        }
        if (hint_ != lastCountedHint_) {
            ++state.hints;
            lastCountedHint_ = hint_;
        }
        return HintResult::Shown;
    }

    const Deduction hint = *hint_;
    hint_.reset();
    if (hint.placeCell >= 0) {
        enterValue(hint.placeCell, hint.placeDigit);
        return HintResult::Applied;
    }
    recordEdit();
    for (const Elimination& elimination : hint.eliminations) {
        CandidateMask& removed = eliminated_[sz(elimination.cell)];
        removed = static_cast<CandidateMask>(removed | elimination.digits);
        if (state.playerValues[sz(elimination.cell)] != 0) {
            continue;  // a wrong entry is sitting here; notes are only allowed on empty cells
        }
        CandidateMask& notes = state.notes[sz(elimination.cell)];
        if (notes == 0) {
            notes = grid.cands[sz(elimination.cell)];
        }
        notes = static_cast<CandidateMask>(notes & ~elimination.digits);
    }
    return HintResult::Applied;
}

bool GameController::canReveal() const {
    if (!isActive() || !game_->selected) {
        return false;
    }
    const int cell = *game_->selected;
    return !isClue(cell) && valueAt(cell) != game_->solution.at(cell);
}

bool GameController::revealSelected() {
    if (!canReveal()) {
        return false;
    }
    const int cell = *game_->selected;
    enterValue(cell, game_->solution.at(cell));
    ++game_->hints;
    return true;
}

bool GameController::fillCandidates() {
    if (!isActive()) {
        return false;
    }
    const Board board = currentBoard();
    std::array<CandidateMask, kCellCount> notes{};
    for (int cell = 0; cell < kCellCount; ++cell) {
        // candidates() is empty for a filled cell
        notes[sz(cell)] = static_cast<CandidateMask>(candidates(board, cell) & ~eliminated_[sz(cell)]);
    }
    if (notes == game_->notes) {
        return false;
    }
    recordEdit();
    game_->notes = notes;
    return true;
}

}  // namespace sudoku
