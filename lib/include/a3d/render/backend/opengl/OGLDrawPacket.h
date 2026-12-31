//
//  OGLDrawPacket.h
//  avara3d
//
//  Created by Morgan Davis on 12/23/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H

#include <forward_list>
#include <optional>
#include <unordered_map>
#include <vector>

#include "a3d/Math.h"
#include "a3d/render/PassAssembly.h"
#include "a3d/render/backend/opengl/GLTypes.h"
#include "a3d/render/backend/opengl/OGLResourceCache.h"

namespace a3d {

// valid for one submission. the assembly and renderer outlive the borrowed items and GPU resources
struct OGLDrawPacket {

    // [Internal Types]

    struct Item {
        const PassAssembly::Item& source;
        const OGLPipeline&        pipeline;
        const OGLMeshElement&     element;
        const OGLMaterial*        material;
    };

    struct BackgroundPass {
        const OGLPipeline&    pipeline;
        const OGLMeshElement& element;
        math::mat3            sampleRotation;
        math::vec4            color;
        OGLTextureBinding     cubemap;
    };

    struct GroundPass {
        const OGLPipeline& pipeline;
        const Ground&      ground;
        const OGLMaterial* material;
    };

    struct LinesPass {
        const OGLPipeline& pipeline;
        math::mat4         model;
        gl::uint_t         vao;
        gl::sizei_t        vertexCount;
    };

    // [Internal Lifecycle Functions]

    OGLDrawPacket()                = default;
    OGLDrawPacket(OGLDrawPacket&&) = default;

    // [Internal Member Variables]

    // both containers preserve material addresses during insertion and packet moves
    std::unordered_map<const Material*, OGLMaterial> materials;
    std::forward_list<OGLMaterial>                   fallbackMaterials;
    std::optional<BackgroundPass>                    backgroundPass;
    std::optional<GroundPass>                        groundPass;
    std::vector<Item>                                items;
    std::optional<LinesPass>                         linesPass;
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H
