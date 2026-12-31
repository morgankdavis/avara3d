//
//  City.h
//  city
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_CITY_CITY_H
#define AVARA3D_TEST_SANDBOX_CITY_CITY_H

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "a3d/mesh/AABB.h"

namespace a3d {

class Mesh;
class Node;

} // namespace a3d

namespace sandbox::city {

class City {
public:
    // [Public Types]

    enum class Mode {
        Unique,
        Shared
    };

    // [Public Constants]

    static constexpr std::array SIZES {1024u, 2048u, 4096u, 8192u, 16384u, 32768u};

    // [Public Lifecycle Functions]

    City(a3d::Node& root, std::uint32_t seed);

    // [Public Member Functions]

    void show(unsigned buildings, Mode mode);
    void purgeUnused();

    Mode                       mode() const;
    unsigned                   buildingCount() const;
    // unsigned                   activeMeshCount() const;
    unsigned                   retainedMeshCount() const;
    std::span<const a3d::AABB> blockBounds() const;

private:
    // [Private Types]

    using Districts = std::array<std::shared_ptr<a3d::Node>, SIZES.size()>;

    // [Private Member Functions]

    std::shared_ptr<a3d::Node> buildDistrict(unsigned first, unsigned end, Mode mode);

    // [Private Member Variables]

    std::shared_ptr<a3d::Node>   _root;
    std::uint32_t                _seed;
    std::vector<a3d::math::vec2> _blocks;
    std::vector<a3d::AABB>       _blockBounds;
    std::shared_ptr<a3d::Mesh>   _sharedBox;
    Districts                    _unique;
    Districts                    _shared;
    Mode                         _mode;
    unsigned                     _buildings;
};

} // namespace sandbox::city

#endif // AVARA3D_TEST_SANDBOX_CITY_CITY_H
