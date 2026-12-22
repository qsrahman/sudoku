#pragma once

#include <filesystem>
#include <optional>

#include "game/Settings.h"

namespace sudoku {

// Window placement, in screen pixels, remembered between runs.
struct WindowGeometry {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    bool operator==(const WindowGeometry&) const = default;
};

struct StoredSettings {
    Settings settings;
    std::optional<WindowGeometry> window;
};

// Stores settings.json. Loading never fails: a missing or unreadable file gives the defaults, and a field
// that is missing or invalid falls back to its own default without affecting the others.
class SettingsManager {
public:
    explicit SettingsManager(std::filesystem::path directory) : path_(std::move(directory) / "settings.json") {}

    StoredSettings load() const;
    bool save(const StoredSettings& stored) const;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
    mutable bool preserve_ = false;  // a corrupt file could not be moved aside: never overwrite it
};

}  // namespace sudoku
