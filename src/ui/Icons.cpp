#include "ui/Icons.h"

#include <string>

namespace sudoku::ui {

namespace {

// macOS only fits a bitmap inside a button's bezel from about this size up.
constexpr int kIconDip = 20;

// SVG icon bodies: 24x24, stroked.
constexpr const char* kStatsIcon = "<path d='M5 20v-8 M12 20V4 M19 20v-12'/>";
constexpr const char* kSettingsIcon =  // a gear
    "<path d='M19.3 10.3 L21.9 10.6 L21.9 13.4 L19.3 13.7 L18.4 16.0 L20.0 18.0 L18.0 20.0 L16.0 18.4 L13.7 19"
    ".3 L13.4 21.9 L10.6 21.9 L10.3 19.3 L8.0 18.4 L6.0 20.0 L4.0 18.0 L5.6 16.0 L4.7 13.7 L2.1 13.4 "
    "L2.1 10.6 L4.7 10.3 L5.6 8.0 L4.0 6.0 L6.0 4.0 L8.0 5.6 L10.3 4.7 L10.6 2.1 L13.4 2.1 L13.7 4.7 "
    "L16.0 5.6 L18.0 4.0 L20.0 6.0 L18.4 8.0z'/><circle cx='12' cy='12' r='3'/>";
constexpr const char* kPauseIcon = "<path d='M8 5v14 M16 5v14'/>";
constexpr const char* kPlayIcon = "<path d='M7 4l12 8-12 8z'/>";
constexpr const char* kUndoIcon = "<path d='M9 14L4 9l5-5 M4 9h10a6 6 0 0 1 0 12h-3'/>";
constexpr const char* kEraseIcon = "<path d='M4 15l9-9 6 6-7 7H8z M10 9l6 6 M12 19h8'/>";
constexpr const char* kNotesIcon = "<path d='M4 20l1-4L16 5l3 3L8 19z M14 7l3 3'/>";
constexpr const char* kHintIcon =
    "<path d='M9 18h6 M10 21h4 M12 3a6 6 0 0 0-4 10c1 1 1 2 1 2h6s0-1 1-2a6 6 0 0 0-4-10z'/>";

const char* bodyOf(Icon icon) {
    switch (icon) {
        case Icon::Stats: return kStatsIcon;
        case Icon::Settings: return kSettingsIcon;
        case Icon::Pause: return kPauseIcon;
        case Icon::Play: return kPlayIcon;
        case Icon::Undo: return kUndoIcon;
        case Icon::Erase: return kEraseIcon;
        case Icon::Notes: return kNotesIcon;
        case Icon::Hint: return kHintIcon;
    }
    return "";
}

}  // namespace

wxBitmapBundle makeIcon(Icon icon, const wxColour& colour, const wxWindow& window, bool filled) {
    const std::string hex = colour.GetAsString(wxC2S_HTML_SYNTAX).ToStdString();
    const std::string svg =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='" + (filled ? hex : "none") +
        "' stroke='" + hex +
        "' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>" + bodyOf(icon) + "</svg>";
    return wxBitmapBundle::FromSVG(svg.c_str(), window.FromDIP(wxSize(kIconDip, kIconDip)));
}

}  // namespace sudoku::ui
