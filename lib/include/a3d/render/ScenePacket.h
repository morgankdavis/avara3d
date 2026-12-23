//
//  ScenePacket.h
//  avara3d
//
//  Created by Morgan Davis on 1/3/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_SCENEPACKET_H
#define AVARA3D_RENDER_SCENEPACKET_H

#include <cstdint>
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
class MeshElement;
class Node;

// [Internal Types]

// Mesh, material and light pointers borrow scene objects for this frame.
struct ScenePacket {

    // [Internal Types]

    enum class Style : uint8_t {
        Normal,
        Wireframe,
        WireframeOverlay
    };

    struct Item {
        Mesh*           mesh         = nullptr;
        VertexLayout    layout       = VertexLayout::None;
        uint32_t        elementIndex = 0;
        MeshElement*    element      = nullptr;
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

    std::vector<Item>         items                  = {};
    Background                background             = {};
    std::optional<Surface>    surface                = {};
    std::optional<Ground>     ground                 = {};
    std::optional<Fog>        fog                    = {};
    std::optional<Atmosphere> atmosphere             = {};
    std::vector<Node*>        lightNodes             = {};
    bool                      defaultLightingEnabled = false;
    std::vector<Line>         lines                  = {};
};

} // namespace a3d

#endif // AVARA3D_RENDER_SCENEPACKET_H
