#include "game_fixture.h"

TEST_CASE("digit lock picks a digit and applies it to activated cells", "[game][input]") {
    Fixture f;
    f.game.toggleDigitLock();
    const int digit = f.solutionAt(kCell);
    REQUIRE(f.game.pressDigit(digit));
    REQUIRE(f.game.lockedDigit() == digit);
    REQUIRE(f.game.highlightedDigit() == digit);
    REQUIRE(f.game.valueAt(kCell) == 0);  // picking enters nothing

    REQUIRE(f.game.activateCell(kCell));
    REQUIRE(f.game.valueAt(kCell) == digit);
    REQUIRE(f.game.activateCell(kClue));  // a clue is only selected
    REQUIRE(f.game.valueAt(kCell) == digit);

    REQUIRE(f.game.pressDigit(digit));  // the same digit again drops it
    REQUIRE(f.game.lockedDigit() == 0);

    REQUIRE(f.game.pressDigit(digit));
    REQUIRE(f.game.restart());
    REQUIRE(f.game.lockedDigit() == 0);
    REQUIRE(f.game.digitLock());  // the mode itself stays
}

TEST_CASE("without the digit lock a press acts on the selected cell", "[game][input]") {
    Fixture f;
    REQUIRE(f.game.activateCell(kCell));
    REQUIRE(f.game.valueAt(kCell) == 0);
    REQUIRE(f.game.pressDigit(4));
    REQUIRE(f.game.valueAt(kCell) == 4);
    REQUIRE(f.game.highlightedDigit() == 4);
}

TEST_CASE("playable digits exclude those in the selected cell's units", "[game][input]") {
    Fixture f;
    REQUIRE(f.game.playableDigits() == kAllCandidates);  // nothing selected
    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.playableDigits() == candidates(f.game.currentBoard(), kCell));
    REQUIRE((f.game.playableDigits() & digitMask(f.solutionAt(kCell))) != 0);
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE(f.game.playableDigits() == kAllCandidates);
}

TEST_CASE("the digit lock moves on once its digit is finished", "[game][input]") {
    Fixture f;
    f.game.toggleDigitLock();
    const int digit = f.solutionAt(kCell);
    REQUIRE(f.game.pressDigit(digit));
    for (int cell = 0; cell < kCellCount; ++cell) {
        if (f.solutionAt(cell) == digit && f.game.valueAt(cell) == 0) {
            REQUIRE(f.game.lockedDigit() == digit);
            REQUIRE(f.game.activateCell(cell));
        }
    }
    REQUIRE(f.game.remaining(digit) == 0);
    REQUIRE(f.game.lockedDigit() != digit);
    REQUIRE(f.game.remaining(f.game.lockedDigit()) > 0);
}

TEST_CASE("noting a cell toggles the picked digit without notes mode", "[game][input]") {
    Fixture f;
    REQUIRE_FALSE(f.game.noteCell(kCell));  // no digit picked
    f.game.toggleDigitLock();
    REQUIRE(f.game.pressDigit(4));
    REQUIRE(f.game.noteCell(kCell));
    REQUIRE(f.game.game()->notes[kCell] == digitMask(4));
    REQUIRE(f.game.valueAt(kCell) == 0);
    REQUIRE(f.game.noteCell(kCell));
    REQUIRE(f.game.game()->notes[kCell] == 0);
    REQUIRE_FALSE(f.game.noteCell(kClue));
}
