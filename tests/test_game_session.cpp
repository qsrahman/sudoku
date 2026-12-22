#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "game/GameSession.h"
#include "persistence/StatisticsManager.h"
#include "sudoku/SudokuSolver.h"
#include "support.h"

using namespace sudoku;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

GeneratedPuzzle easyPuzzle(std::size_t index = 0) {
    GeneratedPuzzle generated;
    generated.puzzle = *Board::fromString(fallbackPuzzles(Difficulty::Easy)[index]);
    generated.solution = *solve(generated.puzzle);
    generated.difficulty.level = Difficulty::Easy;
    return generated;
}

struct Fixture {
    TempDir dir;
    FakeClock clock;
    GameSession session{ dir.path, clock.fn() };

    GameController& game() { return session.controller(); }
    fs::path save() const { return dir.path / "current-game.json"; }
    std::vector<GameRecord> logged() const { return StatisticsManager(dir.path).records(); }
    int emptyCell() {
        int cell = 0;
        while (game().game()->puzzle.at(cell) != 0) {
            ++cell;
        }
        return cell;
    }
    void solveGame() {
        for (int cell = 0; cell < kCellCount; ++cell) {
            if (!game().isClue(cell)) {
                REQUIRE(game().enterValue(cell, game().game()->solution.at(cell)));
            }
        }
    }
    void makeMistake() {
        const int cell = emptyCell();
        REQUIRE(game().enterValue(cell, game().game()->solution.at(cell) % 9 + 1));
    }
};

}  // namespace

TEST_CASE("a saved game is restored paused with its time", "[session]") {
    Fixture f;
    REQUIRE_FALSE(f.session.restore());
    REQUIRE(f.session.start(easyPuzzle()));
    f.clock.advance(90s);
    f.session.save();

    GameSession next(f.dir.path, f.clock.fn());
    REQUIRE(next.restore());
    REQUIRE(next.controller().game()->status == GameStatus::Paused);
    REQUIRE(next.controller().elapsed() == 90s);
    REQUIRE(f.logged().empty());
}

TEST_CASE("a save the controller refuses is moved aside", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    GameState state = *f.game().game();
    const auto cell = static_cast<std::size_t>(f.emptyCell());
    state.playerValues[cell] = 1;
    state.notes[cell] = 1;  // notes on a filled cell parse, but are not a valid game
    REQUIRE(SaveManager(f.dir.path).save(state));

    GameSession next(f.dir.path);
    REQUIRE_FALSE(next.restore());
    REQUIRE_FALSE(fs::exists(f.save()));
    REQUIRE(fs::exists(f.dir.path / "current-game.json.corrupt"));
}

TEST_CASE("replacing an unfinished game records it as abandoned", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    REQUIRE(f.logged().empty());
    f.clock.advance(30s);
    f.makeMistake();
    f.session.sync();

    REQUIRE(f.session.start(easyPuzzle(1)));
    const auto records = f.logged();
    REQUIRE(records.size() == 1);
    REQUIRE(records[0] == GameRecord{ GameOutcome::Abandoned, Difficulty::Easy, 30000ms, 1, 0 });
    REQUIRE(f.game().game()->puzzle == easyPuzzle(1).puzzle);
}

TEST_CASE("an unusable puzzle changes nothing", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    GeneratedPuzzle bad = easyPuzzle(1);
    bad.difficulty.level.reset();

    REQUIRE_FALSE(f.session.start(bad));
    REQUIRE(f.game().game()->puzzle == easyPuzzle().puzzle);
    REQUIRE(f.logged().empty());
}

TEST_CASE("a completed game is logged once and its save removed", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    f.clock.advance(100s);
    f.solveGame();

    auto finished = f.session.sync();
    REQUIRE(finished.has_value());
    REQUIRE(finished->status == GameStatus::Completed);
    REQUIRE_FALSE(finished->previousBest.has_value());
    REQUIRE_FALSE(f.session.sync().has_value());
    f.session.save();
    REQUIRE_FALSE(fs::exists(f.save()));
    REQUIRE(f.logged().size() == 1);

    REQUIRE(f.session.start(easyPuzzle(1)));  // nothing more to record for the finished game
    REQUIRE(f.logged().size() == 1);
    f.clock.advance(50s);
    f.solveGame();
    finished = f.session.sync();
    REQUIRE(finished->previousBest == 100000ms);
}

TEST_CASE("a failed game is logged, and retrying it saves again", "[session]") {
    Fixture f;
    GameRules rules;
    rules.mistakeLimit = 1;
    f.game().setRules(rules);
    REQUIRE(f.session.start(easyPuzzle()));
    f.makeMistake();

    const auto finished = f.session.sync();
    REQUIRE(finished->status == GameStatus::Failed);
    REQUIRE_FALSE(fs::exists(f.save()));

    f.game().restart();
    REQUIRE_FALSE(f.session.sync().has_value());
    REQUIRE(fs::exists(f.save()));
    REQUIRE(f.logged().size() == 1);
    REQUIRE(f.logged()[0].outcome == GameOutcome::Failed);
}

TEST_CASE("only progress is worth a save", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    fs::remove(f.save());

    f.game().selectCell(f.emptyCell());
    f.session.sync();
    REQUIRE_FALSE(fs::exists(f.save()));

    f.makeMistake();
    f.session.sync();
    REQUIRE(fs::exists(f.save()));
}

TEST_CASE("failed writes are reported", "[session]") {
    TempDir dir;
    const fs::path blocked = dir.path / "not-a-folder";
    std::ofstream(blocked) << "x";
    GameSession session(blocked);
    int failures = 0;
    session.setWriteFailureHandler([&] { ++failures; });

    REQUIRE(session.start(easyPuzzle()));
    REQUIRE(failures == 1);  // the save
    REQUIRE(session.start(easyPuzzle(1)));
    REQUIRE(failures == 3);  // the abandoned record and the save
}

TEST_CASE("statistics include the game in progress until reset", "[session]") {
    Fixture f;
    REQUIRE(f.session.start(easyPuzzle()));
    REQUIRE(f.session.start(easyPuzzle(1)));
    REQUIRE(f.session.statistics().started == 2);
    REQUIRE(f.session.resetStatistics());
    REQUIRE(f.session.statistics().started == 1);
}
