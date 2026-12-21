#pragma once

#include <array>
#include <chrono>
#include <optional>
#include <span>

#include "sudoku/DifficultyEvaluator.h"

namespace sudoku {

enum class GameOutcome { Completed, Failed, Abandoned };

// One finished game, as stored in completed-games.json.
struct GameRecord {
    GameOutcome outcome = GameOutcome::Completed;
    Difficulty difficulty = Difficulty::Easy;
    std::chrono::milliseconds elapsed{};
    int mistakes = 0;
    int hints = 0;

    bool operator==(const GameRecord&) const = default;
};

struct DifficultyStats {
    int played = 0;  // records of any outcome
    int completed = 0;
    std::optional<std::chrono::milliseconds> bestTime;     // completed games only
    std::optional<std::chrono::milliseconds> averageTime;  // completed games only
};

struct Statistics {
    std::array<DifficultyStats, kDifficultyCount> byDifficulty{};
    int started = 0;  // records plus the game in progress, if any
    int completed = 0;
    int failed = 0;
    int abandoned = 0;
    std::chrono::milliseconds completedPlayTime{};
    int totalMistakes = 0;
    int totalHints = 0;
    int currentStreak = 0;  // consecutive completed games ending at the newest record
    int longestStreak = 0;
};

// Derives every figure from the records, which must be in chronological order. Only completed games extend
// a winning streak; failed and abandoned games reset it.
Statistics computeStatistics(std::span<const GameRecord> records, bool gameInProgress);

// The best completed time for a difficulty, or nullopt if it has no completed game.
std::optional<std::chrono::milliseconds> bestTime(std::span<const GameRecord> records, Difficulty difficulty);

}  // namespace sudoku
