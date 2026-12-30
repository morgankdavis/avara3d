//
//  SceneGlob.h
//  avara3d
//
//  Created by Morgan Davis on 1/3/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_SCENEGLOB_H
#define AVARA3D_RENDER_SCENEGLOB_H

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "a3d/Math.h"
#include "a3d/mesh/AABB.h"
#include "a3d/mesh/Line.h"
#include "a3d/mesh/VertexLayout.h"
#include "a3d/visual/Atmosphere.h"
#include "a3d/visual/Fog.h"
#include "a3d/visual/Ground.h"
#include "a3d/visual/Surface.h"
#include "a3d/visual/material/Material.h"

namespace a3d {

class Mesh;
class Node;

// [Internal Types]

// one owner per distinct mesh. materials and light nodes are still borrowed for this frame
struct SceneGlob {

    // [Internal Types]

    enum class Style : uint8_t {
        Normal,
        Wireframe,
        WireframeOverlay
    };

    struct Item {
        uint32_t        meshIndex    = 0;
        VertexLayout    layout       = VertexLayout::None;
        uint32_t        elementIndex = 0;
        const Material* material     = nullptr;
        math::vec4      tint         = math::vec4(0.0f); // RGB color, alpha blend strength
        Style           style        = Style::Normal;
        math::mat4      model        = math::mat4(1.0f);
        AABB            aabb         = AABB::Zero(); // world space
        float           depth        = 0.0f; // signed view-space Z for transparent sorting
        int             renderOrder  = 0;
    };

    struct Background {
        Material::Property contents    = {};
        math::quat         orientation = math::quat(1.0f);
    };

    // [Internal Member Variables]

    std::optional<Surface>             surface                = {};
    std::optional<Ground>              ground                 = {};
    Background                         background             = {};
    std::optional<Atmosphere>          atmosphere             = {};
    std::optional<Fog>                 fog                    = {};
    std::vector<Item>                  items                  = {};
    std::vector<std::shared_ptr<Mesh>> meshes                 = {};
    std::vector<Node*>                 lightNodes             = {};
    std::vector<Line>                  lines                  = {};
    bool                               defaultLightingEnabled = false;
};

} // namespace a3d

#endif // AVARA3D_RENDER_SCENEGLOB_H
