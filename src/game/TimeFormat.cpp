#include "game/TimeFormat.h"

#include <algorithm>
#include <cstdio>

namespace sudoku {

std::string formatElapsed(std::chrono::steady_clock::duration elapsed) {
    using namespace std::chrono;
    const long long total = std::max(0LL, static_cast<long long>(duration_cast<seconds>(elapsed).count()));
    const long long hours = total / 3600;
    const long long minutes = (total / 60) % 60;
    const long long seconds = total % 60;
    char text[32];
    if (hours > 0) {
        std::snprintf(text, sizeof text, "%lld:%02lld:%02lld", hours, minutes, seconds);
    } else {
        std::snprintf(text, sizeof text, "%lld:%02lld", minutes, seconds);
    }
    return text;
}

}  // namespace sudoku
