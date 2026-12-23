#include "sudoku/SudokuSolver.h"

#include <array>
#include <bit>

namespace sudoku {

namespace {

// Search state: the grid plus, for every row, column and box, the set of digits already placed in it.
// A cell's candidates are the digits missing from all three of its units.
class Search {
   public:
    // Precondition: `board` has no conflicts, so the unit masks below never see a repeated digit.
    explicit Search(const Board& board) : cells_(board.cells()) {
        for (int cell = 0; cell < kCellCount; ++cell) {
            const int digit = cells_[static_cast<std::size_t>(cell)];
            if (digit != 0) {
                mark(cell, digitMask(digit));
            }
        }
    }

    // Runs until `limit` solutions are found or the search space is exhausted. Remembers the first
    // solution. Returns the number found (never more than `limit`).
    std::size_t run(std::size_t limit) {
        limit_ = limit;
        found_ = 0;
        if (limit_ > 0) {
            descend();
        }
        return found_;
    }

    const std::optional<Board>& firstSolution() const { return first_; }

   private:
    CandidateMask available(int cell) const {
        const CandidateMask used = static_cast<CandidateMask>(
            rows_[idx(rowOf(cell))] | cols_[idx(colOf(cell))] | boxes_[idx(boxOf(cell))]);
        return static_cast<CandidateMask>(kAllCandidates & ~used);
    }

    // Adds or removes a digit from the unit masks (XOR works because a digit is never in a unit twice).
    void mark(int cell, CandidateMask bit) {
        rows_[idx(rowOf(cell))] ^= bit;
        cols_[idx(colOf(cell))] ^= bit;
        boxes_[idx(boxOf(cell))] ^= bit;
    }

    static std::size_t idx(int i) { return static_cast<std::size_t>(i); }

    void descend() {
        // MRV: pick the empty cell with the fewest candidates; stop early on a dead end or a single
        // candidate, since neither can be beaten.
        int best = -1;
        CandidateMask bestMask = 0;
        int bestCount = kBoardSize + 1;
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (cells_[idx(cell)] != 0) {
                continue;
            }
            const CandidateMask mask = available(cell);
            const int count = candidateCount(mask);
            if (count < bestCount) {
                best = cell;
                bestMask = mask;
                bestCount = count;
                if (count <= 1) {
                    break;
                }
            }
        }

        if (best < 0) {  // no empty cell left: the grid is a solution
            if (found_ == 0) {
                Board solved;
                for (int cell = 0; cell < kCellCount; ++cell) {
                    solved.set(cell, cells_[idx(cell)]);
                }
                first_ = solved;
            }
            ++found_;
            return;
        }

        for (CandidateMask remaining = bestMask; remaining != 0 && found_ < limit_;
             remaining = static_cast<CandidateMask>(remaining & (remaining - 1))) {
            const CandidateMask bit = static_cast<CandidateMask>(remaining & -remaining);
            cells_[idx(best)] = static_cast<std::uint8_t>(std::countr_zero(bit) + 1);
            mark(best, bit);
            descend();
            mark(best, bit);
            cells_[idx(best)] = 0;
        }
    }

    std::array<std::uint8_t, kCellCount> cells_;
    std::array<CandidateMask, kBoardSize> rows_{};
    std::array<CandidateMask, kBoardSize> cols_{};
    std::array<CandidateMask, kBoardSize> boxes_{};
    std::size_t limit_ = 0;
    std::size_t found_ = 0;
    std::optional<Board> first_;
};

}  // namespace

std::size_t countSolutions(const Board& board, std::size_t limit) {
    if (hasConflicts(board)) {
        return 0;
    }
    return Search(board).run(limit);
}

std::optional<Board> solve(const Board& board) {
    if (hasConflicts(board)) {
        return std::nullopt;
    }
    Search search(board);
    if (search.run(1) == 0) {
        return std::nullopt;
    }
    return search.firstSolution();
}

std::optional<Board> solveUnique(const Board& board) {
    if (hasConflicts(board)) {
        return std::nullopt;
    }
    Search search(board);
    if (search.run(2) != 1) {
        return std::nullopt;
    }
    return search.firstSolution();
}

}  // namespace sudoku
