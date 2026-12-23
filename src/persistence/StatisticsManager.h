#pragma once

#include <filesystem>
#include <vector>

#include "game/Statistics.h"

namespace sudoku {

// Owns saves/completed-games.json, the single source of truth for statistics. The records are loaded once and
// kept in chronological order; aggregates are computed from them (computeStatistics), never stored.
class StatisticsManager {
public:
    // Loads the log. Records that are invalid are skipped, after the file is copied to `<name>.corrupt`; an
    // unreadable file is moved aside and the log starts empty.
    explicit StatisticsManager(std::filesystem::path directory);

    // Adds a record and rewrites the file. Returns false if the write failed; the record stays in memory for
    // this run either way.
    bool append(const GameRecord& record);
    // Deletes every record and the file. Returns false if the file could not be removed.
    bool reset();

    const std::vector<GameRecord>& records() const { return records_; }
    Statistics statistics(bool gameInProgress) const { return computeStatistics(records_, gameInProgress); }

    const std::filesystem::path& path() const { return path_; }

private:
    bool write() const;

    std::filesystem::path path_;
    std::vector<GameRecord> records_;
    bool preserve_ = false;  // a corrupt log could not be moved aside: never overwrite it
};

}  // namespace sudoku
