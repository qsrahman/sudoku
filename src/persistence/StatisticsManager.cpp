#include "persistence/StatisticsManager.h"

#include <nlohmann/json.hpp>

#include "persistence/FileIo.h"

namespace sudoku {

namespace {

using nlohmann::json;
constexpr int kLogVersion = 1;
constexpr long long kMaxElapsedMs = 1000LL * 60 * 60 * 24 * 365;  // a year: anything larger is corrupt
constexpr long long kMaxCount = 1000000;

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
    const auto elapsed = value.find("elapsedMs");
    const auto mistakes = value.find("mistakes");
    const auto hints = value.find("hints");
    if (outcome == value.end() || !outcome->is_string() || difficulty == value.end() || !difficulty->is_string() ||
        elapsed == value.end() || !elapsed->is_number_integer() || mistakes == value.end() ||
        !mistakes->is_number_integer() || hints == value.end() || !hints->is_number_integer()) {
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
    const auto elapsedMs = elapsed->get<long long>();
    const auto mistakeCount = mistakes->get<long long>();
    const auto hintCount = hints->get<long long>();
    if (!knownDifficulty || elapsedMs < 0 || elapsedMs > kMaxElapsedMs || mistakeCount < 0 ||
        mistakeCount > kMaxCount || hintCount < 0 || hintCount > kMaxCount) {
        return std::nullopt;
    }
    record.elapsed = std::chrono::milliseconds(elapsedMs);
    record.mistakes = static_cast<int>(mistakeCount);
    record.hints = static_cast<int>(hintCount);
    return record;
}

}  // namespace

StatisticsManager::StatisticsManager(std::filesystem::path directory)
    : path_(std::move(directory) / "completed-games.json") {
    const auto text = readTextFile(path_);
    if (!text) {
        return;
    }
    const json doc = json::parse(*text, nullptr, false);
    if (!doc.is_object() || doc.value("version", json()) != kLogVersion || !doc.contains("games") ||
        !doc["games"].is_array()) {
        preserve_ = !quarantineFile(path_);
        return;
    }
    for (const json& entry : doc["games"]) {
        if (const auto record = recordFromJson(entry)) {
            records_.push_back(*record);
        }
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
