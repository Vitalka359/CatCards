#pragma once
#include "game.h"
#include <cstdint>
#include <vector>

struct State {
    Game game;
    int theme = 0, zoom = 0;
    wchar_t name[101]{};
};
namespace session {
using Bytes = std::vector<std::uint8_t>;
struct Snapshot {
    State state;
    std::uint64_t generation = 0;
};
enum class Result { missing, valid, corrupt, incompatible, inaccessible };
struct Read {
    Result result = Result::missing;
    Snapshot snapshot{};
    const wchar_t *reason = L"";
};
struct Selection {
    int source = -1;
    bool writable = true;
};
Selection select(const Read &a, const Read &b);
const wchar_t *validate(const State &state);
std::uint32_t checksum(const std::uint8_t *bytes, size_t count);
Bytes encode(const Snapshot &snapshot);
Read decode(const Bytes &bytes);
Read decodeSession1(const Bytes &bytes);
} // namespace session
