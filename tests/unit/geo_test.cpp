#include "pch.h"

#include <cstddef>
#include <cstring>

#include "doctest/doctest.h"
#include "game/geo.h"

namespace test_geo_runtime {
    void Reset_();
    s_nebula* Nebula_(int index);
    void Set_Nebula_Picture_(int type, s_animation_header* animation);
}

namespace {
    struct s_nebula_runtime_scope {
        game::s_galaxy_geometry saved_geometry = game::current_state.geometry;
        std::array<uint8_t, sizeof(MOX::nebula_pict_seg)> saved_pictures;

        s_nebula_runtime_scope() {
            memcpy(saved_pictures.data(), MOX::nebula_pict_seg, sizeof(MOX::nebula_pict_seg));
        }

        ~s_nebula_runtime_scope() {
            game::current_state.geometry = saved_geometry;
            memcpy(MOX::nebula_pict_seg, saved_pictures.data(), sizeof(MOX::nebula_pict_seg));
        }
    };

    struct s_nebula_animation {
        s_animation_header header;
        uint32_t frame_offsets[1];
        uint8_t padding[8];
        uint8_t pixels[6];
    };

    void Prepare_Nebula_(s_nebula_animation* animation) {
        test_geo_runtime::Reset_();
        std::memset(animation, 0, sizeof(*animation));

        animation->header.width = 3;
        animation->header.height = 2;
        animation->header.frame_count = 1;
        animation->frame_offsets[0] =
            static_cast<uint32_t>(offsetof(s_nebula_animation, pixels));

        s_nebula* nebula = test_geo_runtime::Nebula_(0);
        nebula->x = 100;
        nebula->y = 200;
        nebula->type = 0;
        test_geo_runtime::Set_Nebula_Picture_(0, &animation->header);
    }
}

DOCTEST_TEST_CASE("nebula check rejects coordinates truncated onto the first pixel") {
    s_nebula_runtime_scope runtime_scope;
    s_nebula_animation animation = {};
    Prepare_Nebula_(&animation);
    animation.padding[0] = 6;
    animation.pixels[0] = 6;

    const auto& nebula = *test_geo_runtime::Nebula_(0);
    DOCTEST_CHECK(GEO::Point_Is_In_Nebula(100, 200, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(99, 200, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(98, 200, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(100, 199, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(100, 198, nebula));
}

DOCTEST_TEST_CASE("nebula check uses the first animation frame offset") {
    s_nebula_runtime_scope runtime_scope;
    s_nebula_animation animation = {};
    Prepare_Nebula_(&animation);
    animation.pixels[0] = 6;

    DOCTEST_CHECK(GEO::Point_Is_In_Nebula(100, 200, *test_geo_runtime::Nebula_(0)));
}

DOCTEST_TEST_CASE("nebula check rejects pixels beyond the image dimensions") {
    s_nebula_runtime_scope runtime_scope;
    s_nebula_animation animation = {};
    Prepare_Nebula_(&animation);
    std::memset(animation.pixels, 6, sizeof(animation.pixels));

    const auto& nebula = *test_geo_runtime::Nebula_(0);
    DOCTEST_CHECK(GEO::Point_Is_In_Nebula(108, 205, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(109, 200, nebula));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Nebula(100, 206, nebula));
}

DOCTEST_TEST_CASE("nebula scan uses the active geometry in map order") {
    s_nebula_runtime_scope runtime_scope;
    s_nebula_animation animation = {};
    Prepare_Nebula_(&animation);
    animation.pixels[0] = 6;

    auto& world = game::current_state;
    world.geometry.nebulas[1] = world.geometry.nebulas[0];
    world.geometry.nebulas[0].x = 130;
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Some_Nebula(100, 200, GEO::Session_Nebulas_For(world)));
    world.geometry.nebula_count = 2;
    DOCTEST_CHECK(GEO::Point_Is_In_Some_Nebula(100, 200, GEO::Session_Nebulas_For(world)));
    DOCTEST_CHECK(GEO::Point_Is_In_Some_Nebula(130, 200, GEO::Session_Nebulas_For(world)));
    DOCTEST_CHECK_FALSE(GEO::Point_Is_In_Some_Nebula(100, 199, GEO::Session_Nebulas_For(world)));
}