#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace avatar {
using PngHeader = std::array<std::uint8_t, 24>;
inline constexpr unsigned maxPngSide = 8192;

inline bool validPngHeader(const PngHeader &header) {
    // PNG signature, length of the first chunk, and its type (IHDR).
    constexpr std::array<std::uint8_t, 16> prefix{137, 80, 78, 71, 13,  10,  26,  10,
                                                  0,   0,  0,  13, 'I', 'H', 'D', 'R'};
    if (!std::equal(prefix.begin(), prefix.end(), header.begin()))
        return false;
    for (std::size_t offset : {16u, 20u}) {
        std::uint32_t dimension = 0;
        for (std::size_t i = 0; i < 4; ++i)
            dimension = (dimension << 8) | header[offset + i];
        if (!dimension || dimension > maxPngSide)
            return false;
    }
    return true;
}
} // namespace avatar
