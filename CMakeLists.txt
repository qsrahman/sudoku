cmake_minimum_required(VERSION 3.27)  # 3.27 provides the wxWidgets::wxWidgets imported target

project(Sudoku VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(SUDOKU_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
if(SUDOKU_SANITIZE)
    # Before the dependencies, so everything built here is instrumented.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# --- Dependencies -----------------------------------------------------------
# Versions are pinned explicitly; update deliberately and record them in README.md.
include(FetchContent)

FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.12.0
    GIT_SHALLOW    TRUE)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.16.1
    GIT_SHALLOW    TRUE)

FetchContent_MakeAvailable(nlohmann_json Catch2)

# wxWidgets is an external system dependency; it is never fetched or built here.
find_package(wxWidgets 3.4 REQUIRED COMPONENTS core base)

# --- Warnings (applied to project targets only) ------------------------------
function(sudoku_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    endif()
endfunction()

# --- sudoku_core: engine, game controller, persistence (no wxWidgets) ----------
add_library(sudoku_core STATIC
    src/sudoku/AppInfo.cpp
    src/sudoku/SudokuBoard.cpp
    src/sudoku/SudokuSolver.cpp
    src/sudoku/DifficultyEvaluator.cpp
    src/sudoku/PuzzleGenerator.cpp
    src/game/GameController.cpp
    src/game/GameSession.cpp
    src/game/TimeFormat.cpp
    src/game/Statistics.cpp
    src/persistence/FileIo.cpp
    src/persistence/SaveManager.cpp
    src/persistence/SettingsManager.cpp
    src/persistence/StatisticsManager.cpp)
target_include_directories(sudoku_core PUBLIC src)
target_compile_definitions(sudoku_core PRIVATE SUDOKU_VERSION="${PROJECT_VERSION}")
target_link_libraries(sudoku_core PUBLIC nlohmann_json::nlohmann_json)
sudoku_enable_warnings(sudoku_core)

# --- sudoku: the wxWidgets application ----------------------------------------
add_executable(sudoku WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/app/SudokuApp.cpp
    src/app/MainFrame.cpp
    src/app/GenerationWorker.cpp
    src/ui/FlatButton.cpp
    src/ui/GamePanel.cpp
    src/ui/SudokuBoardPanel.cpp
    src/ui/GameDialogs.cpp
    src/ui/SettingsDialog.cpp
    src/ui/StatisticsDialog.cpp)
target_link_libraries(sudoku PRIVATE sudoku_core wxWidgets::wxWidgets)
sudoku_enable_warnings(sudoku)

# --- Tests ---------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)
