//
//  WanderRotator.h
//  avara3d
//
//  Created by Morgan Davis on 7/21/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_EXTENSION_WANDERROTATOR_H
#define AVARA3D_EXTENSION_WANDERROTATOR_H

#include "a3d/Math.h"

namespace a3d {

class Node;

} // namespace a3d

namespace a3d::ext {

/**
 * @brief Applies smoothly varying random rotation to a Node.
 *
 * WanderRotator periodically chooses a random angular velocity and smoothly
 * transitions toward it as update() advances.
 */
class WanderRotator {

public:
    // [Public Member Variables]

    float minInterval; ///< Minimum time between target changes, in seconds.
    float maxInterval; ///< Maximum time between target changes, in seconds.
    float minSpeed;    ///< Minimum target angular speed, in radians per second.
    float maxSpeed;    ///< Maximum target angular speed, in radians per second.
    float smoothing;   ///< Smoothing rate toward target angular velocity; larger values respond faster.

    // [Public Lifecycle Functions]

    /** @brief Creates a rotator at rest with the default timing and speed ranges. */
    WanderRotator();

    // [Public Member Functions]

    /** @brief Advances the rotation by @p deltaTime seconds and applies it to @p node. */
    void  update(Node& node, float deltaTime);

private:
    // [Private Member Functions]

    void       chooseNewTarget();

    // [Private Member Variables]

    float      _timer;
    float      _nextChange;

    math::vec3 _angularVelocity;
    math::vec3 _targetAngularVelocity;
};

} // namespace a3d::ext

#endif // AVARA3D_EXTENSION_WANDERROTATOR_H
