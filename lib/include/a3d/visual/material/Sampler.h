//
//  Sampler.h
//  avara3d
//
//  Created by Morgan Davis on 2/7/24.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_MATERIAL_SAMPLER_H
#define AVARA3D_VISUAL_MATERIAL_SAMPLER_H

#include <cstdint>

namespace a3d {

class Color;
class Image;

/**
 * @brief Describes texture filtering, anisotropy, and coordinate wrapping.
 *
 * Each TextureBinding stores its own Sampler value. Bindings can share a
 * Texture while using different sampling settings.
 */
class Sampler {

public:
    // [Public Types]

    // TODO: don't use GL constants
    /** @brief Selects texture filtering and optional mipmap interpolation. */
    enum class FilterMode : uint16_t {
        Nearest              = 0x2600, ///< Select the nearest texel.
        Linear               = 0x2601, ///< Linearly interpolate neighboring texels.
        NearestMipmapNearest = 0x2700, ///< Nearest texel from the nearest mipmap level.
        LinearMipmapNearest  = 0x2701, ///< Linear texel filtering from the nearest mipmap level.
        NearestMipmapLinear  = 0x2702, ///< Nearest-texel filtering interpolated between mipmap levels.
        LinearMipmapLinear   = 0x2703  ///< Linear texel filtering interpolated between mipmap levels.
    };

    // TODO: don't use GL constants
    /** @brief Selects how texture coordinates outside the image range are wrapped. */
    enum class WrapMode : uint16_t {
        Repeat         = 0x2901, ///< Repeat the texture periodically.
        MirroredRepeat = 0x8370, ///< Repeat while mirroring every other interval.
        ClampToEdge    = 0x812F  ///< Clamp coordinates to the texture edge.
    };

    // [Public Lifecycle Functions]

    /** @brief Creates a Sampler with default filtering, anisotropy, and wrapping state. */
    Sampler();

    Sampler(const Sampler&)            = default;
    Sampler& operator=(const Sampler&) = default;

    Sampler(Sampler&&) noexcept            = default;
    Sampler& operator=(Sampler&&) noexcept = default;

    ~Sampler() = default;

    /** @brief Returns whether all sampling settings match those of @p other. */
    bool       operator==(const Sampler& other) const = default;

    // [Public Member Functions]

    /** @brief Returns the texture minification filter. */
    FilterMode minificationFilter() const;

    /**
     * @brief Sets the texture minification filter.
     *
     * The renderer generates mipmaps the first time a binding requires them
     * for the current texture contents.
     */
    void       minificationFilter(FilterMode mode);

    /** @brief Returns the texture magnification filter. */
    FilterMode magnificationFilter() const;

    /** @brief Sets the magnification filter to FilterMode::Nearest or FilterMode::Linear. */
    void       magnificationFilter(FilterMode mode);

    /** @brief Returns the requested maximum anisotropy. */
    float      maxAnisotropy() const;

    /**
     * @brief Sets the requested maximum anisotropy.
     *
     * The renderer limits anisotropy to the device maximum. Backends that
     * do not support anisotropic filtering ignore this setting.
     *
     * @throws std::invalid_argument if @p max is less than 1.0f.
     */
    void       maxAnisotropy(float max);

    /** @brief Returns the S-coordinate wrap mode. */
    WrapMode   wrapS() const;

    /** @brief Sets the S-coordinate wrap mode. */
    void       wrapS(WrapMode mode);

    /** @brief Returns the T-coordinate wrap mode. */
    WrapMode   wrapT() const;

    /** @brief Sets the T-coordinate wrap mode. */
    void       wrapT(WrapMode mode);

    /** @brief Returns the R-coordinate wrap mode used by cubemap sampling. */
    WrapMode   wrapR() const;

    /** @brief Sets the R-coordinate wrap mode used by cubemap sampling. */
    void       wrapR(WrapMode mode);

private:
    // [Private Member Variables]

    FilterMode _minificationFilter;
    FilterMode _magnificationFilter;
    float      _maxAnisotropy;
    WrapMode   _wrapS;
    WrapMode   _wrapT;
    WrapMode   _wrapR;
};

} // namespace a3d

#endif // AVARA3D_VISUAL_MATERIAL_SAMPLER_H
