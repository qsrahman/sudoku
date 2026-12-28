#include "game_fixture.h"

TEST_CASE("hints are counted and never refunded", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.state().hints == 2);

    f.game.enterValue(kCell, 4);
    f.game.undo();
    f.game.restart();
    REQUIRE(f.state().hints == 0);  // only an explicit restart starts the counters afresh

    f.game.requestHint();
    f.game.enterValue(kCell, 4);
    f.game.undo();
    f.game.redo();
    f.game.undo();
    REQUIRE(f.state().hints == 1);

    f.game.pause();
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("logical hints are two-step and verified", "[game][hints]") {
    Fixture f;
    const Board before = f.game.currentBoard();

    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(f.game.activeHint().has_value());
    REQUIRE(f.state().hints == 1);
    REQUIRE(f.game.currentBoard() == before);  // the first step changes nothing

    const Deduction hint = *f.game.activeHint();
    REQUIRE(hint.placeCell >= 0);  // this puzzle starts with a single
    REQUIRE(hint.placeDigit == f.solutionAt(hint.placeCell));

    REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    REQUIRE_FALSE(f.game.activeHint().has_value());
    REQUIRE(f.game.valueAt(hint.placeCell) == hint.placeDigit);
    REQUIRE(f.state().hints == 1);  // applying is not a second hint

    REQUIRE(f.game.undo());
    REQUIRE(f.game.valueAt(hint.placeCell) == 0);
    REQUIRE(f.state().hints == 1);  // undo never refunds
}

TEST_CASE("an edit discards a shown hint and the same deduction is not recounted", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    const Deduction hint = *f.game.activeHint();

    REQUIRE(f.game.toggleNote(kCell, 4));  // unrelated edit
    REQUIRE_FALSE(f.game.activeHint().has_value());

    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(*f.game.activeHint() == hint);
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("a wrong entry never produces a misleading hint", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
    const Deduction hint = *f.game.activeHint();
    if (hint.placeCell >= 0) {
        REQUIRE(hint.placeDigit == f.solutionAt(hint.placeCell));
    }
}

TEST_CASE("hints are unavailable outside an active game", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.pause());
    REQUIRE(f.game.requestHint() == GameController::HintResult::Unavailable);
    REQUIRE(f.state().hints == 0);
}

TEST_CASE("repeated hints solve the puzzle", "[game][hints]") {
    Fixture f;
    for (int i = 0; i < 500 && f.state().status == GameStatus::Active; ++i) {
        REQUIRE(f.game.requestHint() == GameController::HintResult::Shown);
        REQUIRE(f.game.requestHint() == GameController::HintResult::Applied);
    }
    REQUIRE(f.state().status == GameStatus::Completed);
    REQUIRE(f.state().mistakes == 0);
}

TEST_CASE("elimination hints write into notes and undo restores them", "[game][hints]") {
    GameController game;
    const Board puzzle = parse(fallbackPuzzles(Difficulty::Expert).front());
    const auto solution = solve(puzzle);
    REQUIRE(solution.has_value());
    REQUIRE(game.startGame(puzzle, *solution, Difficulty::Expert));

    bool found = false;
    for (int i = 0; i < 500 && game.game()->status == GameStatus::Active && !found; ++i) {
        REQUIRE(game.requestHint() == GameController::HintResult::Shown);
        const Deduction hint = *game.activeHint();
        const auto notesBefore = game.game()->notes;
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
        if (hint.placeCell >= 0) {
            continue;
        }
        found = true;
        for (const Elimination& e : hint.eliminations) {
            const CandidateMask notes = game.game()->notes[static_cast<std::size_t>(e.cell)];
            REQUIRE((notes & e.digits) == 0);
            REQUIRE(notes != 0);
        }
        REQUIRE(game.undo());
        REQUIRE(game.game()->notes == notesBefore);
    }
    REQUIRE(found);
}

TEST_CASE("reveal enters the solution digit and counts a hint, not a mistake", "[game][hints]") {
    Fixture f;
    REQUIRE_FALSE(f.game.revealSelected());  // nothing selected
    REQUIRE(f.game.selectCell(kClue));
    REQUIRE_FALSE(f.game.revealSelected());

    REQUIRE(f.game.selectCell(kCell));
    REQUIRE(f.game.enterValue(kCell, f.wrongFor(kCell)));
    REQUIRE(f.state().mistakes == 1);
    REQUIRE(f.game.revealSelected());
    REQUIRE(f.game.valueAt(kCell) == f.solutionAt(kCell));
    REQUIRE(f.state().hints == 1);
    REQUIRE(f.state().mistakes == 1);
    REQUIRE_FALSE(f.game.revealSelected());  // already correct
    REQUIRE(f.state().hints == 1);
}

TEST_CASE("fill candidates computes notes for empty cells in one undo step", "[game][hints]") {
    Fixture f;
    REQUIRE(f.game.fillCandidates());
    const Board board = f.game.currentBoard();
    for (int cell = 0; cell < kCellCount; ++cell) {
        const CandidateMask expected = board.isEmpty(cell) ? candidates(board, cell) : CandidateMask{ 0 };
        REQUIRE(f.state().notes[static_cast<std::size_t>(cell)] == expected);
    }
    REQUIRE(f.game.undo());
    REQUIRE(f.state().notes[static_cast<std::size_t>(kCell)] == 0);
}

namespace {

// Starts a bundled puzzle, so hint tests can use boards that are known to need eliminations.
void startBundled(GameController& game, Difficulty difficulty, std::string_view text) {
    const Board puzzle = parse(text);
    const auto solution = solve(puzzle);
    REQUIRE(solution.has_value());
    REQUIRE(game.startGame(puzzle, *solution, difficulty));
}

// Applies hints until the next one is an elimination, and leaves that one shown.
Deduction advanceToElimination(GameController& game) {
    for (int i = 0; i < 100; ++i) {
        REQUIRE(game.requestHint() == GameController::HintResult::Shown);
        const Deduction hint = *game.activeHint();
        if (hint.placeCell < 0) {
            return hint;
        }
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
    }
    FAIL("no elimination hint found");
    return {};
}

}  // namespace

TEST_CASE("every bundled puzzle can be finished by hints alone", "[game][hints]") {
    for (int d = 0; d < kDifficultyCount; ++d) {
        const auto difficulty = static_cast<Difficulty>(d);
        for (const std::string_view text : fallbackPuzzles(difficulty)) {
            CAPTURE(difficultyName(difficulty), text);
            GameController game;
            startBundled(game, difficulty, text);
            for (int i = 0; i < 500 && game.game()->status == GameStatus::Active; ++i) {
                REQUIRE(game.requestHint() == GameController::HintResult::Shown);
                REQUIRE(game.requestHint() == GameController::HintResult::Applied);
            }
            REQUIRE(game.game()->status == GameStatus::Completed);
        }
    }
}

TEST_CASE("undoing an applied elimination offers it again", "[game][hints]") {
    GameController game;
    startBundled(game, Difficulty::Expert, fallbackPuzzles(Difficulty::Expert).front());
    const Deduction elimination = advanceToElimination(game);

    REQUIRE(game.requestHint() == GameController::HintResult::Applied);
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE_FALSE(*game.activeHint() == elimination);  // progress was remembered

    REQUIRE(game.undo());
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(*game.activeHint() == elimination);
}

TEST_CASE("an elimination hint over a wrong entry leaves a loadable game", "[game][hints]") {
    GameController game;
    startBundled(game, Difficulty::Expert, fallbackPuzzles(Difficulty::Expert).front());
    const Deduction elimination = advanceToElimination(game);

    const int cell = elimination.eliminations.front().cell;
    const int wrong = game.game()->solution.at(cell) % 9 + 1;
    REQUIRE(game.enterValue(cell, wrong));
    REQUIRE(game.requestHint() == GameController::HintResult::Shown);
    REQUIRE(game.requestHint() == GameController::HintResult::Applied);

    REQUIRE(game.game()->notes[static_cast<std::size_t>(cell)] == 0);
    GameController restored;
    REQUIRE(restored.loadGame(*game.game()));
}

TEST_CASE("filling notes keeps the eliminations from applied hints", "[game][hints]") {
    GameController game;
    const auto puzzle = Board::fromString(fallbackPuzzles(Difficulty::Hard).front());
    REQUIRE(puzzle.has_value());
    REQUIRE(game.startGame(*puzzle, *solve(*puzzle), Difficulty::Hard));

    std::optional<Elimination> removed;
    while (!removed && game.requestHint() == GameController::HintResult::Shown) {
        const Deduction hint = *game.activeHint();
        REQUIRE(game.requestHint() == GameController::HintResult::Applied);
        if (hint.placeCell < 0) {
            removed = hint.eliminations.front();
        }
    }
    REQUIRE(removed.has_value());

    REQUIRE(game.fillCandidates());
    REQUIRE((game.game()->notes[static_cast<std::size_t>(removed->cell)] & removed->digits) == 0);
}
