#include "session.h"

namespace session {
namespace {
using U32 = std::uint32_t;
// Stable little-endian wire format. No native bool, wchar_t or padding on disk.
constexpr U32 magic = 0x32544343, version = 2;
constexpr size_t sizeV2 = 8 * 4 + 2 * Game::cardCount + 202 + 4;
static_assert(Game::cardCount <= 255);
void put(Bytes &b, U32 value) {
    for (unsigned i = 0; i < 4; i++)
        b.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
U32 word(const Bytes &b, size_t at) {
    U32 n = 0;
    for (unsigned i = 0; i < 4; i++)
        n |= U32(b[at + i]) << (8 * i);
    return n;
}
U32 deckId() {
    static const U32 hash = [] {
        Bytes b;
        for (auto &c : deck) {
            put(b, c.year);
            for (auto t = c.term; *t; t++)
                put(b, *t);
            put(b, 0);
        }
        return checksum(b.data(), b.size());
    }();
    return hash;
}
Read reject(const wchar_t *reason, Result status = Result::corrupt) { return {status, {}, reason}; }
Read finish(Snapshot &snapshot, const Bytes &bytes, size_t offset, bool old) {
    bool ended = false;
    for (auto &unit : snapshot.state.name) {
        unsigned c = bytes[offset] | (unsigned(bytes[offset + 1]) << 8);
        offset += 2;
        if (ended && c && !old)
            return reject(L"Лишние данные после имени.");
        unit = ended ? 0 : wchar_t(c);
        if (!c)
            ended = true;
    }
    if (auto error = validate(snapshot.state))
        return reject(error);
    return {Result::valid, snapshot, L""};
}
} // namespace
U32 checksum(const std::uint8_t *bytes, size_t count) {
    U32 crc = ~U32(0);
    while (count--) {
        crc ^= *bytes++;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}
const wchar_t *validate(const State &s) {
    if (s.theme < 0 || s.theme >= 6)
        return L"Неизвестная тема.";
    if (s.zoom && (s.zoom < 80 || s.zoom > 250 || s.zoom % 5))
        return L"Масштаб вне диапазона или не кратен 5%.";
    bool high = false;
    for (wchar_t c : s.name) {
        if (high != (c >= 0xdc00 && c <= 0xdfff))
            return L"Некорректная пара UTF-16 в имени.";
        if (!c)
            return s.game.validationError();
        if (c < 32 || c == 127 || U32(c) > 65535)
            return L"Недопустимый символ в имени.";
        high = c >= 0xd800 && c <= 0xdbff;
    }
    return L"В имени отсутствует завершающий ноль.";
}
Bytes encode(const Snapshot &snapshot) {
    auto &s = snapshot.state;
    auto &g = s.game;
    if (!snapshot.generation || validate(s))
        return {};
    Bytes b;
    b.reserve(sizeV2);
    put(b, magic);
    put(b, version);
    put(b, deckId());
    put(b, U32(snapshot.generation));
    put(b, U32(snapshot.generation >> 32));
    put(b, s.theme);
    put(b, s.zoom);
    b.push_back(g.review);
    b.push_back(g.pos);
    b.push_back(g.end);
    b.push_back(g.choice);
    for (int i = 0; i < Game::cardCount; i++)
        b.push_back(i < g.end ? g.order[i] : 0);
    for (int y : g.answer)
        b.push_back(y);
    bool ended = false;
    for (wchar_t c : s.name) {
        ended = ended || !c;
        b.push_back(ended ? 0 : c & 255);
        b.push_back(ended ? 0 : c >> 8);
    }
    put(b, checksum(b.data(), b.size()));
    return b;
}
Read decode(const Bytes &b) {
    if (b.size() < 8 || word(b, 0) != magic)
        return reject(L"Повреждён заголовок сохранения.");
    if (word(b, 4) != version)
        return reject(L"Эта версия сохранения не поддерживается.", Result::incompatible);
    if (b.size() != sizeV2)
        return reject(L"Неверный размер сохранения.");
    if (checksum(b.data(), b.size() - 4) != word(b, b.size() - 4))
        return reject(L"Не совпадает контрольная сумма CRC32.");
    if (word(b, 8) != deckId())
        return reject(L"Раунд относится к другой колоде.", Result::incompatible);
    Snapshot out;
    out.generation = word(b, 12) | (std::uint64_t(word(b, 16)) << 32);
    if (!out.generation)
        return reject(L"Недопустимый номер сохранения.");
    auto &s = out.state;
    if (word(b, 20) > 5 || word(b, 24) > 250 || b[28] > 1)
        return reject(L"Повреждены настройки или режим игры.");
    s.theme = word(b, 20);
    s.zoom = word(b, 24);
    auto &g = s.game;
    g.review = b[28] != 0;
    g.pos = b[29];
    g.end = b[30];
    g.choice = b[31];
    for (int i = 0; i < Game::cardCount; ++i) {
        g.order[i] = b[32 + i];
        g.answer[i] = b[32 + Game::cardCount + i];
        if (i >= g.end && g.order[i])
            return reject(L"Лишние индексы после конца очереди.");
    }
    return finish(out, b, 32 + 2 * Game::cardCount, false);
}
Read decodeSession1(const Bytes &b) {
    // Session1: original Windows x64 layout, 100 cards, 2-byte UTF-16 units.
    if (Game::cardCount != 100)
        return reject(L"Колода Session1 несовместима.", Result::incompatible);
    if (b.size() != 1032)
        return reject(L"Неизвестный размер Session1.");
    if (word(b, 0) != 1)
        return reject(L"Неизвестная версия Session1.", Result::incompatible);
    if (b[816] > 1)
        return reject(L"Недопустимый флаг разбора Session1.");
    Snapshot out;
    auto &s = out.state;
    auto &g = s.game;
    for (int i = 0; i < Game::cardCount; i++) {
        g.order[i] = int(word(b, 4 + 4 * i));
        g.answer[i] = int(word(b, 404 + 4 * i));
    }
    g.pos = int(word(b, 804));
    g.end = int(word(b, 808));
    g.choice = int(word(b, 812));
    g.review = b[816] != 0;
    s.theme = int(word(b, 820));
    s.zoom = int(word(b, 824));
    return finish(out, b, 828, true);
}
Selection select(const Read &a, const Read &b) {
    auto protectedSlot = [](Result r) { return r == Result::incompatible || r == Result::inaccessible; };
    int selected = a.result == Result::valid ? 0 : -1;
    if (b.result == Result::valid && (selected < 0 || b.snapshot.generation > a.snapshot.generation))
        selected = 1;
    return {selected, !protectedSlot(a.result) && !protectedSlot(b.result)};
}
} // namespace session
