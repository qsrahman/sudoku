#include "sudoku/SudokuBoard.h"

namespace sudoku {

std::optional<Board> Board::fromString(std::string_view text) {
    if (text.size() != static_cast<std::size_t>(kCellCount)) {
        return std::nullopt;
    }
    Board board;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c >= '1' && c <= '9') {
            board.cells_[i] = static_cast<std::uint8_t>(c - '0');
        } else if (c != '0' && c != '.') {
            return std::nullopt;
        }
    }
    return board;
}

std::string Board::toString() const {
    std::string text;
    text.reserve(kCellCount);
    for (const std::uint8_t value : cells_) {
        text.push_back(static_cast<char>('0' + value));
    }
    return text;
}

bool Board::set(int cell, int value) noexcept {
    if (!isValidCell(cell) || value < 0 || value > kBoardSize) {
        return false;
    }
    cells_[static_cast<std::size_t>(cell)] = static_cast<std::uint8_t>(value);
    return true;
}

CandidateMask candidates(const Board& board, int cell) {
    if (!isValidCell(cell) || !board.isEmpty(cell)) {
        return 0;
    }
    CandidateMask used = 0;
    for (const int peer : peersOf(cell)) {
        used = static_cast<CandidateMask>(used | digitMask(board.at(peer)));
    }
    return static_cast<CandidateMask>(kAllCandidates & ~used);
}

bool hasConflictAt(const Board& board, int cell) {
    const int value = board.at(cell);
    if (value == 0) {
        return false;
    }
    for (const int peer : peersOf(cell)) {
        if (board.at(peer) == value) {
            return true;
        }
    }
    return false;
}

std::bitset<kCellCount> findConflicts(const Board& board) {
    std::bitset<kCellCount> conflicts;
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (hasConflictAt(board, cell)) {
            conflicts.set(static_cast<std::size_t>(cell));
        }
    }
    return conflicts;
}

bool hasConflicts(const Board& board) {
    return findConflicts(board).any();
}

bool isSolved(const Board& board) {
    // Collect the digits seen in each of the 9 rows, 9 columns and 9 boxes. An empty cell contributes
    // no bit, so any unit that is not exactly {1..9} (missing or repeated digit) fails the check.
    std::array<CandidateMask, kBoardSize> rows{};
    std::array<CandidateMask, kBoardSize> cols{};
    std::array<CandidateMask, kBoardSize> boxes{};
    for (int cell = 0; cell < kCellCount; ++cell) {
        const CandidateMask bit = digitMask(board.at(cell));
        if (bit == 0) {
            return false;
        }
        auto& row = rows[static_cast<std::size_t>(rowOf(cell))];
        auto& col = cols[static_cast<std::size_t>(colOf(cell))];
        auto& box = boxes[static_cast<std::size_t>(boxOf(cell))];
        if ((row & bit) != 0 || (col & bit) != 0 || (box & bit) != 0) {
            return false;
        }
        row = static_cast<CandidateMask>(row | bit);
        col = static_cast<CandidateMask>(col | bit);
        box = static_cast<CandidateMask>(box | bit);
    }
    return true;  // 81 cells, no digit repeated in any unit => every unit holds 1..9 exactly once
}

}  // namespace sudoku
