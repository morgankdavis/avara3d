//
//  FrameStats.cc
//  avara3d
//
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/profile/FrameStats.h"

#include "a3d/physics/PhysicsWorld.h"
#include "a3d/profile/Profiler.h"

namespace a3d {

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

std::uint32_t RenderingStats::drawCalls() const {
    return opaqueDrawCalls + maskDrawCalls + transparentDrawCalls + otherDrawCalls;
}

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

std::uint32_t PhysicsStats::bodyCount() const {
    return staticBodies + dynamicBodies + kinematicBodies;
}

std::uint32_t PhysicsStats::shapeCount() const {
    return primitiveShapes + boundingBoxShapes + convexHullShapes + concavePolyhedronShapes;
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

void FrameStats::collect(const Profiler& profiler) {
    frameTime = profiler.time(Profiler::Tag::Frame);

    rendering.collect(profiler);
    physics.stepTime = profiler.time(Profiler::Tag::Physics);
    application.collect(profiler);
}

} // namespace a3d
