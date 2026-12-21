#include <algorithm>
#include <array>
#include <bitset>
#include <catch2/catch_test_macros.hpp>
#include <initializer_list>
#include <set>
#include <string>
#include <string_view>

#include "sudoku/SudokuBoard.h"

using namespace sudoku;

namespace {

// A valid completed grid, and the well-known partial puzzle whose solution it is.
constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";

Board parse(std::string_view text) {
    auto board = Board::fromString(text);
    REQUIRE(board.has_value());
    return *board;
}

std::bitset<kCellCount> cellsOf(std::initializer_list<int> cells) {
    std::bitset<kCellCount> bits;
    for (const int cell : cells) {
        bits.set(static_cast<std::size_t>(cell));
    }
    return bits;
}

}  // namespace

TEST_CASE("index helpers cover all 81 cells", "[board]") {
    std::array<int, kBoardSize> perRow{};
    std::array<int, kBoardSize> perCol{};
    std::array<int, kBoardSize> perBox{};
    for (int cell = 0; cell < kCellCount; ++cell) {
        const int row = rowOf(cell);
        const int col = colOf(cell);
        REQUIRE(row >= 0);
        REQUIRE(row < kBoardSize);
        REQUIRE(col >= 0);
        REQUIRE(col < kBoardSize);
        REQUIRE(cellIndex(row, col) == cell);
        REQUIRE(boxOf(cell) >= 0);
        REQUIRE(boxOf(cell) < kBoardSize);
        ++perRow[static_cast<std::size_t>(row)];
        ++perCol[static_cast<std::size_t>(col)];
        ++perBox[static_cast<std::size_t>(boxOf(cell))];
    }
    for (std::size_t unit = 0; unit < kBoardSize; ++unit) {
        REQUIRE(perRow[unit] == kBoardSize);
        REQUIRE(perCol[unit] == kBoardSize);
        REQUIRE(perBox[unit] == kBoardSize);
    }
}

TEST_CASE("index helpers at the boundaries", "[board]") {
    REQUIRE(rowOf(0) == 0);
    REQUIRE(colOf(0) == 0);
    REQUIRE(boxOf(0) == 0);
    REQUIRE(rowOf(8) == 0);
    REQUIRE(colOf(8) == 8);
    REQUIRE(boxOf(8) == 2);
    REQUIRE(rowOf(72) == 8);
    REQUIRE(colOf(72) == 0);
    REQUIRE(boxOf(72) == 6);
    REQUIRE(rowOf(80) == 8);
    REQUIRE(colOf(80) == 8);
    REQUIRE(boxOf(80) == 8);
    REQUIRE(boxOf(40) == 4);
    REQUIRE(boxOf(cellIndex(2, 2)) == 0);
    REQUIRE(boxOf(cellIndex(2, 3)) == 1);
    REQUIRE(boxOf(cellIndex(3, 2)) == 3);
}

TEST_CASE("every cell has exactly 20 distinct, symmetric peers", "[board]") {
    for (int cell = 0; cell < kCellCount; ++cell) {
        const PeerList& peers = peersOf(cell);
        const std::set<int> unique(peers.begin(), peers.end());
        REQUIRE(unique.size() == static_cast<std::size_t>(kPeerCount));
        REQUIRE(unique.count(cell) == 0);
        for (const int peer : peers) {
            REQUIRE(isValidCell(peer));
            const bool shares = rowOf(peer) == rowOf(cell) || colOf(peer) == colOf(cell) ||
                                boxOf(peer) == boxOf(cell);
            REQUIRE(shares);
            const PeerList& back = peersOf(peer);
            REQUIRE(std::find(back.begin(), back.end(), cell) != back.end());
        }
    }
}

TEST_CASE("digit masks and candidate counts", "[board]") {
    REQUIRE(digitMask(1) == 0x001);
    REQUIRE(digitMask(5) == 0x010);
    REQUIRE(digitMask(9) == 0x100);
    REQUIRE(digitMask(0) == 0);
    REQUIRE(digitMask(10) == 0);
    REQUIRE(digitMask(-1) == 0);
    REQUIRE(candidateCount(0) == 0);
    REQUIRE(candidateCount(kAllCandidates) == 9);
    REQUIRE(candidateCount(0x0B) == 3);
    REQUIRE(candidateCount(0xFE00) == 0);  // bits above the nine candidate bits are ignored
}

TEST_CASE("board parses and serializes", "[board]") {
    const Board board = parse(kPuzzle);
    REQUIRE(board.at(0) == 5);
    REQUIRE(board.at(2) == 0);
    REQUIRE(board.at(80) == 9);
    REQUIRE(board.toString() == kPuzzle);

    SECTION("dots are accepted as empty cells") {
        std::string dotted(kPuzzle);
        for (char& c : dotted) {
            if (c == '0') {
                c = '.';
            }
        }
        REQUIRE(parse(dotted) == board);
    }
    SECTION("an empty board round-trips") {
        const Board empty;
        REQUIRE(empty.toString() == std::string(kCellCount, '0'));
        REQUIRE(parse(empty.toString()) == empty);
    }
}

TEST_CASE("malformed board strings are rejected", "[board]") {
    REQUIRE_FALSE(Board::fromString("").has_value());
    REQUIRE_FALSE(Board::fromString(kSolved.substr(0, 80)).has_value());
    REQUIRE_FALSE(Board::fromString(std::string(kSolved) + "1").has_value());
    std::string bad(kSolved);
    bad[10] = 'x';
    REQUIRE_FALSE(Board::fromString(bad).has_value());
    bad[10] = ' ';
    REQUIRE_FALSE(Board::fromString(bad).has_value());
    bad[10] = '-';
    REQUIRE_FALSE(Board::fromString(bad).has_value());
}

TEST_CASE("out-of-range access is safe", "[board]") {
    Board board = parse(kPuzzle);
    const Board before = board;

    REQUIRE(board.at(-1) == 0);
    REQUIRE(board.at(81) == 0);
    REQUIRE(board.isEmpty(-1));
    REQUIRE_FALSE(board.set(-1, 5));
    REQUIRE_FALSE(board.set(81, 5));
    REQUIRE_FALSE(board.set(2, 10));
    REQUIRE_FALSE(board.set(2, -1));
    REQUIRE(board == before);

    REQUIRE(candidates(board, -1) == 0);
    REQUIRE(candidates(board, 81) == 0);
    REQUIRE_FALSE(hasConflictAt(board, -1));
    REQUIRE_FALSE(hasConflictAt(board, 81));

    REQUIRE(board.set(2, 4));
    REQUIRE(board.at(2) == 4);
    REQUIRE(board.set(2, 0));
    REQUIRE(board.isEmpty(2));
}

TEST_CASE("candidates exclude row, column and box values", "[board][candidates]") {
    const Board puzzle = parse(kPuzzle);
    // Cell 2 (row 0, col 2): row has {5,3,7}, column has {8}, box has {5,3,6,9,8} => {1,2,4}.
    REQUIRE(candidates(puzzle, 2) == (digitMask(1) | digitMask(2) | digitMask(4)));
    REQUIRE(candidates(puzzle, 0) == 0);  // filled cell

    const Board empty;
    for (int cell = 0; cell < kCellCount; ++cell) {
        REQUIRE(candidates(empty, cell) == kAllCandidates);
    }
}

TEST_CASE("clearing any cell of a solved board leaves exactly its digit", "[board][candidates]") {
    const Board solved = parse(kSolved);
    for (int cell = 0; cell < kCellCount; ++cell) {
        Board board = solved;
        board.set(cell, 0);
        REQUIRE(candidates(board, cell) == digitMask(solved.at(cell)));
    }
}

TEST_CASE("duplicates are detected in rows, columns and boxes", "[board][conflicts]") {
    Board board;
    REQUIRE_FALSE(hasConflicts(board));

    SECTION("row") {
        board.set(0, 5);
        board.set(8, 5);
        REQUIRE(findConflicts(board) == cellsOf({ 0, 8 }));
    }
    SECTION("column") {
        board.set(0, 5);
        board.set(72, 5);
        REQUIRE(findConflicts(board) == cellsOf({ 0, 72 }));
    }
    SECTION("box") {
        board.set(0, 5);
        board.set(cellIndex(2, 2), 5);  // different row and column, same box
        REQUIRE(findConflicts(board) == cellsOf({ 0, 20 }));
    }
    SECTION("same digit in unrelated cells is not a conflict") {
        board.set(0, 5);
        board.set(cellIndex(4, 4), 5);
        REQUIRE_FALSE(hasConflicts(board));
    }
    SECTION("different digits in the same unit are not a conflict") {
        board.set(0, 5);
        board.set(1, 6);
        REQUIRE_FALSE(hasConflicts(board));
    }
    SECTION("three equal digits flag all three") {
        board.set(0, 7);
        board.set(4, 7);
        board.set(8, 7);
        REQUIRE(findConflicts(board) == cellsOf({ 0, 4, 8 }));
    }
}

TEST_CASE("valid boards have no conflicts", "[board][conflicts]") {
    REQUIRE_FALSE(hasConflicts(parse(kPuzzle)));
    REQUIRE_FALSE(hasConflicts(parse(kSolved)));
    REQUIRE_FALSE(hasConflicts(Board{}));
}

TEST_CASE("isSolved performs full validation", "[board][validation]") {
    REQUIRE(isSolved(parse(kSolved)));

    SECTION("empty and partial boards are not solved") {
        REQUIRE_FALSE(isSolved(Board{}));
        REQUIRE_FALSE(isSolved(parse(kPuzzle)));
    }
    SECTION("a single empty cell is not solved") {
        for (int cell = 0; cell < kCellCount; ++cell) {
            Board board = parse(kSolved);
            board.set(cell, 0);
            REQUIRE_FALSE(isSolved(board));
        }
    }
    SECTION("swapping two digits in a row breaks columns and boxes") {
        Board board = parse(kSolved);
        const int a = board.at(0);
        board.set(0, board.at(1));
        board.set(1, a);
        REQUIRE(hasConflicts(board));
        REQUIRE_FALSE(isSolved(board));
    }
    SECTION("a full grid with a repeated digit is not solved") {
        Board board = parse(kSolved);
        board.set(0, board.at(1));
        REQUIRE_FALSE(isSolved(board));
    }
    SECTION("a full grid with valid rows but repeated columns is not solved") {
        // Every row is a permutation of 1..9, but the same row repeated nine times.
        std::string text;
        for (int row = 0; row < kBoardSize; ++row) {
            text += "123456789";
        }
        REQUIRE_FALSE(isSolved(parse(text)));
    }
}
