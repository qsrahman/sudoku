#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>

#include "game/GameController.h"
#include "game/Statistics.h"
#include "persistence/SaveManager.h"
#include "persistence/StatisticsManager.h"

namespace sudoku {

// A game as it lives across runs: the controller plus the saved game and the log of finished games. Decides
// when to write the save and when a game counts as completed, failed or abandoned.
//
// Make moves on controller(), then call sync(). Replace the game only through start(), never
// controller().startGame(), so that an unfinished game is recorded.
class GameSession {
public:
    // Returned once, by the sync() that sees the game end.
    struct Finished {
        GameStatus status;  // Completed or Failed
        std::optional<std::chrono::milliseconds> previousBest;  // Completed only: best time before this game
    };

    // Reads the game log from `directory`; the saved game is read by restore().
    explicit GameSession(const std::filesystem::path& directory, GameController::NowFn now = {});

    GameController& controller() { return controller_; }
    const GameController& controller() const { return controller_; }

    // Called each time the saved game or the log could not be written.
    void setWriteFailureHandler(std::function<void()> handler) { onWriteFailure_ = std::move(handler); }

    bool unfinished() const;  // there is a game, Active or Paused

    // Loads the saved game, paused. False if there is none, or it was rejected (then it is moved aside).
    bool restore();
    // Replaces the game, recording an unfinished one as abandoned. False, changing nothing, if the puzzle is
    // unusable.
    bool start(const GeneratedPuzzle& puzzle);
    // Call after anything that may have changed the game. Logs a game that has just ended and removes its
    // save; otherwise saves if values, notes, status or counters changed.
    std::optional<Finished> sync();
    // Saves an unfinished game even if unchanged, to bring the stored elapsed time up to date.
    void save() { write(true); }

    Statistics statistics() const { return log_.statistics(unfinished()); }
    bool resetStatistics() { return log_.reset(); }

private:
    void write(bool force);
    void record(const GameRecord& record);
    GameRecord makeRecord(GameOutcome outcome) const;
    void report(bool written) const;

    GameController controller_;
    SaveManager saves_;
    StatisticsManager log_;
    std::function<void()> onWriteFailure_;
    std::optional<GameState> lastSaved_;
    GameStatus lastStatus_ = GameStatus::Active;  // as of the last sync, so an ending is logged once
};

}  // namespace sudoku
