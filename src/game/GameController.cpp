#include "game/GameController.h"

#include <algorithm>
#include <utility>

#include "sudoku/SudokuSolver.h"

namespace sudoku {

namespace {

std::size_t sz(int value) {
    return static_cast<std::size_t>(value);
}

std::chrono::steady_clock::time_point steadyNow() {
    return std::chrono::steady_clock::now();
}

bool isValidPuzzle(const Board& puzzle, const Board& solution) {
    if (!isSolved(solution) || hasConflicts(puzzle) || isSolved(puzzle)) {
        return false;
    }
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (!puzzle.isEmpty(cell) && puzzle.at(cell) != solution.at(cell)) {
            return false;
        }
    }
    return solveUnique(puzzle) == solution;
}


}  // namespace

GameController::GameController(NowFn now) : now_(now ? std::move(now) : NowFn(&steadyNow)) {}

bool GameController::startGame(const Board& puzzle, const Board& solution, Difficulty difficulty) {
    if (!isValidPuzzle(puzzle, solution)) {
        return false;
    }

    stopClock();
    GameState state;
    state.puzzle = puzzle;
    state.solution = solution;
    state.difficulty = difficulty;
    game_ = state;
    clearHistory();
    startClock();
    return true;
}

bool GameController::startGame(const GeneratedPuzzle& generated) {
    if (!generated.difficulty.level) {
        return false;
    }
    return startGame(generated.puzzle, generated.solution, *generated.difficulty.level);
}

bool GameController::loadGame(GameState state) {
    if ((state.status != GameStatus::Active && state.status != GameStatus::Paused) ||
        !isValidPuzzle(state.puzzle, state.solution) || state.elapsed < std::chrono::steady_clock::duration::zero() ||
        state.mistakes < 0 || state.hints < 0 || (state.selected && !isValidCell(*state.selected))) {
        return false;
    }
    for (std::size_t i = 0; i < state.playerValues.size(); ++i) {
        const int cell = static_cast<int>(i);
        const bool clue = !state.puzzle.isEmpty(cell);
        if (state.playerValues[i] > kBoardSize || (clue && (state.playerValues[i] != 0 || state.notes[i] != 0)) ||
            (state.playerValues[i] != 0 && state.notes[i] != 0) || (state.notes[i] & ~kAllCandidates) != 0 ||
            (state.countedMistakes[i] & ~kAllCandidates) != 0) {
            return false;
        }
    }
    stopClock();
    state.status = GameStatus::Paused;  // a restored game waits for the player to resume
    game_ = std::move(state);
    clearHistory();
    return true;
}

void GameController::clearHistory() {
    hint_.reset();
    lastCountedHint_.reset();
    eliminated_ = {};
    removedNotes_ = {};
    undo_.clear();
    redo_.clear();
    lockedDigit_ = 0;
}

void GameController::resetProgress() {
    GameState& state = *game_;
    state.playerValues = {};
    state.notes = {};
    state.selected.reset();
    state.elapsed = {};
    state.mistakes = 0;
    state.hints = 0;
    state.countedMistakes = {};
    state.status = GameStatus::Active;
    clearHistory();
}

bool GameController::restart() {
    if (!game_) {
        return false;
    }
    stopClock();
    resetProgress();
    startClock();
    return true;
}

bool GameController::pause() {
    if (!isActive()) {
        return false;
    }
    stopClock();
    game_->status = GameStatus::Paused;
    return true;
}

bool GameController::resume() {
    if (!game_ || game_->status != GameStatus::Paused) {
        return false;
    }
    game_->status = GameStatus::Active;
    startClock();
    return true;
}

bool GameController::togglePause() {
    return game_ && game_->status == GameStatus::Paused ? resume() : pause();
}

bool GameController::selectCell(int cell) {
    if (!game_ || !isValidCell(cell)) {
        return false;
    }
    game_->selected = cell;
    return true;
}

bool GameController::moveSelection(int rowDelta, int colDelta) {
    if (!game_) {
        return false;
    }
    if (!game_->selected) {
        game_->selected = 0;
        return true;
    }
    const int row = std::clamp(rowOf(*game_->selected) + rowDelta, 0, kBoardSize - 1);
    const int col = std::clamp(colOf(*game_->selected) + colDelta, 0, kBoardSize - 1);
    game_->selected = cellIndex(row, col);
    return true;
}

void GameController::clearSelection() {
    if (game_) {
        game_->selected.reset();
    }
}

GameController::EditSnapshot GameController::snapshot() const {
    return { game_->playerValues, game_->notes, eliminated_ };
}

void GameController::restore(const EditSnapshot& edit) {
    game_->playerValues = edit.playerValues;
    game_->notes = edit.notes;
    eliminated_ = edit.eliminated;
}

void GameController::recordEdit() {
    hint_.reset();
    undo_.push_back(snapshot());
    if (undo_.size() > kMaxHistory) {
        undo_.pop_front();
    }
    redo_.clear();
}

bool GameController::enterValue(int cell, int digit) {
    if (!isActive() || !isValidCell(cell) || !isValidDigit(digit) || isClue(cell)) {
        return false;
    }
    GameState& state = *game_;
    recordEdit();

    if (state.playerValues[sz(cell)] == digit) {  // typing the same digit again clears the cell
        clearValue(cell);
        return true;
    }
    if (state.playerValues[sz(cell)] != 0) {
        clearValue(cell);  // the replaced digit's notes come back before the new digit removes its own
    }

    const CandidateMask bit = digitMask(digit);
    state.playerValues[sz(cell)] = static_cast<std::uint8_t>(digit);
    state.notes[sz(cell)] = 0;
    // The digit leaves its peers' notes; remember where it was, so that clearing the cell can put it back.
    removedNotes_[sz(cell)].reset();
    for (const int peer : peersOf(cell)) {
        CandidateMask& notes = state.notes[sz(peer)];
        if ((notes & bit) != 0) {
            notes = static_cast<CandidateMask>(notes & ~bit);
            removedNotes_[sz(cell)].set(sz(peer));
        }
    }

    if (digit != state.solution.at(cell)) {
        CandidateMask& counted = state.countedMistakes[sz(cell)];
        if ((counted & bit) == 0) {
            counted = static_cast<CandidateMask>(counted | bit);
            ++state.mistakes;
            if (rules_.mistakeLimit > 0 && state.mistakes >= rules_.mistakeLimit) {
                finish(GameStatus::Failed);
                return true;
            }
        }
    }
    if (isSolved(currentBoard())) {
        finish(GameStatus::Completed);
    }
    return true;
}

// Empties a player cell and gives its digit back to the notes it was removed from, where it is still a
// possible candidate. removedNotes_ is kept: undo can bring the value back, and a later clear then restores
// the same notes. It is not saved, so a restored game restores nothing.
void GameController::clearValue(int cell) {
    GameState& state = *game_;
    const CandidateMask bit = digitMask(state.playerValues[sz(cell)]);
    state.playerValues[sz(cell)] = 0;
    const Board board = currentBoard();
    for (const int peer : peersOf(cell)) {
        if (removedNotes_[sz(cell)].test(sz(peer)) && state.playerValues[sz(peer)] == 0 &&
            (candidates(board, peer) & bit) != 0 && (eliminated_[sz(peer)] & bit) == 0) {
            state.notes[sz(peer)] = static_cast<CandidateMask>(state.notes[sz(peer)] | bit);
        }
    }
}

bool GameController::toggleNote(int cell, int digit) {
    if (!isActive() || !isValidCell(cell) || !isValidDigit(digit) || isClue(cell) ||
        game_->playerValues[sz(cell)] != 0) {
        return false;
    }
    recordEdit();
    game_->notes[sz(cell)] = static_cast<CandidateMask>(game_->notes[sz(cell)] ^ digitMask(digit));
    return true;
}

bool GameController::eraseCell(int cell) {
    if (!isActive() || !isValidCell(cell) || isClue(cell)) {
        return false;
    }
    GameState& state = *game_;
    if (state.playerValues[sz(cell)] != 0) {
        recordEdit();
        clearValue(cell);
        return true;
    }
    if (state.notes[sz(cell)] != 0) {
        recordEdit();
        state.notes[sz(cell)] = 0;
        return true;
    }
    return false;
}

bool GameController::inputDigit(int digit) {
    if (!game_ || !game_->selected) {
        return false;
    }
    return notesMode_ ? toggleNote(*game_->selected, digit) : enterValue(*game_->selected, digit);
}

bool GameController::pressDigit(int digit) {
    if (!digitLock_) {
        return inputDigit(digit);
    }
    if (!isActive() || !isValidDigit(digit)) {
        return false;
    }
    lockedDigit_ = lockedDigit_ == digit ? 0 : digit;
    return true;
}

bool GameController::activateCell(int cell) {
    if (!selectCell(cell)) {
        return false;
    }
    if (lockedDigit_ == 0) {
        return true;
    }
    const bool hadPlaces = remaining(lockedDigit_) > 0;
    inputDigit(lockedDigit_);  // refuses clues and non-Active games itself
    if (hadPlaces && remaining(lockedDigit_) == 0) {
        for (int step = 1; step < kBoardSize; ++step) {
            const int next = (lockedDigit_ - 1 + step) % kBoardSize + 1;
            if (remaining(next) > 0) {
                lockedDigit_ = next;
                break;
            }
        }
    }
    return true;
}

bool GameController::noteCell(int cell) {
    return lockedDigit_ != 0 && selectCell(cell) && toggleNote(cell, lockedDigit_);
}

int GameController::highlightedDigit() const {
    if (lockedDigit_ != 0) {
        return lockedDigit_;
    }
    return game_ && game_->selected ? valueAt(*game_->selected) : 0;
}

CandidateMask GameController::playableDigits() const {
    if (!game_ || !game_->selected || valueAt(*game_->selected) != 0) {
        return kAllCandidates;
    }
    return candidates(currentBoard(), *game_->selected);
}

bool GameController::eraseSelected() {
    if (!game_ || !game_->selected) {
        return false;
    }
    return eraseCell(*game_->selected);
}

bool GameController::undo() {
    if (!isActive() || undo_.empty()) {
        return false;
    }
    hint_.reset();
    redo_.push_back(snapshot());
    restore(undo_.back());
    undo_.pop_back();
    return true;
}

bool GameController::redo() {
    if (!isActive() || redo_.empty()) {
        return false;
    }
    hint_.reset();
    undo_.push_back(snapshot());
    restore(redo_.back());
    redo_.pop_back();
    return true;
}

bool GameController::canUndo() const {
    return isActive() && !undo_.empty();
}

bool GameController::canRedo() const {
    return isActive() && !redo_.empty();
}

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

void GameController::startClock() {
    runningSince_ = now_();
    running_ = true;
}

void GameController::stopClock() {
    if (running_ && game_) {
        game_->elapsed += now_() - runningSince_;
    }
    running_ = false;
}

void GameController::finish(GameStatus status) {
    stopClock();
    game_->status = status;
}

std::chrono::steady_clock::duration GameController::elapsed() const {
    if (!game_) {
        return {};
    }
    return running_ ? game_->elapsed + (now_() - runningSince_) : game_->elapsed;
}

int GameController::remaining(int digit) const {
    int placed = 0;
    for (int cell = 0; cell < kCellCount; ++cell) {
        placed += valueAt(cell) == digit ? 1 : 0;
    }
    return std::max(0, 9 - placed);
}

bool GameController::isClue(int cell) const {
    return game_ && !game_->puzzle.isEmpty(cell);
}

int GameController::valueAt(int cell) const {
    if (!game_ || !isValidCell(cell)) {
        return 0;
    }
    return isClue(cell) ? game_->puzzle.at(cell) : game_->playerValues[sz(cell)];
}

Board GameController::currentBoard() const {
    Board board;
    for (int cell = 0; cell < kCellCount; ++cell) {
        board.set(cell, valueAt(cell));
    }
    return board;
}

bool GameController::isIncorrect(int cell) const {
    if (!game_ || !isValidCell(cell) || isClue(cell)) {
        return false;
    }
    const int value = game_->playerValues[sz(cell)];
    return value != 0 && value != game_->solution.at(cell);
}

std::bitset<kCellCount> GameController::conflicts() const {
    return findConflicts(currentBoard());
}

}  // namespace sudoku
