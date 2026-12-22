#pragma once

#include <chrono>
#include <filesystem>
#include <random>
#include <string>

#include "game/GameController.h"

// A fresh scratch directory that is removed afterwards.
struct TempDir {
    std::filesystem::path path;
    TempDir() {
        path = std::filesystem::temp_directory_path() /
               ("sudoku-test-" + std::to_string(std::random_device{}()));
        std::filesystem::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

// A manually advanced monotonic clock.
struct FakeClock {
    std::chrono::steady_clock::time_point now{};
    void advance(std::chrono::steady_clock::duration d) { now += d; }
    sudoku::GameController::NowFn fn() {
        return [this] { return now; };
    }
};
