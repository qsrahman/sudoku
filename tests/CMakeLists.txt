# Engine, game and persistence tests link sudoku_core only; they must never link wxWidgets.
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(sudoku_tests
    test_smoke.cpp
    test_board.cpp
    test_board_view.cpp
    test_solver.cpp
    test_difficulty.cpp
    test_generator.cpp
    test_game_lifecycle.cpp
    test_game_editing.cpp
    test_game_rules.cpp
    test_game_hints.cpp
    test_game_input.cpp
    test_game_session.cpp
    test_persistence.cpp)
target_link_libraries(sudoku_tests PRIVATE sudoku_core Catch2::Catch2WithMain)
sudoku_enable_warnings(sudoku_tests)

catch_discover_tests(sudoku_tests)
