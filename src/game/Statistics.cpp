#include "game/Statistics.h"

#include <algorithm>

namespace sudoku {

Statistics computeStatistics(std::span<const GameRecord> records, bool gameInProgress) {
    Statistics stats;
    std::array<std::chrono::milliseconds, kDifficultyCount> timeSums{};
    int streak = 0;

    for (const GameRecord& record : records) {
        DifficultyStats& level = stats.byDifficulty[static_cast<std::size_t>(record.difficulty)];
        ++level.played;
        stats.totalMistakes += record.mistakes;
        stats.totalHints += record.hints;

        switch (record.outcome) {
            case GameOutcome::Completed:
                ++stats.completed;
                ++level.completed;
                stats.completedPlayTime += record.elapsed;
                timeSums[static_cast<std::size_t>(record.difficulty)] += record.elapsed;
                level.bestTime = level.bestTime ? std::min(*level.bestTime, record.elapsed) : record.elapsed;
                stats.longestStreak = std::max(stats.longestStreak, ++streak);
                break;
            case GameOutcome::Failed:
                ++stats.failed;
                streak = 0;
                break;
            case GameOutcome::Abandoned:
                ++stats.abandoned;
                streak = 0;
                break;
        }
    }
    stats.currentStreak = streak;
    stats.started = static_cast<int>(records.size()) + (gameInProgress ? 1 : 0);

    for (std::size_t i = 0; i < stats.byDifficulty.size(); ++i) {
        DifficultyStats& level = stats.byDifficulty[i];
        if (level.completed > 0) {
            level.averageTime = timeSums[i] / level.completed;
        }
    }
    return stats;
}

std::optional<std::chrono::milliseconds> bestTime(std::span<const GameRecord> records, Difficulty difficulty) {
    std::optional<std::chrono::milliseconds> best;
    for (const GameRecord& record : records) {
        if (record.outcome == GameOutcome::Completed && record.difficulty == difficulty) {
            best = best ? std::min(*best, record.elapsed) : record.elapsed;
        }
    }
    return best;
}

}  // namespace sudoku
