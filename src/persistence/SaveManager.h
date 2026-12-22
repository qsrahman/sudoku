#pragma once

#include <filesystem>
#include <optional>

#include "game/GameState.h"

namespace sudoku {

// Stores the game in progress as versioned JSON (saves/current-game.json). Only the game itself is stored:
// no undo history, selection pixels or highlights. Loading returns a parsed state; the controller still
// validates it before use (GameController::loadGame).
class SaveManager {
public:
    explicit SaveManager(std::filesystem::path directory) : path_(std::move(directory) / "current-game.json") {}

    // Saves an Active or Paused game; `state.elapsed` must already hold the up-to-date elapsed time.
    // Returns false if the write failed (the previous save is then untouched).
    bool save(const GameState& state) const;
    // Missing file: nullopt. Unreadable, malformed or unsupported file: moved aside, then nullopt.
    std::optional<GameState> load() const;
    void clear() const;
    // Moves the save aside, for one that parsed but that the controller refused, so it is not overwritten.
    void quarantine() const;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
    mutable bool preserve_ = false;  // a rejected save could not be moved aside: never write or delete it
};

}  // namespace sudoku
