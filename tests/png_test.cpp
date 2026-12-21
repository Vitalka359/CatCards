#include "avatar_storage.h"
#include "png_header.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_message.hpp>

TEST_CASE("PNG dimensions must be between 1 and 8192 on both axes", "[avatar]") {
    avatar::PngHeader header{137, 80,  78,  71,  13, 10, 26, 10, 0, 0, 0, 13,
                             'I', 'H', 'D', 'R', 0,  0,  32, 0,  0, 0, 0, 1};
    REQUIRE(avatar::validPngHeader(header));
    for (std::size_t offset : {16u, 20u}) {
        CAPTURE(offset);
        auto changed = header;
        changed[offset + 2] = 0;
        changed[offset + 3] = 0;
        CHECK_FALSE(avatar::validPngHeader(changed));
        changed[offset + 2] = 32;
        changed[offset + 3] = 1;
        CHECK_FALSE(avatar::validPngHeader(changed));
        changed[offset] = 0xff;
        CHECK_FALSE(avatar::validPngHeader(changed));
    }
}

TEST_CASE("PNG signature and IHDR must precede the dimensions", "[avatar]") {
    avatar::PngHeader header{137, 80,  78,  71,  13, 10, 26, 10, 0, 0, 0, 13,
                             'I', 'H', 'D', 'R', 0,  0,  0,  1,  0, 0, 0, 1};
    REQUIRE(avatar::validPngHeader(header));
    for (std::size_t i = 0; i < 16; ++i) {
        CAPTURE(i);
        auto changed = header;
        changed[i] ^= 1;
        CHECK_FALSE(avatar::validPngHeader(changed));
    }
}

TEST_CASE("Stored avatars require an exact record size and a binary theme flag", "[avatar]") {
    auto picture = std::make_unique<avatar::Picture>();
    constexpr auto size = sizeof(avatar::Picture);
    CHECK(avatar::validPicture(*picture, size));
    CHECK_FALSE(avatar::validPicture(*picture, 0));
    CHECK_FALSE(avatar::validPicture(*picture, size - 1));
    CHECK_FALSE(avatar::validPicture(*picture, size + 1));

    picture->themed = 1;
    CHECK(avatar::validPicture(*picture, size));
    picture->themed = 2;
    CHECK_FALSE(avatar::validPicture(*picture, size));
}
