#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>

namespace avatar {
inline constexpr int side = 256;
struct Picture {
    std::uint32_t themed = 0;
    std::uint8_t pixels[side * side * 4]{};
};

inline bool validPicture(const Picture &picture, std::size_t size) {
    return size == sizeof(Picture) && picture.themed <= 1;
}

std::unique_ptr<Picture> loadPicture();
bool savePicture(const Picture *picture);
} // namespace avatar
