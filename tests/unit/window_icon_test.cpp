#include "pch.h"

#include "doctest/doctest.h"

DOCTEST_TEST_CASE("bundled window icon preserves resolution and transparency") {
    SDL_Surface* icon = SDL_LoadBMP(WINDOW_ICON_PATH);
    DOCTEST_REQUIRE_MESSAGE(icon != nullptr, SDL_GetError());
    DOCTEST_CHECK(icon->w == 256);
    DOCTEST_CHECK(icon->h == 256);

    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    uint8_t alpha = 0;
    DOCTEST_CHECK(SDL_ReadSurfacePixel(icon, 0, 0, &red, &green, &blue, &alpha));
    DOCTEST_CHECK(alpha == 0);
    DOCTEST_CHECK(SDL_ReadSurfacePixel(icon, 128, 10, &red, &green, &blue, &alpha));
    DOCTEST_CHECK(red == 10);
    DOCTEST_CHECK(green == 17);
    DOCTEST_CHECK(blue == 28);
    DOCTEST_CHECK(alpha == 255);
    DOCTEST_CHECK(SDL_ReadSurfacePixel(icon, 128, 48, &red, &green, &blue, &alpha));
    DOCTEST_CHECK(red == 50);
    DOCTEST_CHECK(green == 156);
    DOCTEST_CHECK(blue == 22);
    DOCTEST_CHECK(alpha == 255);

    SDL_DestroySurface(icon);
}
