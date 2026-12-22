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
    wxColour windowBackground;
    wxColour text;
    // The panel's own buttons.
    wxColour controlFill;
    wxColour controlBorder;
    wxColour controlText;
    wxColour mutedFill;  // secondary buttons
    wxColour mutedText;  // captions and disabled buttons
    wxColour accent;     // digits, switched-on toggles, focus
    wxColour accentText;
    wxColour primaryFill;  // the one main action
    wxColour primaryText;
};

inline Palette lightPalette() {
    Palette p;
    p.boardBackground = wxColour(255, 255, 255);
    p.gridThin = wxColour(223, 227, 234);
    p.gridThick = wxColour(74, 81, 99);
    p.clueText = wxColour(23, 26, 33);
    p.playerText = wxColour(36, 86, 201);
    p.notesText = wxColour(91, 99, 117);
    p.selectedFill = wxColour(185, 204, 246);
    p.selectionBorder = wxColour(36, 86, 201);
    p.matchFill = wxColour(207, 220, 247);
    p.peerFill = wxColour(238, 243, 251);
    p.warning = wxColour(168, 50, 0);
    p.warningFill = wxColour(253, 229, 218);
    p.overlayText = wxColour(74, 81, 99);
    p.focusRing = wxColour(36, 86, 201);
    p.hintFill = wxColour(255, 233, 168);
    p.hintBorder = wxColour(143, 95, 0);
    p.windowBackground = wxColour(246, 247, 249);
    p.text = wxColour(23, 26, 33);
    p.controlFill = wxColour(255, 255, 255);
    p.controlBorder = wxColour(223, 227, 234);
    p.controlText = wxColour(48, 54, 69);
    p.mutedFill = wxColour(236, 239, 244);
    p.mutedText = wxColour(91, 99, 117);
    p.accent = wxColour(36, 86, 201);
    p.accentText = wxColour(255, 255, 255);
    p.primaryFill = wxColour(23, 26, 33);
    p.primaryText = wxColour(255, 255, 255);
    return p;
}

inline Palette darkPalette() {
    Palette p;
    p.boardBackground = wxColour(30, 33, 42);
    p.gridThin = wxColour(52, 57, 72);
    p.gridThick = wxColour(139, 147, 168);
    p.clueText = wxColour(238, 240, 246);
    p.playerText = wxColour(141, 180, 255);
    p.notesText = wxColour(154, 163, 184);
    p.selectedFill = wxColour(53, 80, 143);
    p.selectionBorder = wxColour(141, 180, 255);
    p.matchFill = wxColour(44, 63, 110);
    p.peerFill = wxColour(38, 44, 59);
    p.warning = wxColour(255, 157, 122);
    p.warningFill = wxColour(74, 42, 34);
    p.overlayText = wxColour(195, 203, 221);
    p.focusRing = wxColour(141, 180, 255);
    p.hintFill = wxColour(86, 68, 22);
    p.hintBorder = wxColour(240, 190, 80);
    p.windowBackground = wxColour(22, 24, 30);
    p.text = wxColour(238, 240, 246);
    p.controlFill = wxColour(35, 39, 52);
    p.controlBorder = wxColour(52, 57, 72);
    p.controlText = wxColour(223, 227, 238);
    p.mutedFill = wxColour(42, 47, 61);
    p.mutedText = wxColour(154, 163, 184);
    p.accent = wxColour(141, 180, 255);
    p.accentText = wxColour(16, 20, 32);
    p.primaryFill = wxColour(238, 240, 246);
    p.primaryText = wxColour(22, 24, 30);
    return p;
}

struct BoardMetrics {
    static constexpr double thinLine = 1.0;
    static constexpr double thickLine = 2.0;
    static constexpr double selectionBorder = 2.5;
    static constexpr double conflictBorder = 1.5;
    static constexpr double focusRing = 2.0;
    static constexpr int cornerRadius = 10;
    static constexpr int margin = 6;            // space around the board for the focus ring
    static constexpr double valueFontRatio = 0.58;  // of the cell side
    static constexpr double noteFontRatio = 0.23;
    static constexpr double markFontRatio = 0.26;
};

}  // namespace sudoku::ui
