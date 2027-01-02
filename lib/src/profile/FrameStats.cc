//
//  FrameStats.cc
//  avara3d
//
//  Created by Morgan Davis on 12/25/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/profile/FrameStats.h"

#include "a3d/physics/PhysicsWorld.h"
#include "a3d/profile/Profiler.h"
#include "a3d/render/context/RenderContext.h"

namespace a3d {

// [Public Member Functions]

std::uint64_t RenderMemoryStats::Usage::totalBytes() const {
    return textureBytes + vertexBufferBytes + indexBufferBytes + uniformBufferBytes + renderTargetBytes
           + otherBytes;
}

RenderMemoryStats::Usage RenderMemoryStats::totalUsage() const {
    return {
        .textureBytes       = engine.textureBytes + ui.textureBytes,
        .vertexBufferBytes  = engine.vertexBufferBytes + ui.vertexBufferBytes,
        .indexBufferBytes   = engine.indexBufferBytes + ui.indexBufferBytes,
        .uniformBufferBytes = engine.uniformBufferBytes + ui.uniformBufferBytes,
        .renderTargetBytes  = engine.renderTargetBytes + ui.renderTargetBytes,
        .otherBytes         = engine.otherBytes + ui.otherBytes,
    };
}

std::uint64_t RenderMemoryStats::totalBytes() const {
    return engine.totalBytes() + ui.totalBytes();
}

// [Public Lifecycle Functions]

RenderingStats::RenderingStats():
    _gpuDrawTimes {},
    _gpuDrawTimeCount {0} {}

// [Public Member Functions]

std::uint32_t RenderingStats::drawCalls() const {
    return opaqueDrawCalls + maskDrawCalls + transparentDrawCalls + otherDrawCalls;
}

std::span<const RenderingStats::GPUDrawTime> RenderingStats::completedGpuDrawTimes() const & {
    return {_gpuDrawTimes.data(), _gpuDrawTimeCount};
}

// [Internal Member Functions]

void RenderingStats::collect(const Profiler& profiler) {
    renderTime = profiler.time(Profiler::Tag::Render);
    gatherTime = profiler.time(Profiler::Tag::RenderGather);
    assembleTime = profiler.time(Profiler::Tag::RenderAssemble);
    sortTime = profiler.time(Profiler::Tag::RenderSort);
    resolveTime = profiler.time(Profiler::Tag::RenderResolve);
    prepTime = gatherTime + assembleTime + sortTime + resolveTime;
    submitTime = profiler.time(Profiler::Tag::RenderSubmit);
    panelTime = profiler.time(Profiler::Tag::Panel);
    presentTime = profiler.time(Profiler::Tag::Present);
}

void RenderingStats::addGpuDrawTime(std::uint64_t frameIndex, std::chrono::nanoseconds time) {
    _gpuDrawTimes.at(_gpuDrawTimeCount) = {frameIndex, time};
    ++_gpuDrawTimeCount;
}

// [Public Member Functions]

std::uint32_t PhysicsStats::bodyCount() const {
    return staticBodies + dynamicBodies + kinematicBodies;
}

std::uint32_t PhysicsStats::shapeCount() const {
    return primitiveShapes + boundingBoxShapes + convexHullShapes + concavePolyhedronShapes;
}

// [Internal Member Functions]

void PhysicsStats::collect(const PhysicsWorld& world) {
    const auto inventory = world.inventory();
    staticBodies = inventory.staticBodies;
    dynamicBodies = inventory.dynamicBodies;
    kinematicBodies = inventory.kinematicBodies;
    sleepingBodies = inventory.sleepingBodies;
    primitiveShapes = inventory.primitiveShapes;
    boundingBoxShapes = inventory.boundingBoxShapes;
    convexHullShapes = inventory.convexHullShapes;
    concavePolyhedronShapes = inventory.concavePolyhedronShapes;
    activeContacts = inventory.activeContacts;
}

void ApplicationStats::collect(const Profiler& profiler) {
    runnerUpdateTime = profiler.time(Profiler::Tag::RunnerUpdate);
    inputDidUpdateTime = profiler.time(Profiler::Tag::InputDidUpdate);
    sceneWillStepTime = profiler.time(Profiler::Tag::SceneWillStep);
    sceneDidStepTime = profiler.time(Profiler::Tag::SceneDidStep);
    frameDidBeginTime = profiler.time(Profiler::Tag::FrameDidBegin);
    contactDidBeginTime = profiler.time(Profiler::Tag::ContactDidBegin);
    contactDidContinueTime = profiler.time(Profiler::Tag::ContactDidContinue);
    contactDidEndTime = profiler.time(Profiler::Tag::ContactDidEnd);

    totalTime = runnerUpdateTime + inputDidUpdateTime + sceneWillStepTime + sceneDidStepTime
                + frameDidBeginTime + contactDidBeginTime + contactDidContinueTime + contactDidEndTime;
}

void DisplayStats::collect(const RenderContext& context) {
    viewportSize = context.viewportLogicalSize();
    viewportScale = context.viewportScale();
    framebufferSize = context.framebufferSize();
    vSyncEnabled = context.vSyncEnabled();
}

void FrameStats::collect(const Profiler& profiler) {
    frameTime = profiler.time(Profiler::Tag::Frame);

    rendering.collect(profiler);
    physics.stepTime = profiler.time(Profiler::Tag::Physics);
    application.collect(profiler);
}

} // namespace a3d
