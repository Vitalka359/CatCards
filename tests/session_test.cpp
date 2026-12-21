#include "session.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_message.hpp>
#include <limits>

using namespace session;
void setWord(Bytes &bytes, size_t at, std::uint32_t v) {
    for (unsigned i = 0; i < 4; ++i)
        bytes.at(at + i) = std::uint8_t(v >> (8 * i));
}
void seal(Bytes &b) { setWord(b, b.size() - 4, checksum(b.data(), b.size() - 4)); }
void roundTrip(const State &state) {
    auto bytes = encode({state, 42});
    REQUIRE(!bytes.empty());
    auto copy = decode(bytes);
    REQUIRE(copy.result == Result::valid);
    REQUIRE(encode(copy.snapshot) == bytes);
}
TEST_CASE("CRC32 matches the reference vector", "[session]") {
    REQUIRE(checksum(reinterpret_cast<const std::uint8_t *>("123456789"), 9) == 0xcbf43926);
}

static State newSession() {
    State s;
    std::mt19937 rng(359);
    s.game.start(rng);
    s.name[0] = 0xd83d;
    s.name[1] = 0xde3a;
    return s;
}

TEST_CASE("Truncated, modified and inconsistent records are rejected", "[session]") {
    auto bytes = encode({newSession(), 7});
    REQUIRE(bytes.size() == 438);
    for (size_t n = 0; n < bytes.size(); ++n) {
        CAPTURE(n);
        REQUIRE(decode(Bytes(bytes.begin(), bytes.begin() + n)).result != Result::valid);
        for (int bit = 0; bit < 8; ++bit) {
            CAPTURE(bit);
            auto broken = bytes;
            broken[n] ^= static_cast<std::uint8_t>(1u << bit);
            REQUIRE(decode(broken).result != Result::valid);
        }
    }
    auto longer = bytes;
    longer.push_back(0);
    REQUIRE(decode(longer).result == Result::corrupt);
    for (auto at : {8, 20, 24, 28, 29, 30, 31, 32, 132, 232}) {
        CAPTURE(at);
        auto bad = bytes;
        bad[at] = at == 232 ? 0 : 255;
        if (at == 232)
            bad[233] = 0;
        seal(bad);
        REQUIRE(decode(bad).result != Result::valid);
    }
}

TEST_CASE("Decoding rejects a zero save generation", "[session]") {
    const auto bytes = encode({newSession(), 0});
    REQUIRE(!bytes.empty());
    REQUIRE(decode(bytes).result == Result::corrupt);
}

TEST_CASE("Newest valid slot wins and inaccessible data is protected", "[session]") {
    const auto s = newSession();
    auto first = decode(encode({s, 7})), second = decode(encode({s, 8}));
    Read corrupt{Result::corrupt}, unknown{Result::incompatible}, denied{Result::inaccessible};
    REQUIRE((select(first, second).source == 1 && select(second, first).source == 0));
    REQUIRE((select(first, corrupt).source == 0 && select(corrupt, second).source == 1));
    REQUIRE((!select(first, unknown).writable && !select(denied, second).writable));
    REQUIRE((select(corrupt, corrupt).source == -1 && select({}, {}).source == -1));
}

TEST_CASE("Invalid zoom and malformed names cannot be saved", "[session]") {
    const auto s = newSession();
    auto invalid = s;
    invalid.name[0] = L'\t';
    REQUIRE(validate(invalid) != nullptr);
    REQUIRE(encode({invalid, 1}).empty());
    invalid = s;
    invalid.zoom = 83;
    REQUIRE(validate(invalid) != nullptr);
    invalid = s;
    invalid.name[1] = 0;
    REQUIRE(validate(invalid) != nullptr);
    invalid = s;
    std::fill_n(invalid.name, 101, L'x');
    REQUIRE(validate(invalid) != nullptr);
}

TEST_CASE("Round and review states survive serialization", "[session]") {
    auto s = newSession();
    std::mt19937 rng(359);
    auto &g = s.game;
    g.pick(99);
    REQUIRE(!g.choice);
    auto bad = g;
    bad.order[1] = bad.order[0];
    REQUIRE(!bad.valid());
    bad = g;
    bad.answer[g.order[10]] = 14;
    REQUIRE(!bad.valid());
    bad = g;
    bad.pos = 2;
    REQUIRE(!bad.valid());
    bad = g;
    bad.end = Game::cardCount - 1;
    REQUIRE(!bad.valid());
    bad = g;
    bad.pos = std::numeric_limits<int>::min();
    REQUIRE(!bad.valid());
    for (int i = 0; i < Game::cardCount; i++) {
        roundTrip(s);
        int y = g.current().year;
        g.pick(i % 2 ? y : y == 11 ? 14 : 11);
        roundTrip(s);
        if (!i) {
            bad = g;
            bad.choice = y;
            REQUIRE(!bad.valid());
        }
        g.advance();
    }
    roundTrip(s);
    bad = g;
    bad.choice = 14;
    REQUIRE(!bad.valid());
    int correctId = g.order[1];
    g.start(rng, true);
    bad = g;
    bad.order[0] = correctId;
    REQUIRE(!bad.valid());
    bad = g;
    bad.end--;
    REQUIRE(!bad.valid());
    bad = g;
    bad.answer[correctId] = 0;
    REQUIRE(!bad.valid());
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
