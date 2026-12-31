//
//  Wave.h
//  wave
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_WAVE_WAVE_H
#define AVARA3D_TEST_SANDBOX_WAVE_WAVE_H

#include <cstddef>
#include <memory>

namespace a3d {

class Material;
class Mesh;
class Node;

} // namespace a3d

namespace sandbox::wave {

class Wave {
public:
    // [Public Types]

    // enum class Riders {
    //     None,
    //     Ducks,
    //     Balls,
    //     Fruit
    // };

    // [Public Lifecycle Functions]

    explicit Wave(a3d::Node& root);

    // [Public Member Functions]

    a3d::Material& cubeMaterial();

    unsigned    columns() const;
    void        columns(unsigned count);
    // Riders      riders() const;
    // void        replaceRiders(Riders kind);
    // void        removeLastRider();
    void        update(double simulationTime);
    std::size_t cubeCount() const;
    // std::size_t riderCount() const;

private:
    // [Private Member Functions]

    void buildGrid();
    void updatePositions();
    // void placeRiders();

    // [Private Member Variables]

    std::shared_ptr<a3d::Mesh> _cube;
    std::shared_ptr<a3d::Node> _water;
    // std::shared_ptr<a3d::Node> _riders;
    // Riders                     _kind {Riders::None};
    unsigned                   _columns;
    double                     _time;
};

} // namespace sandbox::wave
#endif // AVARA3D_TEST_SANDBOX_WAVE_WAVE_H
