#pragma once

// Sizes shared by the files that make up GamePanel (device-independent pixels).

namespace sudoku::ui {

constexpr int kStackedControlsHeightDip = 288;  // the controls' height when they sit below the board (no hint shown)
constexpr int kColumnWidthDip = 276;            // their width when they sit beside it
constexpr int kSpacingDip = 12;
constexpr int kGapDip = 8;

}  // namespace sudoku::ui
