#pragma once

#include <wx/colour.h>

// Every colour and board metric used by the custom-drawn UI lives here, so paint code contains no literals.
// Lengths are in device-independent pixels; multiply through FromDIP() when drawing.
namespace sudoku::ui {

struct Palette {
    wxColour boardBackground;
    wxColour gridThin;
    wxColour gridThick;
    wxColour clueText;
    wxColour playerText;
    wxColour notesText;
    wxColour selectedFill;
    wxColour selectionBorder;
    wxColour matchFill;
    wxColour peerFill;
    wxColour warning;      // conflicts and incorrect entries
    wxColour warningFill;
    wxColour overlayText;
    wxColour focusRing;
    wxColour hintFill;
    wxColour hintBorder;
    wxColour windowBackground;  // only applied when the user forces Light or Dark
    wxColour text;
};

inline Palette lightPalette() {
    Palette p;
    p.boardBackground = wxColour(253, 252, 250);
    p.gridThin = wxColour(211, 208, 202);
    p.gridThick = wxColour(58, 56, 52);
    p.clueText = wxColour(31, 30, 28);
    p.playerText = wxColour(37, 99, 186);
    p.notesText = wxColour(116, 113, 106);
    p.selectedFill = wxColour(187, 211, 247);
    p.selectionBorder = wxColour(37, 99, 186);
    p.matchFill = wxColour(214, 228, 250);
    p.peerFill = wxColour(237, 241, 247);
    p.warning = wxColour(192, 57, 43);
    p.warningFill = wxColour(251, 227, 224);
    p.overlayText = wxColour(80, 78, 74);
    p.focusRing = wxColour(37, 99, 186);
    p.hintFill = wxColour(255, 233, 168);
    p.hintBorder = wxColour(176, 118, 0);
    p.windowBackground = wxColour(246, 245, 242);
    p.text = wxColour(31, 30, 28);
    return p;
}

inline Palette darkPalette() {
    Palette p;
    p.boardBackground = wxColour(30, 31, 34);
    p.gridThin = wxColour(72, 74, 80);
    p.gridThick = wxColour(200, 200, 205);
    p.clueText = wxColour(236, 236, 238);
    p.playerText = wxColour(125, 175, 255);
    p.notesText = wxColour(152, 154, 162);
    p.selectedFill = wxColour(48, 80, 132);
    p.selectionBorder = wxColour(125, 175, 255);
    p.matchFill = wxColour(40, 58, 92);
    p.peerFill = wxColour(41, 43, 50);
    p.warning = wxColour(255, 125, 115);
    p.warningFill = wxColour(78, 38, 38);
    p.overlayText = wxColour(190, 190, 196);
    p.focusRing = wxColour(125, 175, 255);
    p.hintFill = wxColour(86, 68, 22);
    p.hintBorder = wxColour(240, 190, 80);
    p.windowBackground = wxColour(36, 37, 41);
    p.text = wxColour(232, 232, 235);
    return p;
}

struct BoardMetrics {
    static constexpr double thinLine = 1.0;
    static constexpr double thickLine = 2.5;
    static constexpr double selectionBorder = 2.5;
    static constexpr double conflictBorder = 1.5;
    static constexpr double focusRing = 2.0;
    static constexpr int margin = 6;            // space around the board for the focus ring
    static constexpr double valueFontRatio = 0.58;  // of the cell side
    static constexpr double noteFontRatio = 0.23;
    static constexpr double markFontRatio = 0.26;
};

}  // namespace sudoku::ui
