#pragma once

#include <optional>

#include <nlohmann/json.hpp>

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

}  // namespace sudoku
