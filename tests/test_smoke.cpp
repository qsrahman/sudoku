#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

TEST_CASE("nlohmann/json round-trips a document", "[smoke]") {
    const nlohmann::json doc = { { "version", 1 }, { "cells", { 0, 5, 9 } } };
    const auto parsed = nlohmann::json::parse(doc.dump());
    REQUIRE(parsed == doc);
}

TEST_CASE("project is built as C++20", "[smoke]") {
    REQUIRE(__cplusplus >= 202002L);
}
