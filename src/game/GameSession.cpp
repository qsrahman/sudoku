#include "game/GameSession.h"

namespace sudoku {

GameSession::GameSession(const std::filesystem::path& directory, GameController::NowFn now)
    : controller_(std::move(now)), saves_(directory), log_(directory) {}

bool GameSession::unfinished() const {
    const auto& game = controller_.game();
    return game && (game->status == GameStatus::Active || game->status == GameStatus::Paused);
}

bool GameSession::restore() {
    const auto saved = saves_.load();
    if (!saved) {
        return false;
    }
    if (!controller_.loadGame(*saved)) {
        saves_.quarantine();  // keep it; the next game would otherwise overwrite it
        return false;
    }
    lastStatus_ = GameStatus::Paused;
    lastSaved_ = controller_.game();
    return true;
}

bool GameSession::start(const GeneratedPuzzle& puzzle) {
    std::optional<GameRecord> abandoned;
    if (unfinished()) {
        abandoned = makeRecord(GameOutcome::Abandoned);  // taken before the old game is gone
    }
    if (!controller_.startGame(puzzle)) {
        return false;
    }
    if (abandoned) {
        record(*abandoned);
    }
    controller_.clearSelection();
    lastStatus_ = GameStatus::Active;
    write(true);
    return true;
}

std::optional<GameSession::Finished> GameSession::sync() {
    const auto& game = controller_.game();
    if (!game) {
        return std::nullopt;
    }
    if (game->status != lastStatus_) {
        lastStatus_ = game->status;
        if (game->status == GameStatus::Completed || game->status == GameStatus::Failed) {
            const bool completed = game->status == GameStatus::Completed;
            Finished finished{ game->status, std::nullopt };
            if (completed) {
                finished.previousBest = bestTime(log_.records(), game->difficulty);
            }
            record(makeRecord(completed ? GameOutcome::Completed : GameOutcome::Failed));
            saves_.clear();
            lastSaved_.reset();
            return finished;
        }
    }
    write(false);
    return std::nullopt;
}

void GameSession::write(bool force) {
    if (!unfinished()) {
        return;
    }
    const GameState& game = *controller_.game();
    // Selection moves are not worth a write; everything that defines the game's progress is.
    const bool unchanged = lastSaved_ && lastSaved_->playerValues == game.playerValues &&
                           lastSaved_->notes == game.notes && lastSaved_->status == game.status &&
                           lastSaved_->mistakes == game.mistakes && lastSaved_->hints == game.hints &&
                           lastSaved_->puzzle == game.puzzle;
    if (unchanged && !force) {
        return;
    }
    GameState state = game;
    state.elapsed = controller_.elapsed();
    const bool written = saves_.save(state);
    if (written) {
        lastSaved_ = state;
    }
    report(written);
}

void GameSession::record(const GameRecord& record) {
    report(log_.append(record));
}

GameRecord GameSession::makeRecord(GameOutcome outcome) const {
    const GameState& game = *controller_.game();
    return { outcome, game.difficulty,
             std::chrono::duration_cast<std::chrono::milliseconds>(controller_.elapsed()), game.mistakes,
             game.hints };
}

void GameSession::report(bool written) const {
    if (!written && onWriteFailure_) {
        onWriteFailure_();
    }
}

}  // namespace sudoku
