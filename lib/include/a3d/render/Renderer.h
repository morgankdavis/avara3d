//
//  Renderer.h
//  avara3d
//
//  Created by Morgan Davis on 4/22/18.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_RENDERER_H
#define AVARA3D_RENDER_RENDERER_H

#include <cstdint>
#include <optional>

#include "a3d/Image.h"
#include "a3d/Math.h"
#include "a3d/scene/Scene.h"

namespace a3d {

struct FrameStats;
struct RenderingStats;
struct RenderMemoryStats;
struct PassAssembly;

class FrameStatsHistory;
class Profiler;
class RenderContext;
class Scene;

class Renderer {

public:
    // [Internal Types]

    struct Capabilities {
        bool wireframeRendering {false};
        bool gpuTiming {false};
    };

    struct ClearCommand {

        struct Scissor {
            std::int32_t x      = 0;
            std::int32_t y      = 0;
            std::int32_t width  = 0;
            std::int32_t height = 0;
        };

        bool                   clearColor   = true;
        bool                   clearDepth   = true;
        bool                   clearStencil = false;
        math::vec4             color        = {0.f, 0.f, 0.f, 1.f};
        float                  depth        = 1.0f;
        int                    stencil      = 0;
        std::optional<Scissor> scissor      = {};
        // clear operations may respect the current scissor and write masks.
        // override them when necessary to ensure the requested buffers are cleared.
        bool                   forceWriteMasks = true;

        // clear-only frames bypass the resource sweep in resolve
        bool                   releaseExpiredResources = false;
    };

    struct FrameParams {
        const RenderContext& context;
        Profiler&            profiler;
        RenderingStats&      stats;
        math::mat4           view     = math::mat4(1.0f);
        math::mat4           proj     = math::mat4(1.0f);
        float                contrast = 0.0f;
        std::optional<std::uint64_t> frameIndex {};
    };

    // [Internal Lifecycle Functions]

    Renderer();

    Renderer(const Renderer&)            = delete;
    Renderer& operator=(const Renderer&) = delete;

    Renderer(Renderer&&)            = delete;
    Renderer& operator=(Renderer&&) = delete;

    virtual ~Renderer() = 0;

    // [Internal Member Functions]

    virtual bool                initialize(const RenderContext& context) = 0;
    virtual bool                isInitialized() const                    = 0;

    virtual const Capabilities& capabilities() const = 0;

    virtual void                beginFrame(const Scene&               scene,
                                           const RenderContext&       context,
                                           const Scene::DebugOptions& debugOptions,
                                           FrameStats&                stats,
                                           Profiler&                  profiler,
                                           FrameStatsHistory&         statsHistory) = 0;
    virtual void                endFrame(const Scene&               scene,
                                         const RenderContext&       context,
                                         const Scene::DebugOptions& debugOptions,
                                         FrameStats&                stats,
                                         Profiler&                  profiler,
                                         const FrameStatsHistory&   statsHistory) = 0;

    virtual void                clear(const ClearCommand& cmd, const RenderContext& context) = 0;

    virtual void                render(const PassAssembly& assembly, const FrameParams& frame) = 0;

    virtual Image               snapshot(const RenderContext& context) const = 0;
};

} // namespace a3d

#endif // AVARA3D_RENDER_RENDERER_H
