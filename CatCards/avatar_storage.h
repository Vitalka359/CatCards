#pragma once
#include <cstdint>
#include <memory>

namespace avatar {
inline constexpr int side = 256;
struct Picture {
    std::uint32_t themed = 0;
    std::uint8_t pixels[side * side * 4]{};
};

std::unique_ptr<Picture> loadPicture();
bool savePicture(const Picture *picture);
} // namespace avatar
