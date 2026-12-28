#include "game_fixture.h"

TEST_CASE("startGame validates the puzzle", "[game]") {
    FakeClock clock;
    GameController game(clock.fn());
    REQUIRE_FALSE(game.hasGame());

    SECTION("accepts a valid puzzle and starts clean") {
        REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Hard));
        const GameState& s = *game.game();
        REQUIRE(s.status == GameStatus::Active);
        REQUIRE(s.difficulty == Difficulty::Hard);
        REQUIRE(s.mistakes == 0);
        REQUIRE(s.hints == 0);
        REQUIRE_FALSE(s.selected.has_value());
        REQUIRE(game.elapsed() == 0s);
        REQUIRE_FALSE(game.canUndo());
    }
    SECTION("accepts a generated puzzle") {
        GeneratorOptions options;
        options.seed = 3;
        const auto generated = generatePuzzle(Difficulty::Easy, options);
        REQUIRE(generated.has_value());
        REQUIRE(game.startGame(*generated));
        REQUIRE(game.game()->difficulty == Difficulty::Easy);
    }
    SECTION("rejects a solution that is not a valid grid") {
        Board bad = parse(kSolved);
        bad.set(0, 1);
        REQUIRE_FALSE(game.startGame(parse(kPuzzle), bad, Difficulty::Easy));
        REQUIRE_FALSE(game.hasGame());
    }
    SECTION("rejects a solution that disagrees with the clues") {
        Board puzzle = parse(kPuzzle);
        puzzle.set(kCell, 9);  // a clue the solution does not contain
        REQUIRE_FALSE(game.startGame(puzzle, parse(kSolved), Difficulty::Easy));
    }
    SECTION("rejects a puzzle with several solutions") {
        Board puzzle = parse(kSolved);
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (puzzle.at(cell) == 1 || puzzle.at(cell) == 2) {
                puzzle.set(cell, 0);
            }
        }
        REQUIRE_FALSE(game.startGame(puzzle, parse(kSolved), Difficulty::Easy));
    }
    SECTION("rejects an already completed puzzle") {
        REQUIRE_FALSE(game.startGame(parse(kSolved), parse(kSolved), Difficulty::Easy));
    }
    SECTION("a failed start leaves the current game alone") {
        REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE(game.enterValue(kCell, 4));
        Board bad = parse(kSolved);
        bad.set(0, 1);
        REQUIRE_FALSE(game.startGame(parse(kPuzzle), bad, Difficulty::Easy));
        REQUIRE(game.valueAt(kCell) == 4);
    }
}

TEST_CASE("every operation is refused without a game", "[game]") {
    GameController game;
    REQUIRE_FALSE(game.enterValue(kCell, 4));
    REQUIRE_FALSE(game.toggleNote(kCell, 4));
    REQUIRE_FALSE(game.eraseCell(kCell));
    REQUIRE_FALSE(game.inputDigit(4));
    REQUIRE_FALSE(game.eraseSelected());
    REQUIRE_FALSE(game.selectCell(kCell));
    REQUIRE_FALSE(game.moveSelection(1, 0));
    REQUIRE_FALSE(game.undo());
    REQUIRE_FALSE(game.redo());
    REQUIRE_FALSE(game.pause());
    REQUIRE_FALSE(game.resume());
    REQUIRE_FALSE(game.restart());
    REQUIRE(game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(game.elapsed() == 0s);
}

TEST_CASE("original clues are immutable", "[game]") {
    Fixture f;
    REQUIRE(f.game.isClue(kClue));
    const Board before = f.game.currentBoard();

    REQUIRE_FALSE(f.game.enterValue(kClue, 9));
    REQUIRE_FALSE(f.game.enterValue(kClue, f.game.valueAt(kClue)));  // not even the same digit
    REQUIRE_FALSE(f.game.toggleNote(kClue, 9));
    REQUIRE_FALSE(f.game.eraseCell(kClue));
    f.game.selectCell(kClue);
    REQUIRE_FALSE(f.game.inputDigit(9));
    REQUIRE_FALSE(f.game.eraseSelected());

    REQUIRE(f.game.currentBoard() == before);
    REQUIRE(f.state().mistakes == 0);
    REQUIRE_FALSE(f.game.canUndo());
}

TEST_CASE("restart resets progress but keeps the puzzle", "[game]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);
    f.game.enterValue(kCell, wrong);
    f.game.toggleNote(3, 2);
    f.game.requestHint();
    f.game.selectCell(kCell);
    f.clock.advance(30s);

    REQUIRE(f.game.restart());
    REQUIRE(f.game.currentBoard() == parse(kPuzzle));
    REQUIRE(f.state().notes[3] == 0);
    REQUIRE(f.state().mistakes == 0);
    REQUIRE(f.state().hints == 0);
    REQUIRE_FALSE(f.state().selected.has_value());
    REQUIRE(f.state().difficulty == Difficulty::Medium);

    // The counted-wrong-entries memory is reset too: the same wrong entry counts again.
    f.game.enterValue(kCell, wrong);
    REQUIRE(f.state().mistakes == 1);
}

TEST_CASE("selection stays on the board", "[game][selection]") {
    Fixture f;
    REQUIRE_FALSE(f.state().selected.has_value());

    SECTION("arrow keys with no selection start at the first cell") {
        REQUIRE(f.game.moveSelection(1, 0));
        REQUIRE(f.state().selected == 0);
    }
    SECTION("movement is clamped at every edge") {
        f.game.selectCell(0);
        f.game.moveSelection(-1, 0);
        REQUIRE(f.state().selected == 0);
        f.game.moveSelection(0, -1);
        REQUIRE(f.state().selected == 0);
        f.game.selectCell(80);
        f.game.moveSelection(1, 0);
        REQUIRE(f.state().selected == 80);
        f.game.moveSelection(0, 1);
        REQUIRE(f.state().selected == 80);
        f.game.selectCell(8);
        f.game.moveSelection(0, 1);
        REQUIRE(f.state().selected == 8);  // does not wrap to the next row
        f.game.moveSelection(1, 0);
        REQUIRE(f.state().selected == 17);
    }
    SECTION("invalid cells are rejected") {
        REQUIRE_FALSE(f.game.selectCell(-1));
        REQUIRE_FALSE(f.game.selectCell(81));
        REQUIRE_FALSE(f.state().selected.has_value());
    }
    SECTION("selection can be cleared and clues can be selected") {
        REQUIRE(f.game.selectCell(kClue));
        f.game.clearSelection();
        REQUIRE_FALSE(f.state().selected.has_value());
    }
}

TEST_CASE("pause toggles and reveal is offered only where it would change something", "[game]") {
    Fixture f;
    REQUIRE_FALSE(f.game.canReveal());  // nothing selected
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE_FALSE(f.game.canReveal());
    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.canReveal());
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.game.canReveal());

    REQUIRE(f.game.togglePause());
    REQUIRE(f.state().status == GameStatus::Paused);
    REQUIRE_FALSE(f.game.canReveal());
    REQUIRE(f.game.togglePause());
    REQUIRE(f.state().status == GameStatus::Active);

    REQUIRE(f.game.revealSelected());
    REQUIRE_FALSE(f.game.canReveal());
}
