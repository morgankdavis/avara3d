//
//  BallPit.h
//  ballpit
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_BALLPIT_BALLPIT_H
#define AVARA3D_TEST_SANDBOX_BALLPIT_BALLPIT_H

#include <memory>

#include "a3d/Math.h"

namespace a3d {

class Node;

} // namespace a3d

namespace sandbox::ballpit {

class BallPit {
public:
    // [Public Lifecycle Functions]

    explicit BallPit(a3d::Node& root);

    // [Public Member Functions]

    void reset(unsigned count, bool allowResting, float restitution);
    void configureBalls(bool allowResting, float restitution);
    void glassVisible(bool visible);
    void rotateBy(float radians);
    void explode(const a3d::math::vec3& center, float radius, float strength);

private:
    // [Private Member Variables]

    std::shared_ptr<a3d::Node> _enclosure;
    std::shared_ptr<a3d::Node> _glass;
    std::shared_ptr<a3d::Node> _balls;
    float                      _angle;
};

} // namespace sandbox::ballpit

#endif // AVARA3D_TEST_SANDBOX_BALLPIT_BALLPIT_H
