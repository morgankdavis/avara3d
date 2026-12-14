//
//  Texture.h
//  avara3d
//
//  Created by Morgan Davis on 2/7/24.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_MATERIAL_TEXTURE_H
#define AVARA3D_VISUAL_MATERIAL_TEXTURE_H

#include <memory>
#include <variant>

namespace a3d {

class CubeImage;
class Image;

/**
 * @brief A shared, read-only image or cubemap.
 *
 * Copying a Texture shares its pixels. Replace the Texture to change images.
 * Once published, the image and its pixel storage must remain unchanged
 * through all aliases. TextureBinding requires a non-null image.
 */
using Texture = std::variant<std::shared_ptr<const Image>, std::shared_ptr<const CubeImage>>;

} // namespace a3d

#endif // AVARA3D_VISUAL_MATERIAL_TEXTURE_H
