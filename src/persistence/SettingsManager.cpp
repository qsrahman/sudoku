#include "persistence/SettingsManager.h"

#include <nlohmann/json.hpp>

#include "persistence/FileIo.h"

namespace sudoku {

namespace {

using nlohmann::json;
constexpr int kSettingsVersion = 1;
constexpr int kMaxWindowExtent = 100000;  // pixels; rejects garbage, not real monitors

void readBool(const json& doc, const char* key, bool& target) {
    if (const auto it = doc.find(key); it != doc.end() && it->is_boolean()) {
        target = it->get<bool>();
    }
}

}  // namespace

StoredSettings SettingsManager::load() const {
    StoredSettings stored;
    const auto text = readTextFile(path_);
    if (!text) {
        preserve_ = !quarantineIfPresent(path_);
        return stored;
    }
    const json doc = json::parse(*text, nullptr, false);
    if (!doc.is_object() || doc.value("version", json()) != kSettingsVersion) {
        preserve_ = !quarantineFile(path_);
        return stored;
    }

    Settings& s = stored.settings;
    if (const auto it = doc.find("defaultDifficulty"); it != doc.end() && it->is_string()) {
        for (int d = 0; d < kDifficultyCount; ++d) {
            if (difficultyName(static_cast<Difficulty>(d)) == it->get<std::string>()) {
                s.defaultDifficulty = static_cast<Difficulty>(d);
            }
        }
    }
    if (const auto it = doc.find("theme"); it != doc.end() && it->is_string()) {
        const std::string name = it->get<std::string>();
        if (name == "light") {
            s.theme = Theme::Light;
        } else if (name == "dark") {
            s.theme = Theme::Dark;
        }  // "system" and anything unknown keep the default
    }
    readBool(doc, "highlightConflicts", s.highlightConflicts);
    readBool(doc, "checkIncorrect", s.checkIncorrect);
    readBool(doc, "removePeerNotes", s.removePeerNotes);
    readBool(doc, "showTimer", s.showTimer);
    readBool(doc, "confirmAbandon", s.confirmAbandon);
    if (const auto it = doc.find("mistakeLimit");
        it != doc.end() && it->is_number_integer() && it->get<long long>() >= 0 &&
        it->get<long long>() <= kMaxMistakeLimit) {
        s.mistakeLimit = it->get<int>();
    }

    if (const auto it = doc.find("window"); it != doc.end() && it->is_object()) {
        const auto field = [&](const char* key) -> std::optional<int> {
            const auto f = it->find(key);
            if (f == it->end() || !f->is_number_integer()) {
                return std::nullopt;
            }
            const auto value = f->get<long long>();
            if (value < -kMaxWindowExtent || value > kMaxWindowExtent) {
                return std::nullopt;
            }
            return static_cast<int>(value);
        };
        const auto x = field("x");
        const auto y = field("y");
        const auto w = field("width");
        const auto h = field("height");
        if (x && y && w && h && *w > 0 && *h > 0) {
            stored.window = WindowGeometry{ *x, *y, *w, *h };
        }
    }
    return stored;
}

bool SettingsManager::save(const StoredSettings& stored) const {
    if (preserve_) {
        return false;
    }
    const Settings& s = stored.settings;
    json doc;
    doc["version"] = kSettingsVersion;
    doc["theme"] = s.theme == Theme::Light ? "light" : s.theme == Theme::Dark ? "dark" : "system";
    doc["defaultDifficulty"] = std::string(difficultyName(s.defaultDifficulty));
    doc["highlightConflicts"] = s.highlightConflicts;
    doc["checkIncorrect"] = s.checkIncorrect;
    doc["mistakeLimit"] = s.mistakeLimit;
    doc["removePeerNotes"] = s.removePeerNotes;
    doc["showTimer"] = s.showTimer;
    doc["confirmAbandon"] = s.confirmAbandon;
    if (stored.window) {
        doc["window"] = { { "x", stored.window->x },
                          { "y", stored.window->y },
                          { "width", stored.window->width },
                          { "height", stored.window->height } };
    }
    return writeTextFileAtomically(path_, doc.dump(2));
}

}  // namespace sudoku
