#include "game_fixture.h"

TEST_CASE("mistakes are counted once per wrong entry", "[game][mistakes]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);

    SECTION("a correct entry is not a mistake") {
        f.game.enterValue(kCell, f.solutionAt(kCell));
        REQUIRE(f.state().mistakes == 0);
    }
    SECTION("a wrong entry counts once") {
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("clearing and re-entering the same wrong digit does not count again") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, wrong);  // clears
        f.game.enterValue(kCell, wrong);
        f.game.eraseCell(kCell);
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("a different wrong digit is a new mistake") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, f.wrongFor(kCell, 1));
        REQUIRE(f.state().mistakes == 2);
    }
    SECTION("replacing a wrong digit with the correct one keeps the count") {
        f.game.enterValue(kCell, wrong);
        f.game.enterValue(kCell, f.solutionAt(kCell));
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("undo and redo never change the count") {
        f.game.enterValue(kCell, wrong);
        f.game.undo();
        REQUIRE(f.state().mistakes == 1);
        f.game.redo();
        REQUIRE(f.state().mistakes == 1);
        f.game.undo();
        f.game.enterValue(kCell, wrong);  // same wrong entry again after undo
        REQUIRE(f.state().mistakes == 1);
    }
    SECTION("the same digit in another cell is its own mistake") {
        f.game.enterValue(kCell, wrong);
        const int other = 3;
        f.game.enterValue(other, f.wrongFor(other));
        REQUIRE(f.state().mistakes == 2);
    }
    SECTION("notes and erasing never count") {
        f.game.toggleNote(kCell, wrong);
        f.game.eraseCell(kCell);
        REQUIRE(f.state().mistakes == 0);
    }
}

TEST_CASE("rule conflicts and incorrect entries are distinct", "[game][mistakes]") {
    Fixture f;
    const int wrong = f.wrongFor(kCell);  // 1 is wrong for cell 2 and does not clash with its peers
    REQUIRE(wrong == 1);

    SECTION("wrong but conflict-free") {
        f.game.enterValue(kCell, wrong);
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().none());
    }
    SECTION("conflicting and wrong") {
        f.game.enterValue(kCell, 5);  // a 5 already sits at cell 0 in the same row
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().test(kCell));
        REQUIRE(f.game.conflicts().test(kClue));
        REQUIRE_FALSE(f.game.isIncorrect(kClue));
    }
    SECTION("a correct entry can be flagged because another entry is wrong") {
        f.game.enterValue(kCell, wrong);  // wrong 1 in row 0
        f.game.enterValue(7, 1);          // the correct 1 for cell 7, same row
        REQUIRE_FALSE(f.game.isIncorrect(7));
        REQUIRE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().test(7));
        REQUIRE(f.game.conflicts().test(kCell));
    }
    SECTION("a correct, unclashing entry is neither") {
        f.game.enterValue(kCell, 4);
        REQUIRE_FALSE(f.game.isIncorrect(kCell));
        REQUIRE(f.game.conflicts().none());
    }
}

TEST_CASE("the mistake limit fails the game without deleting progress", "[game][mistakes]") {
    Fixture f;
    GameRules rules;
    rules.mistakeLimit = 2;
    f.game.setRules(rules);

    f.game.enterValue(kCell, f.wrongFor(kCell));  // first mistake
    REQUIRE(f.state().status == GameStatus::Active);
    f.game.enterValue(3, f.wrongFor(3));  // second mistake reaches the limit
    REQUIRE(f.state().mistakes == 2);
    REQUIRE(f.state().status == GameStatus::Failed);

    // Progress stays on the board, but the board is now read-only.
    REQUIRE(f.game.valueAt(kCell) == f.wrongFor(kCell));
    REQUIRE(f.game.valueAt(3) == f.wrongFor(3));
    REQUIRE_FALSE(f.game.enterValue(7, 1));
    REQUIRE_FALSE(f.game.toggleNote(7, 1));
    REQUIRE_FALSE(f.game.eraseCell(kCell));
    REQUIRE_FALSE(f.game.undo());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE_FALSE(f.game.pause());

    SECTION("retry restarts the same puzzle") {
        REQUIRE(f.game.restart());
        REQUIRE(f.state().status == GameStatus::Active);
        REQUIRE(f.state().mistakes == 0);
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.game.currentBoard() == parse(kPuzzle));
    }
}

TEST_CASE("unlimited mistakes never fail the game", "[game][mistakes]") {
    Fixture f;  // default rules: limit 0
    int mistakes = 0;
    for (int cell = 2; cell < 9; ++cell) {
        if (!f.game.isClue(cell)) {
            f.game.enterValue(cell, f.wrongFor(cell));
            ++mistakes;
        }
    }
    REQUIRE(f.state().mistakes == mistakes);
    REQUIRE(f.state().status == GameStatus::Active);
}

TEST_CASE("the clock counts only active time", "[game][timer]") {
    Fixture f;
    REQUIRE(f.game.elapsed() == 0s);

    f.clock.advance(10s);
    REQUIRE(f.game.elapsed() == 10s);

    REQUIRE(f.game.pause());
    REQUIRE(f.state().status == GameStatus::Paused);
    f.clock.advance(100s);
    REQUIRE(f.game.elapsed() == 10s);

    REQUIRE(f.game.resume());
    f.clock.advance(5s);
    REQUIRE(f.game.elapsed() == 15s);

    SECTION("pausing and resuming repeatedly loses nothing") {
        for (int i = 0; i < 100; ++i) {
            f.game.pause();
            f.clock.advance(1s);
            f.game.resume();
            f.clock.advance(1ms);
        }
        REQUIRE(f.game.elapsed() == 15s + 100ms);
    }
    SECTION("pause and resume only apply in the right states") {
        REQUIRE_FALSE(f.game.resume());
        REQUIRE(f.game.pause());
        REQUIRE_FALSE(f.game.pause());
    }
    SECTION("edits are refused while paused") {
        f.game.pause();
        REQUIRE_FALSE(f.game.enterValue(kCell, 4));
        REQUIRE_FALSE(f.game.toggleNote(kCell, 4));
        REQUIRE_FALSE(f.game.undo());
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.game.selectCell(kCell));  // selection is not an edit
    }
    SECTION("restart zeroes the clock and runs it again") {
        f.game.restart();
        REQUIRE(f.game.elapsed() == 0s);
        f.clock.advance(3s);
        REQUIRE(f.game.elapsed() == 3s);
    }
    SECTION("a new game starts at zero") {
        REQUIRE(f.game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE(f.game.elapsed() == 0s);
    }
}

TEST_CASE("completion requires the whole board to be correct", "[game][completion]") {
    Fixture f;

    SECTION("a full board with a wrong cell is not complete") {
        f.fillEverythingCorrectly(kCell);
        f.game.enterValue(kCell, f.wrongFor(kCell));
        REQUIRE(f.state().status == GameStatus::Active);

        SECTION("fixing the last cell completes it") {
            f.game.enterValue(kCell, f.solutionAt(kCell));
            REQUIRE(f.state().status == GameStatus::Completed);
        }
    }
    SECTION("the last correct entry completes the game and stops the clock") {
        f.fillEverythingCorrectly(kCell);
        REQUIRE(f.state().status == GameStatus::Active);
        f.clock.advance(42s);
        REQUIRE(f.game.enterValue(kCell, f.solutionAt(kCell)));
        REQUIRE(f.state().status == GameStatus::Completed);
        REQUIRE(f.game.currentBoard() == parse(kSolved));

        f.clock.advance(1000s);
        REQUIRE(f.game.elapsed() == 42s);

        // The finished board is read-only.
        REQUIRE_FALSE(f.game.enterValue(kCell, 1));
        REQUIRE_FALSE(f.game.eraseCell(kCell));
        REQUIRE_FALSE(f.game.toggleNote(kCell, 1));
        REQUIRE_FALSE(f.game.undo());
        REQUIRE_FALSE(f.game.pause());
        REQUIRE(f.game.currentBoard() == parse(kSolved));

        REQUIRE(f.game.restart());
        REQUIRE(f.state().status == GameStatus::Active);
    }
}

TEST_CASE("elapsed time is formatted for display", "[game][timer]") {
    REQUIRE(formatElapsed(0s) == "0:00");
    REQUIRE(formatElapsed(9s) == "0:09");
    REQUIRE(formatElapsed(65s) == "1:05");
    REQUIRE(formatElapsed(59min + 59s) == "59:59");
    REQUIRE(formatElapsed(1h) == "1:00:00");
    REQUIRE(formatElapsed(3h + 7min + 4s) == "3:07:04");
    REQUIRE(formatElapsed(1500ms) == "0:01");  // sub-second parts are dropped, not rounded
    REQUIRE(formatElapsed(-5s) == "0:00");
}
