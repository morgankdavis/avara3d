//
//  OGLRenderer.h
//  avara3d
//
//  Created by Morgan Davis on 4/24/18.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLRENDERER_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLRENDERER_H

#include <memory>
#include <optional>

#include "a3d/profile/FrameStats.h"
#include "a3d/render/Renderer.h"
#include "a3d/render/backend/opengl/GLTypes.h"
#include "a3d/render/backend/opengl/ImguiContext.h"
#include "a3d/render/backend/opengl/OGLDrawPacket.h"
#include "a3d/render/backend/opengl/OGLDrawTimer.h"
#include "a3d/render/backend/opengl/OGLEnvironmentBuffer.h"
#include "a3d/render/backend/opengl/OGLLines.h"
#include "a3d/render/backend/opengl/OGLMemoryTracker.h"
#include "a3d/render/backend/opengl/OGLResourceCache.h"
#include "a3d/render/backend/opengl/StatsPanel.h"

namespace a3d {

class OGLResolver;

class OGLRenderer : public Renderer {

public:
    // [Internal Static Members]

    using GLGetProcAddress = void* (*)(const char* name);
    static bool                    InitGL(GLGetProcAddress getProcAddress);

    // [Internal Lifecycle Functions]

    OGLRenderer();

    OGLRenderer(const OGLRenderer& other)            = delete;
    OGLRenderer& operator=(const OGLRenderer& other) = delete;

    OGLRenderer(OGLRenderer&& other)            = delete;
    OGLRenderer& operator=(OGLRenderer&& other) = delete;

    ~OGLRenderer() override;

    // [Renderer Internal Member Functions]

    bool                          initialize(const RenderContext& context) override;
    bool                          isInitialized() const override;

    const Renderer::Capabilities& capabilities() const override;

    void                          beginFrame(const Scene&               scene,
                                             const RenderContext&       context,
                                             const Scene::DebugOptions& debugOptions,
                                             FrameStats&                stats,
                                             Profiler&                  profiler,
                                             FrameStatsHistory&         statsHistory) override;
    void                          endFrame(const Scene&               scene,
                                           const RenderContext&       context,
                                           const Scene::DebugOptions& debugOptions,
                                           FrameStats&                stats,
                                           Profiler&                  profiler,
                                           const FrameStatsHistory&   statsHistory) override;

    void                          clear(const ClearCommand& cmd, const RenderContext& context) override;

    void                          render(const PassAssembly& assembly, const FrameParams& frame) override;

    Image                         snapshot(const RenderContext& context) const override;

private:
    // [Private Types]

#ifdef A3D_GL_WEB
    struct WebSceneTarget;
#endif

    struct Capabilities {
        bool polygonMode {false};
        bool drawTimer {false};
    };

    // [Private Member Functions]

    void draw(const OGLDrawPacket& packet, const FrameParams& frame);
    void drawBackground(const OGLDrawPacket::BackgroundPass& pass, const FrameParams& frame);
    void drawGround(const OGLDrawPacket::GroundPass& pass, const FrameParams& frame);
    void drawLines(const OGLDrawPacket::LinesPass& pass, const FrameParams& frame);
    void bindPipeline(const OGLPipeline& pipeline, RenderingStats& stats);
    void bindMaterial(const OGLMaterial& material, RenderingStats& stats);
    bool drawElements(const OGLMeshElement& element, RenderingStats& stats);
    void syncImguiMemoryStats();

    // [Private Member Variables]

    bool _isInitialized;
    OGLRenderer::Capabilities    _glCapabilities;
    Renderer::Capabilities       _capabilities;
    SystemStats                  _system;
    OGLMemoryTracker             _memoryTracker;
#ifdef A3D_GL_WEB
    std::unique_ptr<WebSceneTarget> _webSceneTarget;
#else
    std::optional<gl::uint_t>    _sampleFramebuffer;
#endif
    OGLResourceCache             _resourceCache;
    const OGLPipeline*           _boundPipeline;
    gl::uint_t                   _fullscreenTriangleVao;
    OGLLines                     _lines;
    OGLEnvironmentBuffer         _environmentBuffer;
    std::unique_ptr<OGLResolver> _resolver;
    ImguiContext                 _imguiContext;
    StatsPanel                   _statsPanel;
    OGLDrawTimer                 _drawTimer;
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLRENDERER_H
