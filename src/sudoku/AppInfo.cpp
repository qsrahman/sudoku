#include "sudoku/AppInfo.h"

namespace sudoku {

std::string_view appName() {
    return "Sudoku";
}

std::string_view appVersion() {
    return SUDOKU_VERSION;
}

}  // namespace sudoku
