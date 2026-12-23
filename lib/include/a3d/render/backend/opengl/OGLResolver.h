//
//  OGLResolver.h
//  avara3d
//
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOLVER_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOLVER_H

#include <optional>

#include "a3d/mesh/primitive/Box.h"
#include "a3d/render/PassAssembly.h"
#include "a3d/render/Renderer.h"
#include "a3d/render/backend/opengl/GLSLProgram.h"
#include "a3d/render/backend/opengl/OGLDrawPacket.h"

namespace a3d {

struct OGLLines;

class OGLResolver {

public:
    // [Internal Lifecycle Functions]

    OGLResolver(OGLResourceCache& cache,
                OGLLines&         lines,
                bool              polygonModeSupported,
                gl::uint_t        environmentBinding);

    // [Internal Member Functions]

    OGLDrawPacket resolve(const PassAssembly& assembly, const Renderer::FrameParams& frame);

private:

    // [Private Member Functions]

    const OGLPipeline&         resolvePipeline(const PipelineDesc& desc);
    const OGLMeshElement&      resolveElement(MeshElement& element, const PipelineDesc& desc);
    const OGLMaterial&         resolveMaterial(OGLDrawPacket&     packet,
                                               const Material&    material,
                                               const OGLPipeline& pipeline);
    GLSLProgram&               programForShaderKind(PipelineDesc::ShaderKind kind);

    // [Private Member Variables]

    OGLResourceCache&          _cache;
    OGLLines&                  _lines;
    Box                        _skyboxElement {1.0f, 1.0f, 1.0f};
    GLSLProgram                _skyboxProgram {"skybox"};
    GLSLProgram                _groundProgram {"ground"};
    GLSLProgram                _defaultProgram {"default"};
    std::optional<GLSLProgram> _wireframeProgram;
    GLSLProgram                _linesProgram {"lines"};
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOLVER_H
