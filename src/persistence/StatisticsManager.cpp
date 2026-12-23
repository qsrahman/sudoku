#include "persistence/StatisticsManager.h"

#include <nlohmann/json.hpp>

#include "persistence/FileIo.h"
#include "persistence/JsonFields.h"

namespace sudoku {

namespace {

using nlohmann::json;
constexpr int kLogVersion = 1;

const char* outcomeName(GameOutcome outcome) {
    switch (outcome) {
        case GameOutcome::Completed: return "completed";
        case GameOutcome::Failed: return "failed";
        case GameOutcome::Abandoned: return "abandoned";
    }
    return "abandoned";
}

std::optional<GameRecord> recordFromJson(const json& value) {
    if (!value.is_object()) {
        return std::nullopt;
    }
    GameRecord record;
    const auto outcome = value.find("outcome");
    const auto difficulty = value.find("difficulty");
    if (outcome == value.end() || !outcome->is_string() || difficulty == value.end() || !difficulty->is_string()) {
        return std::nullopt;
    }
    const std::string outcomeText = outcome->get<std::string>();
    if (outcomeText == "completed") {
        record.outcome = GameOutcome::Completed;
    } else if (outcomeText == "failed") {
        record.outcome = GameOutcome::Failed;
    } else if (outcomeText == "abandoned") {
        record.outcome = GameOutcome::Abandoned;
    } else {
        return std::nullopt;
    }
    bool knownDifficulty = false;
    for (int d = 0; d < kDifficultyCount; ++d) {
        if (difficultyName(static_cast<Difficulty>(d)) == difficulty->get<std::string>()) {
            record.difficulty = static_cast<Difficulty>(d);
            knownDifficulty = true;
        }
    }
    const auto field = [&](const char* key, long long max) {
        const auto it = value.find(key);
        return it == value.end() ? std::nullopt : integerInRange(*it, 0, max);
    };
    const auto elapsedMs = field("elapsedMs", kMaxElapsedMs);
    const auto mistakes = field("mistakes", kMaxCount);
    const auto hints = field("hints", kMaxCount);
    if (!knownDifficulty || !elapsedMs || !mistakes || !hints) {
        return std::nullopt;
    }
    record.elapsed = std::chrono::milliseconds(*elapsedMs);
    record.mistakes = static_cast<int>(*mistakes);
    record.hints = static_cast<int>(*hints);
    return record;
}

}  // namespace

StatisticsManager::StatisticsManager(std::filesystem::path directory)
    : path_(std::move(directory) / "completed-games.json") {
    const auto text = readTextFile(path_);
    if (!text) {
        preserve_ = !quarantineIfPresent(path_);
        return;
    }
    const json doc = json::parse(*text, nullptr, false);
    if (!doc.is_object() || doc.value("version", json()) != kLogVersion || !doc.contains("games") ||
        !doc["games"].is_array()) {
        preserve_ = !quarantineFile(path_);
        return;
    }
    bool skipped = false;
    for (const json& entry : doc["games"]) {
        if (const auto record = recordFromJson(entry)) {
            records_.push_back(*record);
        } else {
            skipped = true;
        }
    }
    if (skipped) {
        preserve_ = !backUpFile(path_);  // the next write drops the skipped records
    }
}

bool StatisticsManager::write() const {
    if (preserve_) {
        return false;
    }
    json games = json::array();
    for (const GameRecord& record : records_) {
        games.push_back({ { "outcome", outcomeName(record.outcome) },
                          { "difficulty", std::string(difficultyName(record.difficulty)) },
                          { "elapsedMs", record.elapsed.count() },
                          { "mistakes", record.mistakes },
                          { "hints", record.hints } });
    }
    json doc;
    doc["version"] = kLogVersion;
    doc["games"] = std::move(games);
    return writeTextFileAtomically(path_, doc.dump(2));
}

bool StatisticsManager::append(const GameRecord& record) {
    records_.push_back(record);
    return write();
}

bool StatisticsManager::reset() {
    records_.clear();
    std::error_code ec;
    std::filesystem::remove(path_, ec);
    if (!ec) {
        preserve_ = false;  // the user chose to delete it
    }
    return !ec;
}

}  // namespace sudoku
