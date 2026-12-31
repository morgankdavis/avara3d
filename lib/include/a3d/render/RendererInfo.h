//
//  RendererInfo.h
//  avara3d
//
//  Created by Morgan Davis on 12/28/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_RENDERERINFO_H
#define AVARA3D_RENDER_RENDERERINFO_H

#include <string>

namespace a3d {

/**
 * @brief Graphics API and device information captured at renderer initialization.
 *
 * VisualWorld::rendererInfo() returns a copy. Unavailable driver strings are empty.
 * A browser or graphics translation layer may supply generic device information.
 */
struct RendererInfo {
    std::string api;     ///< Graphics API name ("opengl", "opengl es" or "webgl").
    std::string version; ///< Version string reported by the graphics API.
    std::string vendor;  ///< Vendor string reported by the graphics API.
    std::string gpu;     ///< Renderer or device name reported by the graphics API.
};

} // namespace a3d

#endif // AVARA3D_RENDER_RENDERERINFO_H
