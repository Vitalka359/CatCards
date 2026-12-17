#ifdef NDEBUG
#undef NDEBUG
#endif
#include "session.h"
#include <cassert>
#include <cstring>
#include <limits>

using namespace session;
void setWord(Bytes &bytes, size_t at, std::uint32_t v) {
    for (unsigned i = 0; i < 4; ++i)
        bytes.at(at + i) = std::uint8_t(v >> (8 * i));
}
void seal(Bytes &b) { setWord(b, b.size() - 4, checksum(b.data(), b.size() - 4)); }
void roundTrip(const State &state) {
    auto bytes = encode({state, 42});
    assert(!bytes.empty());
    auto copy = decode(bytes);
    assert(copy.result == Result::valid);
    assert(encode(copy.snapshot) == bytes);
}
int main() {
    assert(checksum(reinterpret_cast<const std::uint8_t *>("123456789"), 9) == 0xcbf43926);
    State s;
    std::mt19937 rng(359);
    s.game.start(rng);
    s.name[0] = 0xd83d;
    s.name[1] = 0xde3a;
    auto bytes = encode({s, 7});
    assert(bytes.size() == 438);
    for (size_t n = 0; n < bytes.size(); ++n) {
        assert(decode(Bytes(bytes.begin(), bytes.begin() + n)).result != Result::valid);
        for (int bit = 0; bit < 8; ++bit) {
            auto broken = bytes;
            broken[n] ^= 1u << bit;
            assert(decode(broken).result != Result::valid);
        }
    }
    auto longer = bytes;
    longer.push_back(0);
    assert(decode(longer).result == Result::corrupt);
    for (auto at : {8, 20, 24, 28, 29, 30, 31, 32, 132, 232}) {
        auto bad = bytes;
        bad[at] = at == 232 ? 0 : 255;
        if (at == 232)
            bad[233] = 0;
        seal(bad);
        assert(decode(bad).result != Result::valid);
    }
    auto first = decode(bytes), second = decode(encode({s, 8}));
    Read corrupt{Result::corrupt}, unknown{Result::incompatible}, denied{Result::inaccessible};
    assert(select(first, second).source == 1 && select(second, first).source == 0);
    assert(select(first, corrupt).source == 0 && select(corrupt, second).source == 1);
    assert(!select(first, unknown).writable && !select(denied, second).writable);
    assert(select(corrupt, corrupt).source == -1 && select({}, {}).source == -1);
    // Independently construct the historical Win64 Session1 image.
    Bytes old(1032, 0);
    setWord(old, 0, 1);
    setWord(old, 808, Game::cardCount);
    for (int i = 0; i < Game::cardCount; ++i)
        setWord(old, 4 + 4 * i, i);
    setWord(old, 820, 5);
    setWord(old, 824, 125);
    old[828] = 'A';
    auto migrated = decodeSession1(old);
    assert(migrated.result == Result::valid && migrated.snapshot.state.theme == 5);
    assert(migrated.snapshot.state.name[0] == 'A' && migrated.snapshot.state.zoom == 125);
    roundTrip(migrated.snapshot.state);
    old[816] = 2;
    assert(decodeSession1(old).result == Result::corrupt);
    old[816] = 0;
    old[828] = 0;
    old[829] = 0xd8;
    assert(decodeSession1(old).result == Result::corrupt);
    old.pop_back();
    assert(decodeSession1(old).result == Result::corrupt);
    auto invalid = s;
    invalid.zoom = 83;
    assert(validate(invalid));
    invalid = s;
    invalid.name[1] = 0;
    assert(validate(invalid));
    invalid = s;
    std::fill_n(invalid.name, 101, L'x');
    assert(validate(invalid));
    auto &g = s.game;
    g.pick(99);
    assert(!g.choice);
    auto bad = g;
    bad.order[1] = bad.order[0];
    assert(!bad.valid());
    bad = g;
    bad.answer[g.order[10]] = 14;
    assert(!bad.valid());
    bad = g;
    bad.pos = 2;
    assert(!bad.valid());
    bad = g;
    bad.end = Game::cardCount - 1;
    assert(!bad.valid());
    bad = g;
    bad.pos = std::numeric_limits<int>::min();
    assert(!bad.valid());
    for (int i = 0; i < Game::cardCount; i++) {
        roundTrip(s);
        int y = g.current().year;
        g.pick(i % 2 ? y : y == 11 ? 14 : 11);
        roundTrip(s);
        if (!i) {
            bad = g;
            bad.choice = y;
            assert(!bad.valid());
        }
        g.advance();
    }
    roundTrip(s);
    bad = g;
    bad.choice = 14;
    assert(!bad.valid());
    int correctId = g.order[1];
    g.start(rng, true);
    bad = g;
    bad.order[0] = correctId;
    assert(!bad.valid());
    bad = g;
    bad.end--;
    assert(!bad.valid());
    bad = g;
    bad.answer[correctId] = 0;
    assert(!bad.valid());
    while (!g.done()) {
        roundTrip(s);
        g.pick(g.current().year == 11 ? 14 : 11);
        roundTrip(s);
        g.advance();
        roundTrip(s);
        g.pick(g.current().year);
        roundTrip(s);
        g.advance();
    }
    roundTrip(s);
}
