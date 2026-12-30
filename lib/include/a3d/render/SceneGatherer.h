//
//  SceneGatherer.h
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_SCENEGATHERER_H
#define AVARA3D_RENDER_SCENEGATHERER_H

#include <memory>
#include <vector>

#include "a3d/Math.h"
#include "a3d/visual/VisualWorld.h"

namespace a3d {

struct SceneGlob;
struct SceneStats;

class Mesh;
class PhysicsWorld;
class Scene;

class SceneGatherer {

public:
    // [Internal Static Member Functions]

    // the previous submission can return its owner slots for reuse
    static SceneGlob Gather(const Scene&                         scene,
                            const math::mat4&                    view,
                            const PhysicsWorld*                  physicsWorld,
                            VisualWorld::DebugOptions            debugOptions,
                            SceneStats&                          stats,
                            std::vector<std::shared_ptr<Mesh>>&& meshes = {});
};

} // namespace a3d

#endif // AVARA3D_RENDER_SCENEGATHERER_H
