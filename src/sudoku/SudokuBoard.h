#pragma once

#include <array>
#include <bit>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sudoku {

inline constexpr int kBoardSize = 9;
inline constexpr int kBoxSize = 3;
inline constexpr int kCellCount = kBoardSize * kBoardSize;
inline constexpr int kPeerCount = 20;  // 8 in the row + 8 in the column + 4 more in the box

// A candidate set is a 9-bit mask: bit (d - 1) is set when digit d (1..9) is a candidate, so bit 0 is
// digit 1 and bit 8 is digit 9. Only the low nine bits are ever used.
using CandidateMask = std::uint16_t;
inline constexpr CandidateMask kAllCandidates = 0x1FF;

// An int index (cell, row, digit - 1) as a container index.
constexpr std::size_t sz(int index) noexcept {
    return static_cast<std::size_t>(index);
}

constexpr bool isValidCell(int cell) noexcept {
    return cell >= 0 && cell < kCellCount;
}

constexpr bool isValidDigit(int digit) noexcept {
    return digit >= 1 && digit <= kBoardSize;
}

// Returns the single-bit mask for a digit, or 0 when the argument is not a digit in 1..9.
constexpr CandidateMask digitMask(int digit) noexcept {
    return isValidDigit(digit) ? static_cast<CandidateMask>(1u << (digit - 1)) : CandidateMask{ 0 };
}

constexpr int candidateCount(CandidateMask mask) noexcept {
    return std::popcount(static_cast<unsigned>(mask & kAllCandidates));
}

// Index helpers. Cells are numbered 0..80 in row-major order. The cell/row/column arguments must be in
// range; use isValidCell() first when the value comes from outside the engine.
constexpr int cellIndex(int row, int col) noexcept {
    return row * kBoardSize + col;
}

constexpr int rowOf(int cell) noexcept {
    return cell / kBoardSize;
}

constexpr int colOf(int cell) noexcept {
    return cell % kBoardSize;
}

// Boxes are numbered 0..8 in row-major order.
constexpr int boxOf(int cell) noexcept {
    return (rowOf(cell) / kBoxSize) * kBoxSize + colOf(cell) / kBoxSize;
}

using PeerList = std::array<int, kPeerCount>;

namespace detail {

constexpr std::array<PeerList, kCellCount> makePeers() noexcept {
    std::array<PeerList, kCellCount> table{};
    for (int cell = 0; cell < kCellCount; ++cell) {
        std::size_t count = 0;
        for (int other = 0; other < kCellCount; ++other) {
            const bool shares = rowOf(other) == rowOf(cell) || colOf(other) == colOf(cell) ||
                                boxOf(other) == boxOf(cell);
            if (other != cell && shares) {
                table[sz(cell)][count++] = other;
            }
        }
    }
    return table;
}

}  // namespace detail

inline constexpr std::array<PeerList, kCellCount> kPeers = detail::makePeers();

// The 20 cells sharing a row, column or box with `cell` (never including `cell`). `cell` must be valid.
constexpr const PeerList& peersOf(int cell) noexcept {
    return kPeers[sz(cell)];
}

// An 81-cell grid of digits; 0 means empty. The board stores values only: it does not enforce Sudoku
// rules when a value is set, so a board may be invalid (contain conflicts). Use the free functions below
// to check it.
class Board {
public:
    Board() = default;

    // Parses exactly 81 characters: '1'..'9' for digits, '0' or '.' for empty cells. Returns nullopt for
    // any other length or character.
    static std::optional<Board> fromString(std::string_view text);

    // 81 characters, '0' for empty cells.
    std::string toString() const;

    // The value at `cell`, or 0 if `cell` is out of range.
    int at(int cell) const noexcept {
        return isValidCell(cell) ? cells_[sz(cell)] : 0;
    }

    bool isEmpty(int cell) const noexcept { return at(cell) == 0; }

    // Sets a cell to 0 (empty) or a digit 1..9. Returns false and leaves the board unchanged if the cell
    // or value is out of range.
    bool set(int cell, int value) noexcept;

    const std::array<std::uint8_t, kCellCount>& cells() const noexcept { return cells_; }

    bool operator==(const Board&) const = default;

private:
    std::array<std::uint8_t, kCellCount> cells_{};
};

// Digits that could still be placed in an empty cell without repeating a digit in its row, column or
// box. Returns 0 for a filled or out-of-range cell. A non-empty candidate set does not imply that the
// puzzle is solvable or unique.
CandidateMask candidates(const Board& board, int cell);

// True when the cell holds a digit that also appears in one of its peers.
bool hasConflictAt(const Board& board, int cell);

// Every filled cell that shares its digit with a peer (both cells of a duplicate pair are flagged).
std::bitset<kCellCount> findConflicts(const Board& board);

bool hasConflicts(const Board& board);

// Full validation of a finished board: every cell is filled and each row, column and box contains the
// digits 1..9 exactly once.
bool isSolved(const Board& board);

}  // namespace sudoku
