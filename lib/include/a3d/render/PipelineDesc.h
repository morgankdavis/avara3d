//
//  PipelineDesc.h
//  avara3d
//
//  Created by Morgan Davis on 12/23/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_PIPELINEDESC_H
#define AVARA3D_RENDER_PIPELINEDESC_H

#include <cstdint>
#include <cstddef>

#include "a3d/mesh/VertexLayout.h"
#include "a3d/visual/material/Material.h"

namespace a3d {

// [Internal Types]

struct PipelineDesc {

    // [Internal Types]

    enum class DepthFunc : uint8_t {
        Less,
        Lequal,
        Equal,
        Greater,
        Gequal,
        Notequal,
        Always,
        Never
    };

    enum class ShaderKind : uint8_t {
        Skybox,
        Ground,
        Default,
        Wireframe,
        Lines
    };

    enum class PassKind : uint8_t {
        // The renderer submits passes in an explicit order.
        Background,
        Ground,
        Opaque,
        Mask,
        Transparent,
        Wireframe,
        Lines
    };

    // [Internal Member Variables]

    // keep PipelineDescHash() and PassSorter.cc's PackPipelineState() in sync with these fields.
    PassKind                passKind        = PassKind::Opaque;
    ShaderKind              shaderKind      = ShaderKind::Default;
    VertexLayout            vertexLayoutKey = VertexLayout::None;
    Material::FillMode      fillMode        = Material::FillMode::Fill;
    Material::BlendFunction blendFunction   = Material::BlendFunction::Disabled;
    bool                    doubleSided     = false;
    bool                    depthTest       = true;
    bool                    depthWrite      = true;
    DepthFunc               depthFunc       = DepthFunc::Less;
    bool                    polygonOffset   = false; // enabled for wireframe

    bool                    operator==(const PipelineDesc&) const = default;
};

// [Internal Functions]

struct PipelineDescHash { // for unordered_map
    size_t operator()(const PipelineDesc& desc) const noexcept;
};

} // namespace a3d

#endif // AVARA3D_RENDER_PIPELINEDESC_H
