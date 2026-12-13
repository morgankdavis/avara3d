//
//  Texture.h
//  avara3d
//
//  Created by Morgan Davis on 2/7/24.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_MATERIAL_TEXTURE_H
#define AVARA3D_VISUAL_MATERIAL_TEXTURE_H

#include <atomic>
#include <climits>
#include <memory>
#include <variant>

#include "a3d/Id.h"
#include "a3d/util/Bitmask.h"

namespace a3d {

class CubeImage;
class Image;

/**
 * @brief Holds a shared Image or CubeImage for use in rendering.
 *
 * Copying a Texture shares the underlying image. Each TextureBinding
 * specifies how to sample the Texture and whether to use mesh UVs.
 */
class Texture {

public:
    // [Public Types]

    /** @brief Holds a shared Image or CubeImage, or std::monostate for an empty Texture. */
    using Contents = std::variant<std::monostate, std::shared_ptr<Image>, std::shared_ptr<CubeImage>>;

    // [Public Lifecycle Functions]

    /** @brief Creates an empty Texture. */
    Texture();

    /** @brief Creates a Texture with the supplied @p contents. */
    explicit Texture(const Contents& contents);

    Texture(const Texture& other);
    Texture& operator=(const Texture& other);

    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    ~Texture();

    // [Public Member Functions]

    /** @brief Returns the shared image or cubemap contents. */
    const Contents&          contents() const;

    /** @brief Sets the shared image or cubemap contents. */
    void                     contents(const Contents& contents);

    // [Internal Types]

    enum class DirtyMask : uint32_t {
        None     = 0,
        Contents = 1 << 0,
        All      = UINT_MAX
    };

    // [Internal Member Functions]

    TextureId id() const noexcept;

    DirtyMask dirtyMask() const;
    void      dirtyMask(DirtyMask mask);

private:
    // [Private Member Variables]

    TextureId                _id;
    Contents                 _contents;
    DirtyMask                _dirtyMask;
};

namespace util::bitmask {

    template<>
    struct enable_ops<Texture::DirtyMask> : std::true_type {};

} // namespace util::bitmask
} // namespace a3d

#endif // AVARA3D_VISUAL_MATERIAL_TEXTURE_H
