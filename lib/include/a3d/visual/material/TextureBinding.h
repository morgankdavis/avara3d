//
//  TextureBinding.h
//  avara3d
//
//  Created by Morgan Davis on 10/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_MATERIAL_TEXTUREBINDING_H
#define AVARA3D_VISUAL_MATERIAL_TEXTUREBINDING_H

#include <cstdint>
#include <memory>
#include <optional>

#include "a3d/Math.h"
#include "a3d/visual/material/Sampler.h"

namespace a3d {

class Texture;

/**
 * @brief Associates a shared Texture with a Sampler and an optional UV mapping.
 *
 * Copies share the Texture and keep independent Sampler and UV mapping values.
 * By default, the binding selects UV channel 0 with an identity transform.
 * Use std::nullopt for sampling that does not use mesh UVs, such as a skybox.
 */
class TextureBinding {

public:
    // [Public Types]

    /**
     * @brief Describes the mesh UV channel and transform for this binding.
     *
     * Mesh textures use channel 0 or 1. A missing mapping or an unavailable
     * channel gives that property the magenta fallback color. Ground generates
     * channel 0 from world-space XZ and also accepts std::nullopt.
     *
     * The shader applies the affine transform to the selected coordinates
     * before sampling. It uses the first two components of transform * (u, v, 1).
     * The third column holds the translation. A ground binding with no mapping
     * uses the identity transform.
     */
    struct UVMapping {
        std::uint8_t channel {0};        ///< Zero-based index of the mesh UV channel.
        math::mat3   transform {1.0f};   ///< UV transform, initially the identity matrix.
    };

    // [Public Lifecycle Functions]

    /**
     * @brief Binds @p texture with @p sampler, UV channel 0, and an identity transform.
     * @throws std::invalid_argument if @p texture is null.
     */
    explicit TextureBinding(std::shared_ptr<Texture> texture,
                            Sampler                  sampler = {});

    /**
     * @brief Binds @p texture with @p sampler and the supplied @p uvMapping.
     *
     * Pass std::nullopt if sampling does not use mesh UVs.
     *
     * @throws std::invalid_argument if @p texture is null.
     */
    explicit TextureBinding(std::shared_ptr<Texture> texture,
                            Sampler                  sampler,
                            std::optional<UVMapping> uvMapping);

    // [Public Member Functions]

    /** @brief Returns the shared Texture. */
    const std::shared_ptr<Texture>& texture() const;

    /**
     * @brief Replaces the Texture while preserving the Sampler and UV mapping.
     * @throws std::invalid_argument if @p texture is null.
     */
    void                            texture(std::shared_ptr<Texture> texture);

    /** @brief Returns a mutable reference to this binding's Sampler. */
    Sampler&                        sampler();

    /** @brief Returns a read-only reference to this binding's Sampler. */
    const Sampler&                  sampler() const;

    /** @brief Replaces this binding's Sampler. */
    void                            sampler(Sampler sampler);

    /** @brief Returns a mutable reference to the optional UV mapping. */
    std::optional<UVMapping>&       uvMapping();

    /** @brief Returns a read-only reference to the optional UV mapping. */
    const std::optional<UVMapping>& uvMapping() const;

    /** @brief Sets the UV mapping. Pass std::nullopt to clear it. */
    void                            uvMapping(std::optional<UVMapping> mapping);

private:
    std::shared_ptr<Texture> _texture;
    Sampler                  _sampler;
    std::optional<UVMapping> _uvMapping;
};

} // namespace a3d

#endif // AVARA3D_VISUAL_MATERIAL_TEXTUREBINDING_H
