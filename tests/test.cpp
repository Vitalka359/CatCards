#ifdef NDEBUG
#undef NDEBUG
#endif
#include "game.h"
#include <cassert>
#include <set>
#include <string>
int main() {
    std::set<std::wstring> terms;
    for (auto c : deck)
        assert(terms.insert(c.term).second && *c.meaning && *c.example);
    for (int y : Game::standards)
        assert(std::count_if(deck, deck + Game::cardCount, [=](Card c) { return c.year == y; }) == 20);
    for (int seed = 0; seed <= Game::cardCount; seed++) {
        std::mt19937 rng(seed);
        Game g;
        g.start(rng);
        for (int i = 0; i < Game::cardCount; i++) {
            int y = g.current().year;
            g.pick(i < seed ? y : y == 11 ? 14 : 11);
            g.pick(y);
            assert(g.valid() && g.answered() == i + 1);
            g.advance();
        }
        assert(g.done() && g.correct() == seed);
        g.start(rng, true);
        assert(g.end == Game::cardCount - seed);
        for (int i = 0; i < g.end; i++) {
            g.pick(g.current().year == 11 ? 14 : 11);
            g.advance();
        }
        assert(g.pos == 0);
        while (!g.done()) {
            g.pick(g.current().year);
            g.advance();
        }
        assert(g.correct() == seed && g.valid());
    }
}
