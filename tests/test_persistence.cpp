#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>

#include "game/GameController.h"
#include "game/Statistics.h"
#include "persistence/FileIo.h"
#include "persistence/SaveManager.h"
#include "persistence/SettingsManager.h"
#include "persistence/StatisticsManager.h"
#include "support.h"

using namespace sudoku;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kSolved =
    "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
constexpr std::string_view kPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";

Board parse(std::string_view text) {
    auto board = Board::fromString(text);
    REQUIRE(board.has_value());
    return *board;
}

void writeRaw(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

// A game with some progress: values, notes, a counted mistake, a hint and a selection.
GameState sampleState(FakeClock& clock) {
    GameController game(clock.fn());
    REQUIRE(game.startGame(parse(kPuzzle), parse(kSolved), Difficulty::Hard));
    REQUIRE(game.enterValue(2, 4));
    REQUIRE(game.enterValue(3, 9));  // wrong: solution is 6
    REQUIRE(game.toggleNote(7, 1));
    REQUIRE(game.toggleNote(7, 5));
    game.requestHint();
    game.selectCell(7);
    clock.now += 90s;
    GameState state = *game.game();
    state.elapsed = game.elapsed();
    return state;
}

}  // namespace

TEST_CASE("atomic writes replace the file and keep the old one on failure", "[persistence]") {
    TempDir dir;
    const fs::path file = dir.path / "sub" / "data.json";
    REQUIRE(writeTextFileAtomically(file, "one"));
    REQUIRE(readTextFile(file) == "one");
    REQUIRE(writeTextFileAtomically(file, "two"));
    REQUIRE(readTextFile(file) == "two");
    REQUIRE_FALSE(fs::exists(fs::path(file) += ".tmp"));

    // The directory cannot be created because a file is in the way: the write fails cleanly.
    REQUIRE_FALSE(writeTextFileAtomically(file / "inside.json", "x"));
    REQUIRE(readTextFile(file) == "two");
    REQUIRE_FALSE(readTextFile(dir.path / "missing").has_value());
}

TEST_CASE("a saved game round-trips and restores paused", "[persistence][save]") {
    TempDir dir;
    FakeClock clock;
    const GameState original = sampleState(clock);
    const SaveManager saves(dir.path);
    REQUIRE(saves.save(original));

    const auto loaded = saves.load();
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->puzzle == original.puzzle);
    REQUIRE(loaded->solution == original.solution);
    REQUIRE(loaded->difficulty == Difficulty::Hard);
    REQUIRE(loaded->playerValues == original.playerValues);
    REQUIRE(loaded->notes == original.notes);
    REQUIRE(loaded->countedMistakes == original.countedMistakes);
    REQUIRE(loaded->selected == original.selected);
    REQUIRE(loaded->mistakes == 1);
    REQUIRE(loaded->hints == 1);
    REQUIRE(loaded->elapsed == 90s);

    FakeClock later;
    GameController restored(later.fn());
    REQUIRE(restored.loadGame(*loaded));
    REQUIRE(restored.game()->status == GameStatus::Paused);
    REQUIRE_FALSE(restored.canUndo());
    later.now += 3h;  // time while the app was closed or the game paused is not counted
    REQUIRE(restored.elapsed() == 90s);
    REQUIRE(restored.resume());
    later.now += 5s;
    REQUIRE(restored.elapsed() == 95s);

    // The counted-mistake set survived, so re-entering the same wrong digit is not a second mistake.
    REQUIRE(restored.enterValue(3, 6));
    REQUIRE(restored.enterValue(3, 9));
    REQUIRE(restored.game()->mistakes == 1);
}

TEST_CASE("a failed save keeps the previous valid save", "[persistence][save]") {
    TempDir dir;
    FakeClock clock;
    GameState state = sampleState(clock);
    const SaveManager saves(dir.path);
    REQUIRE(saves.save(state));

    fs::create_directories(fs::path(saves.path()) += ".tmp");  // the temporary file cannot be created
    state.hints = 7;
    REQUIRE_FALSE(saves.save(state));
    const auto loaded = saves.load();
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->hints == 1);
}

TEST_CASE("missing, corrupt and unsupported saves do not crash", "[persistence][save]") {
    FakeClock clock;
    const GameState state = sampleState(clock);

    TempDir dir;
    const SaveManager saves(dir.path);
    REQUIRE_FALSE(saves.load().has_value());  // missing

    REQUIRE(saves.save(state));
    const std::string good = *readTextFile(saves.path());

    const auto expectRejected = [&](const std::string& text) {
        writeRaw(saves.path(), text);
        REQUIRE_FALSE(saves.load().has_value());
        REQUIRE_FALSE(fs::exists(saves.path()));  // moved aside, not parsed again
        REQUIRE(fs::exists(fs::path(saves.path()) += ".corrupt"));
    };
    expectRejected("not json at all");
    expectRejected(good.substr(0, good.size() / 2));  // truncated
    expectRejected("");
    expectRejected("[1, 2, 3]");

    std::string future = good;
    future.replace(future.find("\"version\": 1"), 12, "\"version\": 99");
    expectRejected(future);

    std::string badStatus = good;
    const auto position = badStatus.find("\"status\": \"");
    REQUIRE(position != std::string::npos);
    badStatus.insert(position + 11, "x");
    expectRejected(badStatus);

    std::string missing = good;
    missing.replace(missing.find("\"hints\""), 7, "\"hintz\"");
    expectRejected(missing);
}

TEST_CASE("the controller refuses inconsistent saved games", "[persistence][save]") {
    FakeClock clock;
    const GameState good = sampleState(clock);
    GameController game;
    REQUIRE(game.loadGame(good));

    const auto rejects = [&](auto mutate) {
        GameState bad = good;
        mutate(bad);
        GameController fresh;
        REQUIRE_FALSE(fresh.loadGame(bad));
        REQUIRE_FALSE(fresh.hasGame());
    };
    rejects([](GameState& s) { s.playerValues[0] = 5; });                    // overwrites a clue
    rejects([](GameState& s) { s.notes[2] = 0x2; });                          // note on a filled cell
    rejects([](GameState& s) { s.notes[7] = 0x400; });                        // mask beyond nine bits
    rejects([](GameState& s) { s.countedMistakes[3] = 0x400; });
    rejects([](GameState& s) { s.playerValues[7] = 10; });                    // not a digit
    rejects([](GameState& s) { s.solution = s.puzzle; });                     // solution not a solution
    rejects([](GameState& s) { s.puzzle.set(2, 9); });                        // puzzle contradicts solution
    rejects([](GameState& s) { s.status = GameStatus::Completed; });
    rejects([](GameState& s) { s.elapsed = -1s; });
    rejects([](GameState& s) { s.mistakes = -1; });
    rejects([](GameState& s) { s.selected = 81; });
}

TEST_CASE("settings round-trip and tolerate bad fields", "[persistence][settings]") {
    TempDir dir;
    const SettingsManager manager(dir.path);
    REQUIRE(manager.loaded().settings == Settings{});  // missing file: defaults
    REQUIRE_FALSE(manager.loaded().window.has_value());
    // The file is read when a manager is created, so each check below makes a new one.
    const auto reload = [&] { return SettingsManager(dir.path).loaded(); };

    StoredSettings stored;
    stored.settings.theme = Theme::Dark;
    stored.settings.defaultDifficulty = Difficulty::Expert;
    stored.settings.highlightConflicts = false;
    stored.settings.checkIncorrect = true;
    stored.settings.mistakeLimit = 3;
    stored.settings.showTimer = false;
    stored.settings.confirmAbandon = false;
    stored.window = WindowGeometry{ -20, 40, 900, 700 };
    REQUIRE(manager.save(stored));
    const StoredSettings loaded = reload();
    REQUIRE(loaded.settings == stored.settings);
    REQUIRE(loaded.window == stored.window);

    writeRaw(manager.path(),
             R"({"version":1,"theme":"purple","defaultDifficulty":"Nonsense","mistakeLimit":500,"showTimer":"yes",
                 "checkIncorrect":true,"window":{"x":1,"y":2,"width":0,"height":5}})");
    const StoredSettings partial = reload();
    REQUIRE(partial.settings.theme == Theme::System);
    REQUIRE(partial.settings.defaultDifficulty == Difficulty::Easy);
    REQUIRE(partial.settings.mistakeLimit == 0);
    REQUIRE(partial.settings.showTimer);
    REQUIRE(partial.settings.checkIncorrect);  // the valid field is kept
    REQUIRE_FALSE(partial.window.has_value());

    writeRaw(manager.path(), "{broken");
    REQUIRE(reload().settings == Settings{});
    REQUIRE_FALSE(fs::exists(manager.path()));
}

TEST_CASE("statistics are derived from the records", "[statistics]") {
    const auto rec = [](GameOutcome o, Difficulty d, int seconds, int mistakes = 0, int hints = 0) {
        return GameRecord{ o, d, std::chrono::seconds(seconds), mistakes, hints };
    };
    const std::vector<GameRecord> records = {
        rec(GameOutcome::Completed, Difficulty::Easy, 300, 1, 2),
        rec(GameOutcome::Completed, Difficulty::Easy, 200),
        rec(GameOutcome::Completed, Difficulty::Hard, 900, 2, 1),
        rec(GameOutcome::Failed, Difficulty::Hard, 100, 3),
        rec(GameOutcome::Completed, Difficulty::Easy, 250),
        rec(GameOutcome::Abandoned, Difficulty::Medium, 50),
        rec(GameOutcome::Completed, Difficulty::Easy, 400),
        rec(GameOutcome::Completed, Difficulty::Easy, 350),
    };
    const Statistics stats = computeStatistics(records, true);
    REQUIRE(stats.started == 9);  // eight records plus the game in progress
    REQUIRE(stats.completed == 6);
    REQUIRE(stats.failed == 1);
    REQUIRE(stats.abandoned == 1);
    REQUIRE(stats.totalMistakes == 6);
    REQUIRE(stats.totalHints == 3);
    REQUIRE(stats.completedPlayTime == 2400s);
    REQUIRE(stats.longestStreak == 3);  // the first three; failed and abandoned both reset
    REQUIRE(stats.currentStreak == 2);

    const auto& easy = stats.byDifficulty[static_cast<std::size_t>(Difficulty::Easy)];
    REQUIRE(easy.played == 5);
    REQUIRE(easy.completed == 5);
    REQUIRE(easy.bestTime == 200s);
    REQUIRE(easy.averageTime == 300s);
    const auto& hard = stats.byDifficulty[static_cast<std::size_t>(Difficulty::Hard)];
    REQUIRE(hard.played == 2);
    REQUIRE(hard.completed == 1);
    REQUIRE(hard.bestTime == 900s);
    const auto& medium = stats.byDifficulty[static_cast<std::size_t>(Difficulty::Medium)];
    REQUIRE(medium.played == 1);
    REQUIRE_FALSE(medium.bestTime.has_value());  // abandoned games have no completion time
    REQUIRE_FALSE(medium.averageTime.has_value());

    REQUIRE(bestTime(records, Difficulty::Easy) == 200s);
    REQUIRE_FALSE(bestTime(records, Difficulty::Master).has_value());

    const Statistics empty = computeStatistics({}, false);
    REQUIRE(empty.started == 0);
    REQUIRE(empty.currentStreak == 0);
    REQUIRE(computeStatistics({}, true).started == 1);
}

TEST_CASE("the game log survives restart, skips bad records and can be reset", "[persistence][statistics]") {
    TempDir dir;
    {
        StatisticsManager log(dir.path);
        REQUIRE(log.records().empty());
        REQUIRE(log.append({ GameOutcome::Completed, Difficulty::Medium, 123456ms, 2, 1 }));
        REQUIRE(log.append({ GameOutcome::Abandoned, Difficulty::Easy, 5000ms, 0, 0 }));
    }
    {
        const StatisticsManager log(dir.path);
        REQUIRE(log.records().size() == 2);
        REQUIRE(log.records()[0] == GameRecord{ GameOutcome::Completed, Difficulty::Medium, 123456ms, 2, 1 });
        REQUIRE(log.statistics(false).completed == 1);
    }

    writeRaw(dir.path / "completed-games.json",
             R"({"version":1,"games":[
                 {"outcome":"completed","difficulty":"Easy","elapsedMs":1000,"mistakes":0,"hints":0},
                 {"outcome":"won","difficulty":"Easy","elapsedMs":1000,"mistakes":0,"hints":0},
                 {"outcome":"completed","difficulty":"Easy","elapsedMs":-5,"mistakes":0,"hints":0},
                 {"outcome":"completed","difficulty":"Insane","elapsedMs":1000,"mistakes":0,"hints":0},
                 {"outcome":"completed","difficulty":"Easy","elapsedMs":1000,"mistakes":"x","hints":0},
                 42,
                 {"outcome":"failed","difficulty":"Master","elapsedMs":2000,"mistakes":3,"hints":1}]})");
    StatisticsManager log(dir.path);
    REQUIRE(log.records().size() == 2);
    REQUIRE(log.records()[1].difficulty == Difficulty::Master);

    REQUIRE(log.reset());
    REQUIRE(log.records().empty());
    REQUIRE_FALSE(fs::exists(log.path()));

    writeRaw(log.path(), "garbage");
    const StatisticsManager recovered(dir.path);
    REQUIRE(recovered.records().empty());
    REQUIRE_FALSE(fs::exists(log.path()));
    REQUIRE(fs::exists(fs::path(log.path()) += ".corrupt"));

    writeRaw(log.path(), R"({"version":2,"games":[]})");
    REQUIRE(StatisticsManager(dir.path).records().empty());
}

TEST_CASE("a version field of the wrong type is rejected, not thrown", "[persistence]") {
    for (const char* version : { "\"1\"", "null", "true", "[1]", "{}" }) {
        CAPTURE(version);
        TempDir dir;
        const std::string doc = std::string("{\"version\":") + version + ",\"games\":[]}";
        writeRaw(dir.path / "settings.json", doc);
        writeRaw(dir.path / "current-game.json", doc);
        writeRaw(dir.path / "completed-games.json", doc);

        REQUIRE_NOTHROW(SettingsManager(dir.path));
        REQUIRE_NOTHROW(SaveManager(dir.path).load());
        REQUIRE_NOTHROW(StatisticsManager(dir.path));
    }
}

TEST_CASE("a corrupt file that cannot be moved aside is left untouched", "[persistence]") {
    TempDir dir;
    const std::string garbage = "not json";
    for (const char* name : { "settings.json", "current-game.json", "completed-games.json" }) {
        writeRaw(dir.path / name, garbage);
        // A non-empty directory where the .corrupt copy would go makes the rename fail.
        const auto blocker = dir.path / (std::string(name) + ".corrupt");
        std::filesystem::create_directory(blocker);
        writeRaw(blocker / "keep", "x");
    }

    SettingsManager settings(dir.path);
    REQUIRE_FALSE(settings.save({}));

    SaveManager saves(dir.path);
    REQUIRE_FALSE(saves.load().has_value());
    REQUIRE_FALSE(saves.save(GameState{}));
    saves.clear();

    StatisticsManager log(dir.path);
    REQUIRE_FALSE(log.append({ GameOutcome::Completed, Difficulty::Easy, std::chrono::milliseconds(1), 0, 0 }));

    for (const char* name : { "settings.json", "current-game.json", "completed-games.json" }) {
        CAPTURE(name);
        REQUIRE(readTextFile(dir.path / name) == garbage);
    }
}

TEST_CASE("a file that cannot be read is moved aside, not overwritten", "[persistence]") {
    TempDir dir;
    const GameRecord record{ GameOutcome::Completed, Difficulty::Easy, 1000ms, 0, 0 };
    REQUIRE(StatisticsManager(dir.path).append(record));
    writeRaw(dir.path / "current-game.json", "saved game");
    writeRaw(dir.path / "settings.json", "settings");
    for (const char* name : { "settings.json", "current-game.json", "completed-games.json" }) {
        fs::permissions(dir.path / name, fs::perms::none);
    }

    const SettingsManager settings(dir.path);  // reading it moves the unreadable file aside
    REQUIRE_FALSE(SaveManager(dir.path).load().has_value());
    REQUIRE(StatisticsManager(dir.path).records().empty());

    for (const char* name : { "settings.json", "current-game.json", "completed-games.json" }) {
        CAPTURE(name);
        const auto aside = dir.path / (std::string(name) + ".corrupt");
        REQUIRE_FALSE(fs::exists(dir.path / name));
        REQUIRE(fs::exists(aside));
        fs::permissions(aside, fs::perms::owner_read | fs::perms::owner_write);
    }
    REQUIRE(readTextFile(dir.path / "settings.json.corrupt") == "settings");
}

TEST_CASE("skipped log records are backed up before the log is rewritten", "[persistence][statistics]") {
    TempDir dir;
    const fs::path file = dir.path / "completed-games.json";
    const std::string original =
        R"({"version":1,"games":[{"outcome":"won","difficulty":"Easy","elapsedMs":1,"mistakes":0,"hints":0}]})";
    writeRaw(file, original);

    StatisticsManager log(dir.path);
    REQUIRE(log.append({ GameOutcome::Completed, Difficulty::Easy, 1000ms, 0, 0 }));
    REQUIRE(readTextFile(fs::path(file) += ".corrupt") == original);
    REQUIRE(StatisticsManager(dir.path).records().size() == 1);
}

TEST_CASE("a save with an out-of-range number is rejected", "[persistence][save]") {
    TempDir dir;
    FakeClock clock;
    const SaveManager saves(dir.path);
    REQUIRE(saves.save(sampleState(clock)));
    const std::string good = *readTextFile(saves.path());

    const std::pair<const char*, const char*> bad[] = {
        { "elapsedMs", "20000000000000" }, { "elapsedMs", "-1" }, { "elapsedMs", "1.5" },
        { "mistakes", "4294967297" },      { "mistakes", "true" }, { "hints", "2.9" },
        { "selected", "4294967297" },      { "selected", "81" },
    };
    for (const auto& [key, value] : bad) {
        CAPTURE(key, value);
        auto doc = nlohmann::json::parse(good);
        doc[key] = nlohmann::json::parse(value);
        writeRaw(saves.path(), doc.dump());
        REQUIRE_FALSE(saves.load().has_value());
    }
}
