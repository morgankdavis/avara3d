//
//  PassAssembly.h
//  avara3d
//
//  Created by Morgan Davis on 12/28/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_PASSASSEMBLY_H
#define AVARA3D_RENDER_PASSASSEMBLY_H

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "a3d/Math.h"
#include "a3d/mesh/Line.h"
#include "a3d/render/PipelineDesc.h"
#include "a3d/visual/Atmosphere.h"
#include "a3d/visual/Fog.h"
#include "a3d/visual/Ground.h"
#include "a3d/visual/Surface.h"
#include "a3d/visual/material/Material.h"

namespace a3d {

class Mesh;
class Node;

// [Internal Types]

struct PassAssembly {

    // [Internal Types]

    struct Item {
        PipelineDesc    desc         = {};
        uint32_t        meshIndex    = 0;
        uint32_t        elementIndex = 0;
        const Material* material     = nullptr;
        math::vec4      tint         = math::vec4(0.0f); // RGB color, alpha blend strength
        math::mat4      model        = math::mat4(1.0f);
        float           depth        = 0.0f; // signed view-space Z of the element bounds center
        int             renderOrder  = 0;
        uint64_t        batchKey     = 0;
        uint32_t        sequence     = 0;
    };

    struct Environment {
        std::optional<Surface>    surface                = {};
        std::optional<Fog>        fog                    = {};
        std::optional<Atmosphere> atmosphere             = {};
        std::vector<Node*>        lightNodes             = {};
        bool                      defaultLightingEnabled = false;
    };

    struct BackgroundPass {
        PipelineDesc       desc        = {};
        Material::Property contents    = {};
        math::quat         orientation = math::quat(1.0f);
    };

    struct GroundPass {
        PipelineDesc          desc   = {};
        std::optional<Ground> ground = {};
    };

    struct LinesPass {
        PipelineDesc      desc  = {};
        math::mat4        model = math::mat4(1.0f); // identity for world-space lines
        std::vector<Line> lines = {};
    };

    // [Internal Member Variables]

    Environment                        environment          = {};
    BackgroundPass                     backgroundPass       = {};
    GroundPass                         groundPass           = {};
    std::vector<Item>                  opaquePassItems      = {};
    std::vector<Item>                  maskPassItems        = {};
    std::vector<Item>                  transparentPassItems = {};
    std::vector<Item>                  wireframePassItems   = {};
    LinesPass                          linesPass            = {};
    std::vector<std::shared_ptr<Mesh>> meshes               = {};
};

} // namespace a3d

#endif // AVARA3D_RENDER_PASSASSEMBLY_H
