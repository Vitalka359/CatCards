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
    for (int y : years)
        assert(std::count_if(deck, deck + N, [=](Card c) { return c.year == y; }) == 20);
    for (int seed = 0; seed <= N; seed++) {
        std::mt19937 rng(seed);
        Game g;
        g.start(rng);
        for (int i = 0; i < N; i++) {
            int y = g.current().year;
            g.pick(i < seed ? y : y == 11 ? 14 : 11);
            g.pick(y);
            assert(g.valid() && g.answered() == i + 1);
            g.advance();
        }
        assert(g.done() && g.correct() == seed);
        g.start(rng, true);
        assert(g.end == N - seed);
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
