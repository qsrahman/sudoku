#include "persistence/SaveManager.h"

#include <nlohmann/json.hpp>

#include "persistence/FileIo.h"
#include "persistence/JsonFields.h"

namespace sudoku {

namespace {

using nlohmann::json;
constexpr int kSaveVersion = 1;

std::optional<Difficulty> difficultyFromName(const std::string& name) {
    for (int d = 0; d < kDifficultyCount; ++d) {
        if (difficultyName(static_cast<Difficulty>(d)) == name) {
            return static_cast<Difficulty>(d);
        }
    }
    return std::nullopt;
}

template <typename T, std::size_t N>
std::optional<std::array<T, N>> arrayFromJson(const json& value) {
    if (!value.is_array() || value.size() != N) {
        return std::nullopt;
    }
    std::array<T, N> result{};
    for (std::size_t i = 0; i < N; ++i) {
        if (!value[i].is_number_integer()) {
            return std::nullopt;
        }
        const auto number = value[i].get<long long>();
        if (number < 0 || number > 0x1FF) {  // values are 0-9 or 9-bit masks
            return std::nullopt;
        }
        result[i] = static_cast<T>(number);
    }
    return result;
}

}  // namespace

bool SaveManager::save(const GameState& state) const {
    if (preserve_) {
        return false;
    }
    json doc;
    doc["version"] = kSaveVersion;
    doc["difficulty"] = std::string(difficultyName(state.difficulty));
    doc["puzzle"] = state.puzzle.toString();
    doc["solution"] = state.solution.toString();
    doc["playerValues"] = std::vector<int>(state.playerValues.begin(), state.playerValues.end());
    doc["notes"] = std::vector<int>(state.notes.begin(), state.notes.end());
    doc["countedMistakes"] = std::vector<int>(state.countedMistakes.begin(), state.countedMistakes.end());
    doc["selected"] = state.selected ? json(*state.selected) : json(nullptr);
    doc["elapsedMs"] = std::chrono::duration_cast<std::chrono::milliseconds>(state.elapsed).count();
    doc["mistakes"] = state.mistakes;
    doc["hints"] = state.hints;
    doc["status"] = state.status == GameStatus::Paused ? "paused" : "active";
    return writeTextFileAtomically(path_, doc.dump(2));
}

std::optional<GameState> SaveManager::load() const {
    const auto text = readTextFile(path_);
    if (!text) {
        preserve_ = !quarantineIfPresent(path_);
        return std::nullopt;
    }
    const auto fail = [this]() -> std::optional<GameState> {
        quarantine();
        return std::nullopt;
    };

    try {
        const json doc = json::parse(*text);
        if (!doc.is_object() || doc.value("version", json()) != kSaveVersion) {
            return fail();
        }
        GameState state;
        const auto difficulty = difficultyFromName(doc.at("difficulty").get<std::string>());
        const auto puzzle = Board::fromString(doc.at("puzzle").get<std::string>());
        const auto solution = Board::fromString(doc.at("solution").get<std::string>());
        const auto values = arrayFromJson<std::uint8_t, kCellCount>(doc.at("playerValues"));
        const auto notes = arrayFromJson<CandidateMask, kCellCount>(doc.at("notes"));
        const auto counted = arrayFromJson<CandidateMask, kCellCount>(doc.at("countedMistakes"));
        if (!difficulty || !puzzle || !solution || !values || !notes || !counted) {
            return fail();
        }
        state.difficulty = *difficulty;
        state.puzzle = *puzzle;
        state.solution = *solution;
        state.playerValues = *values;
        state.notes = *notes;
        state.countedMistakes = *counted;
        if (const json& selected = doc.at("selected"); !selected.is_null()) {
            const auto cell = integerInRange(selected, 0, kCellCount - 1);
            if (!cell) {
                return fail();
            }
            state.selected = static_cast<int>(*cell);
        }
        const auto elapsedMs = integerInRange(doc.at("elapsedMs"), 0, kMaxElapsedMs);
        const auto mistakes = integerInRange(doc.at("mistakes"), 0, kMaxCount);
        const auto hints = integerInRange(doc.at("hints"), 0, kMaxCount);
        if (!elapsedMs || !mistakes || !hints) {
            return fail();
        }
        state.elapsed = std::chrono::milliseconds(*elapsedMs);
        state.mistakes = static_cast<int>(*mistakes);
        state.hints = static_cast<int>(*hints);
        const std::string status = doc.at("status").get<std::string>();
        if (status != "active" && status != "paused") {
            return fail();
        }
        state.status = status == "paused" ? GameStatus::Paused : GameStatus::Active;
        return state;
    } catch (const json::exception&) {  // malformed JSON, missing key or wrong type
        return fail();
    }
}

void SaveManager::quarantine() const {
    preserve_ = !quarantineFile(path_);
}

void SaveManager::clear() const {
    if (preserve_) {
        return;
    }
    std::error_code ec;
    std::filesystem::remove(path_, ec);
}

}  // namespace sudoku
