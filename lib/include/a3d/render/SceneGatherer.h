//
//  SceneGatherer.h
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_SCENEGATHERER_H
#define AVARA3D_RENDER_SCENEGATHERER_H

#include "a3d/Math.h"
#include "a3d/scene/Scene.h"

namespace a3d {

struct FrameStats;
struct ScenePacket;

class PhysicsWorld;

class SceneGatherer {

public:
    // [Internal Static Member Functions]

    static ScenePacket Gather(const Scene&               scene,
                              const math::mat4&          view,
                              const PhysicsWorld*        physicsWorld,
                              const Scene::DebugOptions& debugOptions,
                              FrameStats&                stats);
};

} // namespace a3d

#endif // AVARA3D_RENDER_SCENEGATHERER_H
