//
//  RenderPacket.h
//  avara3d
//
//  Created by Morgan Davis on 12/28/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_RENDERPACKET_H
#define AVARA3D_RENDER_RENDERPACKET_H

#include <optional>
#include <vector>

#include "a3d/Math.h"
#include "a3d/mesh/Line.h"
#include "a3d/render/PipelineDesc.h"
#include "a3d/render/RenderEnvironment.h"
#include "a3d/visual/Ground.h"
#include "a3d/visual/material/Material.h"

namespace a3d {

class MeshElement;

// [Internal Types]

struct BackgroundPass {
    PipelineId                pipelineId  = INVALID_PIPELINE_ID;
    PipelineDesc              desc        = {};
    Material::Property        contents    = {};
    math::quat                orientation = math::quat(1.0f);
};

struct GroundPass {
    PipelineId            pipelineId = INVALID_PIPELINE_ID;
    PipelineDesc          desc       = {};
    std::optional<Ground> ground     = {};
};

struct LinesPass {
    PipelineId        pipelineId = INVALID_PIPELINE_ID;
    PipelineDesc      desc       = {};
    math::mat4        model      = math::mat4(1.0f); // identity for world-space lines
    std::vector<Line> lines      = {};
};

struct DrawItem {
    PipelineId      pipelineId   = INVALID_PIPELINE_ID;
    PipelineDesc    desc         = {};
    uint32_t        elementIndex = 0;
    MeshElement*    element      = nullptr;
    const Material* material     = nullptr;
    math::vec4      tint         = math::vec4(0.0f); // RGB color, a blend strength
    math::mat4      model        = math::mat4(1.0);
    float           depth        = 0.0f; // signed view-space Z of the element bounds center
    int             renderOrder  = 0;
    uint64_t        batchKey     = 0;
    uint32_t        sequence     = 0;
};

struct RenderPacket {
    BackgroundPass        backgroundPass       = {};
    GroundPass            groundPass           = {};
    std::vector<DrawItem> opaquePassItems      = {};
    std::vector<DrawItem> maskPassItems        = {};
    std::vector<DrawItem> transparentPassItems = {};
    std::vector<DrawItem> wireframePassItems   = {};
    LinesPass             linesPass            = {};
    RenderEnvironment     environment          = {};
};

} // namespace a3d

#endif // AVARA3D_RENDER_RENDERPACKET_H
