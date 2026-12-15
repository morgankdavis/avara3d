// #include <catch2/catch_test_macros.hpp>
//
// #include <cmath>
// #include <stdexcept>
//
// #include "a3d/Color.h"
//
// using namespace a3d;
// using namespace a3d::math;
//
// TEST_CASE("Color decodes sRGB swatches to linear RGB", "[color]") {
//
//     const u8vec3 bytes {109, 136, 164};
//     const Color  color {bytes};
//
//     CHECK(std::abs(color.r() - 0.152926f) < 0.000001f);
//     CHECK(std::abs(color.g() - 0.246201f) < 0.000001f);
//     CHECK(std::abs(color.b() - 0.371238f) < 0.000001f);
//     CHECK(color.a() == 1.0f);
//     CHECK(color.u8rgb() == bytes);
//     CHECK(Color("#6D88A4").rgba() == color.rgba());
//     CHECK(Color("6d88a4").rgba() == color.rgba());
// }
//
// TEST_CASE("Color keeps alpha linear and independent of RGB", "[color]") {
//
//     const Color color {u8vec4 {109, 136, 164, 128}};
//
//     CHECK(color.rgb() == Color("#6D88A4").rgb());
//     CHECK(color.a() == 128.0f / 255.0f);
//     CHECK(Color(0x6D88A480u).rgba() == color.rgba());
//     CHECK(Color("#6d88a480").rgba() == color.rgba());
//     CHECK(Color("6D88A480").rgba() == color.rgba());
//     CHECK(Color("#6D88A400").rgb() == color.rgb());
// }
//
// TEST_CASE("Color distinguishes linear intensity from sRGB gray", "[color]") {
//
//     const Color gray {0.5f};
//
//     CHECK(gray.rgb() == vec3(0.5f));
//     CHECK(gray.u8rgb() == u8vec3(188));
//     CHECK(Color(0.0f, 0.5f, 1.0f, 0.5f).u8rgba() == u8vec4(0, 188, 255, 128));
//     CHECK(Color::DarkGray().u8rgb() == u8vec3(64));
//     CHECK(Color::Gray().u8rgb() == u8vec3(128));
//     CHECK(Color::LightGray().u8rgb() == u8vec3(191));
//     CHECK(Color::Orange().u8rgb() == u8vec3(255, 165, 0));
// }
//
// TEST_CASE("Color round-trips every sRGB and alpha byte", "[color]") {
//
//     for (int i = 0; i <= 255; ++i) {
//         CAPTURE(i);
//         const auto   value = static_cast<u8>(i);
//         const u8vec4 bytes {value, value, value, value};
//         CHECK(Color(bytes).u8rgba() == bytes);
//     }
// }
//
// TEST_CASE("Color rejects malformed hexadecimal text", "[color]") {
//
//     CHECK_THROWS_AS(Color("#123"), std::invalid_argument);
//     CHECK_THROWS_AS(Color("6D88AG"), std::invalid_argument);
//     CHECK_THROWS_AS(Color("#6D88A4X0"), std::invalid_argument);
// }
