//
//  RenderEnvironment.h
//  avara3d
//
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_RENDERENVIRONMENT_H
#define AVARA3D_RENDER_RENDERENVIRONMENT_H

#include <optional>
#include <vector>

#include "a3d/visual/Atmosphere.h"
#include "a3d/visual/Fog.h"
#include "a3d/visual/Surface.h"

namespace a3d {

class Node;

// [Internal Types]

struct RenderEnvironment {
    std::optional<Surface>    surface                = {};
    std::optional<Fog>        fog                    = {};
    std::optional<Atmosphere> atmosphere             = {};
    std::vector<Node*>        lightNodes             = {};
    bool                      defaultLightingEnabled = false;
};

} // namespace a3d

#endif // AVARA3D_RENDER_RENDERENVIRONMENT_H
