//
//  FrameStats.h
//  avara3d
//
//  Created by Morgan Davis on 1/6/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_PROFILE_FRAMESTATS_H
#define AVARA3D_PROFILE_FRAMESTATS_H

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "a3d/Math.h"

namespace a3d {

class PhysicsWorld;
class Profiler;
class RenderContext;
class Scene;

/**
 * @brief Estimated GPU storage tracked by the renderer, in bytes.
 *
 * Counts tracked allocations, including reserved buffer capacity. Driver overhead,
 * untracked allocations and the context's own framebuffer are outside this estimate.
 */
struct RenderMemoryStats {

    // [Public Types]

    /** @brief Storage attributed to one owner, grouped by allocation type. */
    struct Usage {

        // [Public Member Variables]

        /** Texture storage, including allocated mip levels and all cubemap faces. */
        std::uint64_t textureBytes {0};

        /** Vertex buffer capacity, including any debug line vertex storage. */
        std::uint64_t vertexBufferBytes {0};

        /** Index buffer capacity for indexed draws. */
        std::uint64_t indexBufferBytes {0};

        /** Uniform buffer capacity, including the scene environment block. */
        std::uint64_t uniformBufferBytes {0};

        /** Render target attachments, including color, depth/stencil and multisample storage. */
        std::uint64_t renderTargetBytes {0};

        /** Tracked storage outside the categories above. */
        std::uint64_t otherBytes {0};

        // [Public Member Functions]

        /** @brief Returns the sum of all six storage categories in bytes. */
        std::uint64_t totalBytes() const;
    };

    // [Public Member Variables]

    /** Storage used by the engine for scene rendering at the end of the frame. */
    Usage engine {};

    /** Storage used by the UI renderer, including its textures and draw buffers. */
    Usage ui {};

    /** Largest simultaneous engine and UI total since renderer creation, including transient peaks. */
    std::uint64_t peakTotalBytes {0};

    // [Public Member Functions]

    /** @brief Returns the current engine and UI totals combined by category. */
    Usage         totalUsage() const;

    /** @brief Returns the current combined engine and UI storage in bytes. */
    std::uint64_t totalBytes() const;
};

/** @brief Fixed-step scheduling and simulation progress for one Runner update. */
struct SimulationStats {

    // [Public Member Variables]

    /** Simulated seconds per fixed step at the start of scheduling, after input processing. */
    double timeStep {0.0};

    /** Limit on automatic steps during this update. Explicit steps while paused do not use this limit. */
    std::uint32_t maxCatchUpSteps {0};

    /** Multiplier applied to elapsed host time when accumulating automatic simulation time. */
    double timeScale {1.0};

    /** Steps completed since start or the last simulation reset, including explicitly requested steps. */
    std::uint64_t stepCount {0};

    /** Simulated seconds advanced by completed steps since start or reset, excluding discarded time. */
    double time {0.0};

    /** Fixed steps executed in this update, including any requested while paused. */
    std::uint32_t stepsThisUpdate {0};

    /** Simulated seconds dropped after reaching the catch-up limit. Fractional steps remain accumulated. */
    double discardedTime {0.0};

    /** Cumulative simulated seconds discarded since start or reset, including this update. */
    double totalDiscardedTime {0.0};
};

/**
 * @brief CPU render timings, scene submission counts and newly available GPU measurements.
 *
 * CPU durations are elapsed wall time in nanoseconds and include any driver stalls.
 * Draw and binding counters exclude the UI and the WebGL presentation draw.
 * An update without a rendered frame has zero render timings and counters.
 */
struct RenderingStats {

    // [Public Types]

    /** @brief One asynchronous GPU timer result for an earlier rendered frame. */
    struct GPUDrawTime {
        /** Zero-based FrameStats::frameIndex of the measured frame, independent of the receiving update. */
        std::uint64_t frameIndex;

        /** GPU nanoseconds for scene clear and draws, excluding resource resolution, UI and presentation. */
        std::chrono::nanoseconds time;
    };

    // [Public Lifecycle Functions]

    /** @brief Creates empty rendering statistics with no completed GPU measurements. */
    RenderingStats();

    // [Public Member Functions]

    /** @brief Returns the sum of opaque, mask, transparent and other scene draw calls. */
    std::uint32_t drawCalls() const;

    /**
     * @brief Returns all GPU draw timings received during this update, in polling order.
     *
     * Match each result to its original frame by GPUDrawTime::frameIndex. An update can
     * receive zero or several results. Unsupported, skipped or invalidated queries yield
     * no result. Each result appears only in the receiving update. Read each update to capture the full stream.
     *
     * The view refers to storage in this object. Keep the snapshot alive while using it.
     * @code
     * if (auto stats = runner.frameStats()) {
     *     for (const auto& result : stats->rendering.completedGpuDrawTimes()) {
     *         recordTime(result.frameIndex, result.time);
     *     }
     * }
     * @endcode
     */
    std::span<const GPUDrawTime> completedGpuDrawTimes() const &;
    std::span<const GPUDrawTime> completedGpuDrawTimes() const && = delete;

    // [Public Member Variables]

    /** CPU time in VisualWorld drawing through end-of-frame work, including the frame callback and UI,
     *  ending before the buffer swap. Includes prepTime, submitTime and panelTime. */
    std::chrono::nanoseconds renderTime {};

    /** Sum of gatherTime, assembleTime, sortTime and resolveTime. */
    std::chrono::nanoseconds prepTime {};

    /** Time computing the view and projection matrices and gathering scene data for rendering. */
    std::chrono::nanoseconds gatherTime {};

    /** Time assembling render passes and their draw items from the gathered scene. */
    std::chrono::nanoseconds assembleTime {};

    /** Time sorting draw items within their passes. */
    std::chrono::nanoseconds sortTime {};

    /** Time resolving draw items into backend commands, including required resource preparation. */
    std::chrono::nanoseconds resolveTime {};

    /** CPU time issuing scene setup, clears and draws, including the WebGL presentation pass. */
    std::chrono::nanoseconds submitTime {};

    /** Time setting up the UI frame, building the built-in stats panel and submitting UI draws.
     *  UI built in the frame callback contributes to ApplicationStats::frameDidBeginTime. */
    std::chrono::nanoseconds panelTime {};

    /** Wall time inside the buffer swap, including any wait for presentation synchronization. */
    std::chrono::nanoseconds presentTime {};

    /** Mesh draws issued in the opaque pass. */
    std::uint32_t opaqueDrawCalls {0};

    /** Mesh draws issued in the alpha-cutoff pass. */
    std::uint32_t maskDrawCalls {0};

    /** Mesh draws issued in the transparent pass. */
    std::uint32_t transparentDrawCalls {0};

    /** Draws for the background, ground, wireframes and debug lines. */
    std::uint32_t otherDrawCalls {0};

    /** Triangles submitted for the scene, including wireframe redraws and the ground triangle.
     *  Fragments rejected by depth or alpha tests do not reduce this count. */
    std::uint64_t triangles {0};

    /** Pipeline binds, including the first bind even if the previous frame used the same pipeline. */
    std::uint32_t pipelineChanges {0};

    /** Shader program binds, including the first. Pipelines that share the bound program reuse it. */
    std::uint32_t programChanges {0};

    /** Background and material texture binding operations, counting repeated binds of the same texture. */
    std::uint32_t textureBinds {0};

    /** Reserved for explicit visibility culling. Currently zero, including when nodes are hidden. */
    std::uint32_t culledItems {0};

    /** Mesh items that issued a draw, including wireframes and excluding background, ground and lines. */
    std::uint32_t submittedItems {0};

    /** Scene passes that issued at least one draw. A clear alone contributes no pass. */
    std::uint32_t renderPasses {0};

    // [Internal Constants]

    static constexpr std::size_t MAX_GPU_DRAW_TIMES = 8;

    // [Internal Member Functions]

    void collect(const Profiler& profiler);
    void addGpuDrawTime(std::uint64_t frameIndex, std::chrono::nanoseconds time);

private:
    // [Private Member Variables]

    std::array<GPUDrawTime, MAX_GPU_DRAW_TIMES> _gpuDrawTimes;
    std::size_t                                 _gpuDrawTimeCount;
};

/**
 * @brief Physics work this update and the inventory after simulation stepping.
 *
 * Counts registered bodies and distinct collision shapes. Multiple bodies sharing a
 * shape contribute one shape. Values are zero when there is no physics world.
 */
struct PhysicsStats {

    // [Public Member Functions]

    /** @brief Returns the sum of static, dynamic and kinematic bodies, counting sleepers once. */
    std::uint32_t bodyCount() const;

    /** @brief Returns the sum of the four distinct shape counts. */
    std::uint32_t shapeCount() const;

    // [Public Member Variables]

    /** CPU nanoseconds across all physics steps this update, including contact extraction and event
     *  generation. Excludes application callbacks. Zero if the solver did not run. */
    std::chrono::nanoseconds stepTime {};

    std::uint32_t staticBodies {0};    ///< Fixed bodies that do not move during simulation.
    std::uint32_t dynamicBodies {0};   ///< Physics-driven bodies, including sleeping bodies.
    std::uint32_t kinematicBodies {0}; ///< Bodies moved kinematically by the application.
    std::uint32_t sleepingBodies {0};  ///< Subset of dynamicBodies currently asleep.

    std::uint32_t primitiveShapes {0};         ///< Distinct primitive collision shapes in use.
    std::uint32_t boundingBoxShapes {0};       ///< Distinct bounding-box collision shapes in use.
    std::uint32_t convexHullShapes {0};        ///< Distinct convex-hull collision shapes in use.
    std::uint32_t concavePolyhedronShapes {0}; ///< Distinct concave-polyhedron collision shapes in use.

    /** Tracked contacting body pairs after the last step. Multiple contact points count as one pair. */
    std::uint32_t activeContacts {0};

    // [Internal Member Functions]

    void collect(const PhysicsWorld& world);
};

/**
 * @brief Elapsed CPU time spent in application callbacks during this update.
 *
 * Each field accumulates nanoseconds over all invocations and is zero for callbacks
 * that did not run. These timings are already included in FrameStats::frameTime.
 */
struct ApplicationStats {

    // [Public Member Variables]

    /** Sum of the eight callback durations below, including the frame callback timed inside rendering. */
    std::chrono::nanoseconds totalTime {};

    /** Runner update callback at the beginning of the host update, before event polling. */
    std::chrono::nanoseconds runnerUpdateTime {};

    /** Input callback after input state was updated. Excludes the input update itself. */
    std::chrono::nanoseconds inputDidUpdateTime {};

    /** Scene callbacks immediately before each simulation step. */
    std::chrono::nanoseconds sceneWillStepTime {};

    /** Scene callbacks immediately after each simulation step. */
    std::chrono::nanoseconds sceneDidStepTime {};

    /** Frame callback after setup and before scene gathering. Also part of RenderingStats::renderTime. */
    std::chrono::nanoseconds frameDidBeginTime {};

    /** Callbacks for body pairs that began contact during any step this update. */
    std::chrono::nanoseconds contactDidBeginTime {};

    /** Callbacks for body pairs that remained in contact across consecutive steps. */
    std::chrono::nanoseconds contactDidContinueTime {};

    /** Callbacks for body pairs that stopped touching during any step this update. */
    std::chrono::nanoseconds contactDidEndTime {};

    // [Internal Member Functions]

    void collect(const Profiler& profiler);
};

/**
 * @brief Live engine GPU resources and resource activity during this rendered frame.
 *
 * Live counts include renderer-owned scene resources and cached entries even when
 * unused by this frame. UI resources contribute to memory only. A headless update
 * reports zero counts and storage regardless of resources held by other contexts.
 */
struct GPUResourceStats {

    // [Public Member Variables]

    /** Cached GPU meshes, counted once per mesh regardless of the number of scene instances. */
    std::uint32_t meshes {0};

    /** Mesh elements across the cached GPU meshes, counted once per cached element. */
    std::uint32_t elements {0};

    /** Cached image textures. A cubemap counts once and render target attachments are excluded. */
    std::uint32_t textures {0};

    /** Cached texture sampling states. Multiple textures may share a sampler. */
    std::uint32_t samplers {0};

    /** Cached combinations of rendering state and shader selection. */
    std::uint32_t pipelines {0};

    /** Live scene shader programs plus the WebGL presentation program when present. */
    std::uint32_t programs {0};

    /** Renderer-owned scene targets, counting a multisampled target and its resolve attachments once.
     *  Excludes the context's default framebuffer. */
    std::uint32_t renderTargets {0};

    /** Meshes, textures, samplers, pipelines and scene targets created this frame.
     *  A mesh or target counts once regardless of its buffers or attachments. */
    std::uint32_t created {0};

    /** Meshes, textures and scene targets released this frame, counted once per resource. */
    std::uint32_t released {0};

    /** Bytes uploaded from the CPU for scene buffers and base-level textures this frame, including
     *  debug lines and the environment block. Excludes generated mip levels, individual uniforms and UI. */
    std::uint64_t uploadedBytes {0};

    /** Estimated GPU storage by owner and allocation type, sampled after UI submission. */
    RenderMemoryStats memory {};
};

/**
 * @brief Inventory of the entire scene hierarchy, including the root and hidden subtrees.
 *
 * Counts node attachments regardless of visibility, lighting limits or the active camera.
 * This inventory is also collected for scenes without a VisualWorld.
 */
struct SceneStats {

    // [Public Member Variables]

    std::uint32_t nodes {0};         ///< Nodes reachable from the root, including the root itself.
    std::uint32_t uniqueMeshes {0};  ///< Distinct Mesh objects attached to at least one node.
    std::uint32_t meshInstances {0}; ///< Nodes with a mesh, counting each use of a shared mesh.

    /** Mesh elements summed over instances, including every primitive topology. */
    std::uint64_t elements {0};

    /** Triangle-list triangles summed over instances before visibility filtering or extra render passes.
     *  Each element contributes its index count, or vertex count if unindexed, divided by three. */
    std::uint64_t triangles {0};

    std::uint32_t lights {0};            ///< Nodes with a light, excluding synthetic default lighting.
    std::uint32_t ambientLights {0};     ///< Nodes with an ambient light.
    std::uint32_t pointLights {0};       ///< Nodes with a point light.
    std::uint32_t spotLights {0};        ///< Nodes with a spot light.
    std::uint32_t directionalLights {0}; ///< Nodes with a directional light.
    std::uint32_t cameras {0};           ///< Nodes with a camera, including inactive cameras.

    // [Internal Member Functions]

    void collect(const Scene& scene);
};

/** @brief Viewport, render target and presentation settings. All fields are zero or false without a frame. */
struct DisplayStats {

    // [Public Member Variables]

    math::uvec2 viewportSize {};    ///< Logical viewport width and height in device-independent units.
    math::vec2  viewportScale {};   ///< Framebuffer pixels per logical viewport unit along X and Y.
    math::uvec2 framebufferSize {}; ///< Output framebuffer width and height in pixels.
    math::uvec2 renderSize {};      ///< Scene target width and height in pixels before presentation.

    /** Actual multisample count of the scene target. Zero when disabled. May differ from the request. */
    std::uint32_t msaaSamples {0};

    /** Whether the render context reports vertical synchronization enabled for presentation. */
    bool vSyncEnabled {false};

    // [Internal Member Functions]

    void collect(const RenderContext& context);
};

/**
 * @brief Statistics for one completed Runner update, including updates without rendering.
 *
 * Runner::frameStats() returns an independent copy. CPU durations measure elapsed wall
 * time in nanoseconds. Parent timings include their nested work. Simulation clock
 * values use seconds. GPU results identify the earlier frames they measure.
 */
struct FrameStats {

    // [Public Member Variables]

    /** Zero-based Runner update number, including headless updates. Simulation resets preserve this index. */
    std::uint64_t updateIndex {0};

    /** Zero-based rendered frame number, including clear-only frames. Empty if this update did not render. */
    std::optional<std::uint64_t> frameIndex {};

    /** Time between the starts of this and the previous Runner update, including host idle time.
     *  Zero for the first update. Independent of simulation time scaling. */
    std::chrono::nanoseconds frameInterval {};

    /** Wall time spent inside this update from the start of timed work through presentation, if any.
     *  Excludes publishing this sample to history and waiting for the host to start the next update. */
    std::chrono::nanoseconds frameTime {};

    SimulationStats  simulation {};   ///< Scheduling, step counts and simulated time through this update.
    RenderingStats   rendering {};    ///< CPU rendering work, submitted geometry and GPU results received.
    PhysicsStats     physics {};      ///< Accumulated physics work and the resulting world inventory.
    ApplicationStats application {};  ///< Time spent executing application callbacks during this update.
    GPUResourceStats gpuResources {}; ///< Renderer resource counts, activity and tracked memory.
    SceneStats       scene {};        ///< Scene inventory before visibility filtering.
    DisplayStats     display {};      ///< Display dimensions, actual multisampling and presentation settings.

    // [Internal Member Functions]

    void collect(const Profiler& profiler);
};

} // namespace a3d

#endif // AVARA3D_PROFILE_FRAMESTATS_H
