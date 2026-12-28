cmake_minimum_required(VERSION 3.27)  # 3.27 provides the wxWidgets::wxWidgets imported target

project(Sudoku VERSION 0.2.6 LANGUAGES CXX)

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
    src/sudoku/SudokuBoard.cpp
    src/sudoku/SudokuSolver.cpp
    src/sudoku/DifficultyEvaluator.cpp
    src/sudoku/DeductionText.cpp
    src/sudoku/PuzzleGenerator.cpp
    src/game/GameController.cpp
    src/game/GameControllerHints.cpp
    src/game/BoardView.cpp
    src/game/GameSession.cpp
    src/game/TimeFormat.cpp
    src/game/Statistics.cpp
    src/persistence/FileIo.cpp
    src/persistence/SaveManager.cpp
    src/persistence/SettingsManager.cpp
    src/persistence/StatisticsManager.cpp)
target_include_directories(sudoku_core PUBLIC src)
target_link_libraries(sudoku_core PUBLIC nlohmann_json::nlohmann_json)
sudoku_enable_warnings(sudoku_core)

# --- sudoku: the wxWidgets application ----------------------------------------
add_executable(sudoku WIN32 MACOSX_BUNDLE
    src/app/SudokuApp.cpp
    src/app/MainFrame.cpp
    src/app/MainFrameMenus.cpp
    src/app/GenerationWorker.cpp
    src/ui/GamePanel.cpp
    src/ui/GamePanelControls.cpp
    src/ui/Icons.cpp
    src/ui/SudokuBoardPanel.cpp
    src/ui/GameDialogs.cpp
    src/ui/SettingsDialog.cpp
    src/ui/StatisticsDialog.cpp)
target_compile_definitions(sudoku PRIVATE SUDOKU_VERSION="${PROJECT_VERSION}")
target_link_libraries(sudoku PRIVATE sudoku_core wxWidgets::wxWidgets)
sudoku_enable_warnings(sudoku)

# --- macOS bundle and disk image (release script: scripts/package-macos.sh) -------
if(APPLE)
    target_sources(sudoku PRIVATE resources/sudoku.icns)
    set_source_files_properties(resources/sudoku.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(sudoku PROPERTIES
        OUTPUT_NAME Sudoku
        MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/resources/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Sudoku"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.qsrahman.sudoku"
        MACOSX_BUNDLE_ICON_FILE "sudoku.icns"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")

    # Everything is in the "app" component, which keeps the fetched dependencies' own install rules out.
    install(TARGETS sudoku BUNDLE DESTINATION . COMPONENT app)
    install(FILES LICENSE resources/THIRD-PARTY-NOTICES.txt DESTINATION . COMPONENT app)
    # An ad-hoc signature over the whole bundle. Without an Apple Developer ID it cannot be notarized.
    install(CODE "execute_process(COMMAND codesign --force --sign - \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/Sudoku.app\"
                                  COMMAND_ERROR_IS_FATAL ANY)" COMPONENT app)

    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_PACKAGE_FILE_NAME "Sudoku-${PROJECT_VERSION}-macos-arm64")
    set(CPACK_STRIP_FILES TRUE)
    set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};Sudoku;app;/")
    include(CPack)
endif()

# --- Tests ---------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)
