//
//  Color.h
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_COLOR_H
#define AVARA3D_COLOR_H

#include <cstdint>
#include <string>

#include "a3d/Math.h"

namespace a3d {

/**
 * @brief Stores linear RGB and straight alpha as floats in [0, 1].
 *
 * Floating-point constructors take linear RGB and clamp each component to [0, 1].
 * The 8-bit, packed integer and hexadecimal constructors decode sRGB to linear RGB.
 * Named colors use the sRGB swatches listed below. Alpha is always linear and
 * independent of RGB.
 *
 * Use rgb() or rgba() for lighting and shader uniforms. The 8-bit accessors
 * encode RGB as sRGB and round all components to the nearest byte.
 *
 * @par Example
 * These inputs describe the same color to the precision shown.
 * @code{.cpp}
 * const a3d::Color bytes {a3d::math::u8vec3 {109, 136, 164}};
 * const a3d::Color hex {"#6D88A4"};
 * const a3d::Color linear {0.152926f, 0.246201f, 0.371238f};
 * @endcode
 *
 * @note `Color(0.5f)` is 50% linear intensity. Its sRGB byte value is 188.
 * Color::Gray() uses sRGB byte 128, which is about 0.216 in linear RGB.
 */
class Color {

public:
    // [Public Static Member Functions]

    /** @brief Returns opaque black (sRGB `#000000`). */
    static Color Black();

    /** @brief Returns opaque dark gray (sRGB `#404040`). */
    static Color DarkGray();

    /** @brief Returns opaque gray (sRGB `#808080`). */
    static Color Gray();

    /** @brief Returns opaque light gray (sRGB `#BFBFBF`). */
    static Color LightGray();

    /** @brief Returns opaque white (sRGB `#FFFFFF`). */
    static Color White();

    /** @brief Returns opaque maroon (sRGB `#800000`). */
    static Color Maroon();

    /** @brief Returns opaque red (sRGB `#FF0000`). */
    static Color Red();

    /** @brief Returns opaque orange (sRGB `#FFA500`). */
    static Color Orange();

    /** @brief Returns opaque yellow (sRGB `#FFFF00`). */
    static Color Yellow();

    /** @brief Returns opaque olive (sRGB `#808000`). */
    static Color Olive();

    /** @brief Returns opaque lime (sRGB `#00FF00`). */
    static Color Lime();

    /** @brief Returns opaque green (sRGB `#008000`). */
    static Color Green();

    /** @brief Returns opaque cyan (sRGB `#00FFFF`). */
    static Color Cyan();

    /** @brief Returns opaque blue (sRGB `#0000FF`). */
    static Color Blue();

    /** @brief Returns opaque navy (sRGB `#000080`). */
    static Color Navy();

    /** @brief Returns opaque teal (sRGB `#008080`). */
    static Color Teal();

    /** @brief Returns opaque magenta (sRGB `#FF00FF`). */
    static Color Magenta();

    /** @brief Returns opaque purple (sRGB `#800080`). */
    static Color Purple();

    /** @brief Returns opaque brown (sRGB `#996633`). */
    static Color Brown();

    /** @brief Returns an opaque color with independently randomized sRGB bytes. */
    static Color Random();

    // [Public Lifecycle Functions]

    /** @brief Creates opaque white. */
    Color();

    /** @brief Creates an opaque color from linear RGB components. */
    explicit Color(const math::vec3& rgb);

    /** @brief Creates an opaque color from linear RGB components. */
    Color(float r, float g, float b);

    /** @brief Creates a color from linear RGB components and linear alpha. */
    explicit Color(const math::vec4& rgba);

    /** @brief Creates a color from linear RGB components and linear alpha. */
    Color(float r, float g, float b, float a);

    /** @brief Creates an opaque color from 8-bit sRGB components. */
    explicit Color(const math::u8vec3& irgb);

    /** @brief Creates a color from 8-bit sRGB components and 8-bit linear alpha. */
    explicit Color(const math::u8vec4& irgba);

    /** @brief Creates an opaque grayscale color with linear intensity @p white. */
    explicit Color(float white);

    /** @brief Creates a color from packed `0xRRGGBBAA` bytes with sRGB color and linear alpha. */
    explicit Color(uint32_t color);

    /**
     * @brief Creates a color from hexadecimal sRGB text with optional linear alpha.
     *
     * Supported forms are `RRGGBB`, `#RRGGBB`, `RRGGBBAA`, and `#RRGGBBAA`.
     * Omitting the alpha byte makes the color opaque.
     *
     * @throws std::invalid_argument if @p hexString does not use a supported
     * format or contains non-hexadecimal characters.
     */
    explicit Color(const std::string& hexString);

    // TODO: operator*, operator[]

    // [Public Member Functions]

    /** @brief Returns the linear red component. */
    float        r() const;

    /** @brief Returns the linear green component. */
    float        g() const;

    /** @brief Returns the linear blue component. */
    float        b() const;

    /** @brief Returns linear alpha in [0, 1]. */
    float        a() const;

    /** @brief Returns the red component as an 8-bit sRGB value. */
    uint8_t      u8r() const;

    /** @brief Returns the green component as an 8-bit sRGB value. */
    uint8_t      u8g() const;

    /** @brief Returns the blue component as an 8-bit sRGB value. */
    uint8_t      u8b() const;

    /** @brief Returns linear alpha rounded to an 8-bit value. */
    uint8_t      u8a() const;

    /** @brief Returns the linear RGB components. */
    math::vec3   rgb() const;

    /** @brief Returns the linear RGB components and linear alpha. */
    math::vec4   rgba() const;

    /** @brief Returns 8-bit sRGB components. */
    math::u8vec3 u8rgb() const;

    /** @brief Returns 8-bit sRGB components and 8-bit linear alpha. */
    math::u8vec4 u8rgba() const;

private:
    // [Private Member Variables]

    math::vec4 _rgba;
};

} // namespace a3d

#endif // AVARA3D_COLOR_H
