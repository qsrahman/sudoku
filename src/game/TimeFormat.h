#pragma once

#include <chrono>
#include <string>

namespace sudoku {

// "m:ss" below one hour, "h:mm:ss" from one hour up. Negative durations show as zero.
std::string formatElapsed(std::chrono::steady_clock::duration elapsed);

}  // namespace sudoku
