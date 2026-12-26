//
//  FrameStats.h
//  avara3d
//
//  Created by Morgan Davis on 1/6/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_PROFILE_FRAMESTATS_H
#define AVARA3D_PROFILE_FRAMESTATS_H

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "a3d/Math.h"

namespace a3d {

class PhysicsWorld;
class Profiler;
class RenderContext;
class Scene;

struct RenderMemoryStats {

    struct Usage {

        std::uint64_t textureBytes {0};
        std::uint64_t vertexBufferBytes {0};
        std::uint64_t indexBufferBytes {0};
        std::uint64_t uniformBufferBytes {0};
        std::uint64_t renderTargetBytes {0};
        std::uint64_t otherBytes {0};

        std::uint64_t totalBytes() const {

            return textureBytes + vertexBufferBytes + indexBufferBytes + uniformBufferBytes + renderTargetBytes
                   + otherBytes;
        }
    };

    Usage         a3d {};
    Usage         imgui {};
    std::uint64_t peakTotalBytes {0};

    Usage         totalUsage() const {

        return {
            .textureBytes       = a3d.textureBytes + imgui.textureBytes,
            .vertexBufferBytes  = a3d.vertexBufferBytes + imgui.vertexBufferBytes,
            .indexBufferBytes   = a3d.indexBufferBytes + imgui.indexBufferBytes,
            .uniformBufferBytes = a3d.uniformBufferBytes + imgui.uniformBufferBytes,
            .renderTargetBytes  = a3d.renderTargetBytes + imgui.renderTargetBytes,
            .otherBytes         = a3d.otherBytes + imgui.otherBytes,
        };
    }

    std::uint64_t totalBytes() const {

        return a3d.totalBytes() + imgui.totalBytes();
    }
};

struct SimulationStats {

    // all simulation times are in seconds
    double        timeStep {0.0};
    std::uint32_t maxCatchUpSteps {0};
    double        timeScale {1.0};

    // completed simulation since the last reset
    std::uint64_t stepCount {0};
    double        time {0.0};

    std::uint32_t stepsThisUpdate {0};

    // time discarded after bounded catch-up, in whole time steps
    double        discardedTime {0.0};
    double        totalDiscardedTime {0.0};
};

struct RenderingStats {

    // [Internal Member Functions]

    void          collect(const Profiler& profiler);

    std::uint32_t drawCalls() const;

    // [Internal Member Variables]

    // wall time from entry to VisualWorld::draw() until just before swapBuffers()
    std::chrono::nanoseconds renderTime {};

    // sum of gather, assemble, sort and resolve
    std::chrono::nanoseconds prepTime {};
    std::chrono::nanoseconds gatherTime {}; // includes view and projection setup
    std::chrono::nanoseconds assembleTime {};
    std::chrono::nanoseconds sortTime {};
    std::chrono::nanoseconds resolveTime {};

    std::chrono::nanoseconds submitTime {};
    std::chrono::nanoseconds panelTime {}; // ImGui setup, stats panel and UI submission
    std::chrono::nanoseconds presentTime {}; // wall time spent inside swapBuffers()

    // GPU elapsed time for scene drawing, including its clear but excluding resolve,
    // ImGui and WebGL presentation. filled in when the query completes
    std::optional<std::chrono::nanoseconds> gpuDrawTime {};

    // scene submission only, excluding ImGui and the WebGL presentation draw
    std::uint32_t opaqueDrawCalls {0};
    std::uint32_t maskDrawCalls {0};
    std::uint32_t transparentDrawCalls {0};
    std::uint32_t otherDrawCalls {0}; // background, ground, wireframe and lines
    std::uint64_t triangles {0};

    // includes the first binding in each submission
    std::uint32_t pipelineChanges {0};
    std::uint32_t programChanges {0};
    std::uint32_t textureBinds {0};

    std::uint32_t culledItems {0}; // reserved for explicit visibility culling
    std::uint32_t submittedItems {0}; // mesh items that issued a draw, including wireframe
    std::uint32_t renderPasses {0}; // passes that issued at least one draw
};

struct PhysicsStats {

    // [Internal Member Functions]

    void          collect(const PhysicsWorld& world);

    std::uint32_t bodyCount() const;
    std::uint32_t shapeCount() const;

    // [Internal Member Variables]

    std::chrono::nanoseconds stepTime {};

    std::uint32_t            staticBodies {0};
    std::uint32_t            dynamicBodies {0};
    std::uint32_t            kinematicBodies {0};
    std::uint32_t            sleepingBodies {0}; // subset of dynamicBodies

    std::uint32_t            primitiveShapes {0};
    std::uint32_t            boundingBoxShapes {0};
    std::uint32_t            convexHullShapes {0};
    std::uint32_t            concavePolyhedronShapes {0};

    std::uint32_t            activeContacts {0};
};

struct ApplicationStats {

    // [Internal Member Functions]

    void collect(const Profiler& profiler);

    // [Internal Member Variables]

    std::chrono::nanoseconds totalTime {};

    // accumulated across all callback invocations in this update
    std::chrono::nanoseconds runnerUpdateTime {};
    std::chrono::nanoseconds inputDidUpdateTime {};
    std::chrono::nanoseconds sceneWillStepTime {};
    std::chrono::nanoseconds sceneDidStepTime {};
    std::chrono::nanoseconds frameDidBeginTime {};
    std::chrono::nanoseconds contactDidBeginTime {};
    std::chrono::nanoseconds contactDidContinueTime {};
    std::chrono::nanoseconds contactDidEndTime {};
};

struct GPUResourceStats {

    // live A3D resources, including the renderer's own meshes and programs
    std::uint32_t meshes {0};
    std::uint32_t elements {0};
    std::uint32_t textures {0};
    std::uint32_t samplers {0};
    std::uint32_t pipelines {0};
    std::uint32_t programs {0};
    std::uint32_t renderTargets {0};

    // activity this frame, counting each mesh or render target once
    std::uint32_t created {0};
    std::uint32_t released {0};
    std::uint64_t uploadedBytes {0}; // A3D buffer and texture data sent by the CPU

    RenderMemoryStats memory {};
};

// counts collected during scene gathering
struct SceneStats {

    // [Internal Member Functions]

    // collect directly when SceneGatherer::Gather() is skipped
    void collect(const Scene& scene);

    // [Internal Member Variables]

    // the entire scene hierarchy, including the root and hidden subtrees
    std::uint32_t nodes {0};
    std::uint32_t uniqueMeshes {0};
    std::uint32_t meshInstances {0};

    // each instance contributes its mesh's geometry
    std::uint64_t elements {0};
    std::uint64_t triangles {0};

    std::uint32_t lights {0};
    std::uint32_t ambientLights {0};
    std::uint32_t pointLights {0};
    std::uint32_t spotLights {0};
    std::uint32_t directionalLights {0};

    std::uint32_t cameras {0};
};

struct SystemStats {

    // [Internal Types]

    struct Graphics {
        std::string renderer;
        std::string version;
        std::string vendor;
        std::string gpu;
    };

    // [Internal Static Members]

    // build target, including WebAssembly on the web
    static const std::string_view platform;
    static const std::string_view architecture;

    // [Internal Member Functions]

    void collect(const RenderContext& context);

    // [Internal Member Variables]

    // shared by all samples from the same renderer, empty on headless updates
    std::shared_ptr<const Graphics> graphics {};

    math::uvec2   windowSize {};      // logical viewport
    math::uvec2   framebufferSize {}; // output pixels
    math::uvec2   renderSize {};      // scene target pixels
    std::uint32_t msaaSamples {0};    // actual scene samples, zero when disabled
    bool          vSyncEnabled {false};
};

// one sample per Runner update, including updates that do not render
struct FrameStats {

    // [Internal Member Functions]

    void collect(const Profiler& profiler);

    // [Internal Member Variables]

    std::uint64_t                updateIndex {0}; // zero-based Runner update
    std::optional<std::uint64_t> frameIndex {};   // zero-based rendered frame, if any

    // time between successive Runner update starts, zero on the first update
    std::chrono::nanoseconds     frameInterval {};

    // wall time spent in this update through presentation, before publishing the sample
    std::chrono::nanoseconds     frameTime {};

    SimulationStats              simulation {};
    RenderingStats               rendering {};
    PhysicsStats                 physics {};
    ApplicationStats             application {};
    GPUResourceStats             gpuResources {};
    SceneStats                   scene {};
    SystemStats                  system {};
};

} // namespace a3d

#endif // AVARA3D_PROFILE_FRAMESTATS_H
