#pragma once

#include <optional>

#include <filesystem>

#include <nlohmann/json.hpp>

#include "persistence/FileIo.h"

namespace sudoku {

inline constexpr long long kMaxElapsedMs = 1000LL * 60 * 60 * 24 * 365;  // a year: anything larger is corrupt
inline constexpr long long kMaxCount = 1000000;                          // mistakes, hints

// The value as an integer in [min, max]; nullopt for any other number or type. Guards against get<int>(),
// which silently truncates fractions, converts booleans and wraps large values.
inline std::optional<long long> integerInRange(const nlohmann::json& value, long long min, long long max) {
    if (!value.is_number_integer()) {
        return std::nullopt;
    }
    const auto number = value.get<long long>();
    if (number < min || number > max) {
        return std::nullopt;
    }
    return number;
}

// Loads `path` as a JSON object whose "version" is `version`. A missing file gives nullopt and is left alone. A
// file that is unreadable, malformed or of another version is moved aside, then gives nullopt. `preserve` is
// set to whether the caller may write the path: false when such a file could not be moved aside.
inline std::optional<nlohmann::json> loadVersionedJson(const std::filesystem::path& path, int version,
                                                       bool& preserve) {
    const auto text = readTextFile(path);
    if (!text) {
        preserve = !quarantineIfPresent(path);
        return std::nullopt;
    }
    nlohmann::json doc = nlohmann::json::parse(*text, nullptr, false);
    if (!doc.is_object() || doc.value("version", nlohmann::json()) != version) {
        preserve = !quarantineFile(path);
        return std::nullopt;
    }
    return doc;
}

}  // namespace sudoku
