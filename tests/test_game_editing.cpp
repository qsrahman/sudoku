#include "game_fixture.h"

TEST_CASE("value entry, replacement and erase", "[game]") {
    Fixture f;
    REQUIRE(f.game.enterValue(kCell, 4));
    REQUIRE(f.game.valueAt(kCell) == 4);

    SECTION("a different digit replaces the value") {
        REQUIRE(f.game.enterValue(kCell, 1));
        REQUIRE(f.game.valueAt(kCell) == 1);
    }
    SECTION("the same digit again clears the cell") {
        REQUIRE(f.game.enterValue(kCell, 4));
        REQUIRE(f.game.valueAt(kCell) == 0);
    }
    SECTION("erase clears the value") {
        REQUIRE(f.game.eraseCell(kCell));
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE_FALSE(f.game.eraseCell(kCell));  // nothing left to erase
    }
    SECTION("invalid arguments are rejected") {
        REQUIRE_FALSE(f.game.enterValue(kCell, 0));
        REQUIRE_FALSE(f.game.enterValue(kCell, 10));
        REQUIRE_FALSE(f.game.enterValue(-1, 4));
        REQUIRE_FALSE(f.game.enterValue(81, 4));
        REQUIRE_FALSE(f.game.toggleNote(81, 4));
        REQUIRE_FALSE(f.game.eraseCell(-1));
        REQUIRE(f.game.valueAt(kCell) == 4);
    }
}

TEST_CASE("notes and values stay separate", "[game][notes]") {
    Fixture f;

    SECTION("notes toggle on and off") {
        REQUIRE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.game.toggleNote(kCell, 4));
        REQUIRE(f.state().notes[kCell] == (digitMask(1) | digitMask(4)));
        REQUIRE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.state().notes[kCell] == digitMask(4));
        REQUIRE(f.game.valueAt(kCell) == 0);
    }
    SECTION("entering a value clears the cell's notes") {
        f.game.toggleNote(kCell, 1);
        f.game.toggleNote(kCell, 4);
        REQUIRE(f.game.enterValue(kCell, 4));
        REQUIRE(f.state().notes[kCell] == 0);
    }
    SECTION("notes cannot be added to a filled cell") {
        f.game.enterValue(kCell, 4);
        REQUIRE_FALSE(f.game.toggleNote(kCell, 1));
        REQUIRE(f.state().notes[kCell] == 0);
    }
    SECTION("erase clears the value first, then the notes") {
        f.game.toggleNote(kCell, 1);
        REQUIRE(f.game.eraseCell(kCell));
        REQUIRE(f.state().notes[kCell] == 0);
        REQUIRE_FALSE(f.game.eraseCell(kCell));
    }
    SECTION("notes mode routes digits to pencil marks") {
        f.game.selectCell(kCell);
        f.game.toggleNotesMode();
        REQUIRE(f.game.notesMode());
        REQUIRE(f.game.inputDigit(7));
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(7));
        f.game.toggleNotesMode();
        REQUIRE(f.game.inputDigit(4));
        REQUIRE(f.game.valueAt(kCell) == 4);
    }
    SECTION("input needs a selected cell") {
        REQUIRE_FALSE(f.game.inputDigit(4));
        REQUIRE_FALSE(f.game.eraseSelected());
    }
}

TEST_CASE("entering a digit removes it from its peers' notes, and clearing it puts it back", "[game][notes]") {
    Fixture f;
    // One peer in each unit of cell 2 where a 4 is still possible, so that a restored 4 is a genuine candidate
    // (the 9 is just a second note to leave alone).
    const auto peerWhere = [&](auto inUnit) {
        for (const int peer : peersOf(kCell)) {
            const CandidateMask open = candidates(f.game.currentBoard(), peer);
            if (inUnit(peer) && (open & digitMask(4)) != 0) {
                return peer;
            }
        }
        FAIL("no suitable peer");
        return -1;
    };
    const int sameRow = peerWhere([](int c) { return rowOf(c) == rowOf(kCell); });
    const int sameColumn = peerWhere([](int c) { return colOf(c) == colOf(kCell); });
    const int emptyInBox = peerWhere([](int c) { return boxOf(c) == boxOf(kCell) && rowOf(c) != rowOf(kCell) &&
                                                         colOf(c) != colOf(kCell); });
    const int unrelated = cellIndex(4, 1);  // empty; shares no unit with cell 2
    REQUIRE_FALSE(f.game.isClue(unrelated));
    for (const int cell : { sameRow, sameColumn, emptyInBox, unrelated }) {
        f.game.toggleNote(cell, 4);
        f.game.toggleNote(cell, 9);
    }
    const auto notesAt = [&](int cell) { return f.state().notes[static_cast<std::size_t>(cell)]; };
    const auto peersLoseTheFour = [&] {
        for (const int cell : { sameRow, sameColumn, emptyInBox }) {
            REQUIRE(notesAt(cell) == digitMask(9));
        }
        REQUIRE(notesAt(unrelated) == (digitMask(4) | digitMask(9)));
    };
    const auto allNotesBack = [&] {
        for (const int cell : { sameRow, sameColumn, emptyInBox, unrelated }) {
            REQUIRE(notesAt(cell) == (digitMask(4) | digitMask(9)));
        }
    };

    f.game.enterValue(kCell, 4);
    SECTION("the digit leaves every peer's notes and only theirs") {
        peersLoseTheFour();
    }
    SECTION("undo brings the peers' notes back along with the value") {
        REQUIRE(f.game.undo());
        REQUIRE(f.game.valueAt(kCell) == 0);
        allNotesBack();
    }
    SECTION("erasing the digit restores the notes it removed") {
        REQUIRE(f.game.eraseCell(kCell));
        allNotesBack();
        // Undo of the erase and a second erase keep the same result.
        REQUIRE(f.game.undo());
        peersLoseTheFour();
        REQUIRE(f.game.eraseCell(kCell));
        allNotesBack();
    }
    SECTION("typing the same digit again restores them too") {
        f.game.enterValue(kCell, 4);
        allNotesBack();
    }
    SECTION("replacing the digit restores the old one and removes the new one") {
        f.game.enterValue(kCell, 9);
        for (const int cell : { sameRow, sameColumn, emptyInBox }) {
            REQUIRE(notesAt(cell) == digitMask(4));
        }
    }
    SECTION("a note the player had already removed stays removed") {
        f.game.eraseCell(kCell);
        f.game.toggleNote(sameRow, 4);  // the player drops the 4 by hand
        f.game.enterValue(kCell, 4);
        f.game.eraseCell(kCell);
        REQUIRE(notesAt(sameRow) == digitMask(9));
    }
    SECTION("a candidate another digit now rules out is not restored") {
        // A 4 elsewhere in sameRow's row, so the 4 is no longer possible there once cell 2 is cleared.
        const int other = cellIndex(rowOf(sameRow), colOf(sameRow) == 8 ? 7 : 8);
        REQUIRE_FALSE(f.game.isClue(other));
        f.game.enterValue(other, 4);
        f.game.eraseCell(kCell);
        REQUIRE((notesAt(sameRow) & digitMask(4)) == 0);
    }
}

TEST_CASE("undo and redo restore values and notes only", "[game][undo]") {
    Fixture f;
    f.game.toggleNote(kCell, 1);
    f.game.enterValue(3, f.wrongFor(3));
    f.game.selectCell(5);
    f.game.requestHint();
    f.clock.advance(7s);

    SECTION("undo and redo walk through the edits") {
        REQUIRE(f.game.canUndo());
        REQUIRE_FALSE(f.game.canRedo());
        REQUIRE(f.game.undo());  // the wrong value in cell 3
        REQUIRE(f.game.valueAt(3) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(1));
        REQUIRE(f.game.undo());  // the note in cell 2
        REQUIRE(f.state().notes[kCell] == 0);
        REQUIRE_FALSE(f.game.undo());
        REQUIRE(f.game.redo());
        REQUIRE(f.state().notes[kCell] == digitMask(1));
        REQUIRE(f.game.redo());
        REQUIRE(f.game.valueAt(3) == f.wrongFor(3));
        REQUIRE_FALSE(f.game.redo());
    }
    SECTION("a new edit discards the redo steps") {
        f.game.undo();
        REQUIRE(f.game.canRedo());
        f.game.toggleNote(7, 2);
        REQUIRE_FALSE(f.game.canRedo());
    }
    SECTION("selection, timer, mistakes and hints are not rolled back") {
        f.game.undo();
        f.game.undo();
        REQUIRE(f.state().selected == 5);
        REQUIRE(f.game.elapsed() == 7s);
        REQUIRE(f.state().mistakes == 1);
        REQUIRE(f.state().hints == 1);
    }
    SECTION("values and notes are restored together") {
        f.game.toggleNote(kCell, 5);
        f.game.enterValue(kCell, 4);  // clears the cell-2 note
        REQUIRE(f.state().notes[kCell] == 0);
        f.game.undo();
        REQUIRE(f.game.valueAt(kCell) == 0);
        REQUIRE(f.state().notes[kCell] == digitMask(5));
    }
    SECTION("starting or restarting clears the history") {
        f.game.restart();
        REQUIRE_FALSE(f.game.canUndo());
        REQUIRE_FALSE(f.game.canRedo());
        f.game.toggleNote(kCell, 1);
        f.game.undo();
        REQUIRE(f.game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Easy));
        REQUIRE_FALSE(f.game.canRedo());
        REQUIRE_FALSE(f.game.canUndo());
    }
}

TEST_CASE("undo history is bounded", "[game][undo]") {
    Fixture f;
    for (std::size_t i = 0; i < GameController::kMaxHistory + 50; ++i) {
        REQUIRE(f.game.toggleNote(kCell, 1));
    }
    std::size_t undone = 0;
    while (f.game.undo()) {
        ++undone;
    }
    REQUIRE(undone == GameController::kMaxHistory);
}

TEST_CASE("remaining digits count everything on the board, right or wrong", "[game]") {
    Fixture f;
    REQUIRE(f.game.remaining(5) == 6);  // three 5s are clues
    f.game.enterValue(kCell, 5);        // wrong, but it still takes up a place
    REQUIRE(f.game.remaining(5) == 5);
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (!f.game.isClue(cell) && f.game.valueAt(cell) != 5) {
            f.game.enterValue(cell, 5);
        }
    }
    REQUIRE(f.game.remaining(5) == 0);
}

TEST_CASE("filling notes that are already filled changes nothing", "[game][notes]") {
    Fixture f;
    REQUIRE(f.game.fillCandidates());
    REQUIRE(f.game.undo());
    REQUIRE(f.game.redo());

    REQUIRE_FALSE(f.game.fillCandidates());
    REQUIRE(f.game.undo());  // the one real fill
    REQUIRE_FALSE(f.game.canUndo());


    // A call that changes nothing keeps the redo step and the shown hint.
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.redo());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE_FALSE(f.game.fillCandidates());
    REQUIRE(f.game.activeHint().has_value());
}

TEST_CASE("undo and redo keep erase restoring the right notes after a digit was replaced", "[game][undo]") {
    Fixture f;
    f.game.fillCandidates();
    const auto filled = f.state().notes;
    const CandidateMask options = candidates(f.game.currentBoard(), kCell);
    std::vector<int> digits;
    for (int digit = 1; digit <= 9; ++digit) {
        if ((options & digitMask(digit)) != 0) {
            digits.push_back(digit);
        }
    }
    REQUIRE(digits.size() >= 2);
    const int first = digits[0];
    const int second = digits[1];

    f.game.enterValue(kCell, first);
    f.game.enterValue(kCell, second);  // replaces the first digit
    f.game.undo();                     // the first digit is back
    REQUIRE(f.game.eraseCell(kCell));

    auto expected = filled;
    expected[kCell] = 0;  // an erased cell keeps no notes
    auto actual = f.state().notes;
    actual[kCell] = 0;
    CHECK(actual == expected);

    // Replace again, undo, redo: erasing restores what the second digit had removed.
    f.game.undo();  // the erase
    f.game.enterValue(kCell, second);
    f.game.undo();
    f.game.redo();
    CHECK(f.game.valueAt(kCell) == second);
    REQUIRE(f.game.eraseCell(kCell));
    actual = f.state().notes;
    actual[kCell] = 0;
    CHECK(actual == expected);
}
