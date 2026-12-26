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

void PhysicsStats::collect(const PhysicsWorld& world) {
    const auto inventory = world.inventory();
    staticBodies = inventory.staticBodies;
    dynamicBodies = inventory.dynamicBodies;
    kinematicBodies = inventory.kinematicBodies;
    primitiveShapes = inventory.primitiveShapes;
    boundingBoxShapes = inventory.boundingBoxShapes;
    convexHullShapes = inventory.convexHullShapes;
    concavePolyhedronShapes = inventory.concavePolyhedronShapes;
    activeContacts = inventory.activeContacts;
}

void FrameStats::collect(const Profiler& profiler) {
    frameTime = profiler.time(Profiler::Tag::Frame);

    rendering.renderTime = profiler.time(Profiler::Tag::Render);
    rendering.gatherTime = profiler.time(Profiler::Tag::RenderGather);
    rendering.assembleTime = profiler.time(Profiler::Tag::RenderAssemble);
    rendering.sortTime = profiler.time(Profiler::Tag::RenderSort);
    rendering.resolveTime = profiler.time(Profiler::Tag::RenderResolve);
    rendering.prepTime = rendering.gatherTime + rendering.assembleTime + rendering.sortTime
                         + rendering.resolveTime;
    rendering.submitTime = profiler.time(Profiler::Tag::RenderSubmit);
    rendering.overlayTime = profiler.time(Profiler::Tag::Overlay);
    rendering.gpuDrawTime = profiler.time(Profiler::Tag::GpuDraw);
    rendering.presentTime = profiler.time(Profiler::Tag::Present);

    physics.stepTime = profiler.time(Profiler::Tag::Physics);
    application.totalTime = profiler.time(Profiler::Tag::Application);
}

} // namespace a3d
