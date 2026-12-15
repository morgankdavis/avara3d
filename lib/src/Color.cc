//
//  Color.cc
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/Color.h"

#include <stdexcept>
#include <string_view>

using namespace a3d::math;
using namespace std;

namespace a3d {

// [Public Static Member Functions]

Color Color::Black() {
    return {0.0f, 0.0f, 0.0f, 1.0f};
}

Color Color::DarkGray() {
    return Color(u8vec3 {64});
}

Color Color::Gray() {
    return Color(u8vec3 {128});
}

Color Color::LightGray() {
    return Color(u8vec3 {191});
}

Color Color::White() {
    return {1.0f, 1.0f, 1.0f, 1.0f};
}

Color Color::Maroon() {
    return Color(u8vec3 {128, 0, 0});
}

Color Color::Red() {
    return {1.0f, 0.0f, 0.0f, 1.0f};
}

Color Color::Orange() {
    return Color(u8vec3 {255, 165, 0});
}

Color Color::Yellow() {
    return {1.0f, 1.0f, 0.0f, 1.0f};
}

Color Color::Olive() {
    return Color(u8vec3 {128, 128, 0});
}

Color Color::Lime() {
    return {0.0f, 1.0f, 0.0f, 1.0f};
}

Color Color::Green() {
    return Color(u8vec3 {0, 128, 0});
}

Color Color::Cyan() {
    return {0.0f, 1.0f, 1.0f, 1.0f};
}

Color Color::Blue() {
    return {0.0f, 0.0f, 1.0f, 1.0f};
}

Color Color::Navy() {
    return Color(u8vec3 {0, 0, 128});
}

Color Color::Teal() {
    return Color(u8vec3 {0, 128, 128});
}

Color Color::Magenta() {
    return {1.0f, 0.0f, 1.0f, 1.0f};
}

Color Color::Purple() {
    return Color(u8vec3 {128, 0, 128});
}

Color Color::Brown() {
    return Color(u8vec3 {153, 102, 51});
}

Color Color::Random() {
    return Color(u8vec3(uniform_linear(0, 255), uniform_linear(0, 255), uniform_linear(0, 255)));
}

namespace {

    // [Private Non-Member Prototypes]

    u8vec4  ParseHexColor(string_view hex);
    int     HexNibble(char c);
    bool    ParseHexByte(const char* s, u8& out);
    uint8_t FloatToU8(float x);

} // namespace

// [Public Lifecycle Functions]

Color::Color():
    _rgba {1.0, 1.0, 1.0, 1.0} {}

Color::Color(const vec3& rgb):
    _rgba {vec4 {math::clamp_01(rgb), 1.0f}} {}

Color::Color(float r, float g, float b):
    Color(math::vec3 {r, g, b}) {}

Color::Color(const vec4& rgba):
    _rgba {math::clamp_01(rgba)} {}

Color::Color(float r, float g, float b, float a):
    Color(math::vec4 {r, g, b, a}) {}

Color::Color(const u8vec3& irgb):
    Color(u8vec4 {irgb, 255}) {}

Color::Color(const u8vec4& irgba):
    _rgba {math::srgb_to_linear(vec4 {
        float(irgba.r) / 255.0f,
        float(irgba.g) / 255.0f,
        float(irgba.b) / 255.0f,
        float(irgba.a) / 255.0f,
    })} {}

Color::Color(float white):
    _rgba {math::clamp_01(white), math::clamp_01(white), math::clamp_01(white), 1.0f} {}

Color::Color(uint32_t color):
    Color(u8vec4 {static_cast<u8>(color >> 24), static_cast<u8>(color >> 16),
                  static_cast<u8>(color >> 8), static_cast<u8>(color)}) {}

Color::Color(const string& hexString):
    Color(ParseHexColor(hexString)) {}

// [Public Member Functions]

float Color::r() const {
    return _rgba.r;
}

float Color::g() const {
    return _rgba.g;
}

float Color::b() const {
    return _rgba.b;
}

float Color::a() const {
    return _rgba.a;
}

uint8_t Color::u8r() const {
    return FloatToU8(math::linear_to_srgb(_rgba.r));
}

uint8_t Color::u8g() const {
    return FloatToU8(math::linear_to_srgb(_rgba.g));
}

uint8_t Color::u8b() const {
    return FloatToU8(math::linear_to_srgb(_rgba.b));
}

uint8_t Color::u8a() const {
    return FloatToU8(_rgba.a);
}

vec3 Color::rgb() const {
    return vec3(_rgba);
}

vec4 Color::rgba() const {
    return _rgba;
}

u8vec3 Color::u8rgb() const {
    return u8vec3 {u8r(), u8g(), u8b()};
}

u8vec4 Color::u8rgba() const {
    return u8vec4 {u8r(), u8g(), u8b(), u8a()};
}

namespace {

    // [Private Non-Member Functions]

    u8vec4 ParseHexColor(string_view hex) {

        if (hex.starts_with('#')) {
            hex.remove_prefix(1);
        }

        u8vec4 rgba {0, 0, 0, 255};
        if ((hex.size() != 6 && hex.size() != 8) || !ParseHexByte(hex.data(), rgba.r)
            || !ParseHexByte(hex.data() + 2, rgba.g) || !ParseHexByte(hex.data() + 4, rgba.b)
            || (hex.size() == 8 && !ParseHexByte(hex.data() + 6, rgba.a))) {
            throw invalid_argument("Invalid hexadecimal color string.");
        }

        return rgba;
    }

    int HexNibble(char c) {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return 10 + (c - 'a');
        }
        if (c >= 'A' && c <= 'F') {
            return 10 + (c - 'A');
        }
        return -1;
    }

    bool ParseHexByte(const char* s, u8& out) {
        const int hi = HexNibble(s[0]);
        const int lo = HexNibble(s[1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out = static_cast<u8>((hi << 4) | lo);
        return true;
    }

    uint8_t FloatToU8(float x) {
        if (!math::is_finite(x)) {
            return 0;
        }
        x = math::clamp(x, 0.0f, 1.0f);
        return static_cast<uint8_t>(math::round(x * 255.0f));
    }

} // namespace
} // namespace a3d
