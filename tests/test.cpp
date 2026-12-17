#include "game.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_message.hpp>
#include <set>
#include <string>
TEST_CASE("Deck has unique terms and twenty cards per standard", "[deck]") {
    std::set<std::wstring> terms;
    for (auto c : deck)
        REQUIRE((terms.insert(c.term).second && *c.meaning && *c.example));
    for (int y : Game::standards)
        REQUIRE(std::count_if(deck, deck + Game::cardCount, [=](Card c) { return c.year == y; }) == 20);
}

TEST_CASE("Review preserves first-attempt results for all scores", "[game]") {
    for (int seed = 0; seed <= Game::cardCount; seed++) {
        CAPTURE(seed);
        std::mt19937 rng(seed);
        Game g;
        g.start(rng);
        for (int i = 0; i < Game::cardCount; i++) {
            int y = g.current().year;
            g.pick(i < seed ? y : y == 11 ? 14 : 11);
            g.pick(y);
            REQUIRE((g.valid() && g.answered() == i + 1));
            g.advance();
        }
        REQUIRE((g.done() && g.correct() == seed));
        g.start(rng, true);
        REQUIRE(g.end == Game::cardCount - seed);
        for (int i = 0; i < g.end; i++) {
            g.pick(g.current().year == 11 ? 14 : 11);
            g.advance();
        }
        REQUIRE(g.pos == 0);
        while (!g.done()) {
            g.pick(g.current().year);
            g.advance();
        }
        REQUIRE((g.correct() == seed && g.valid()));
    }
}
