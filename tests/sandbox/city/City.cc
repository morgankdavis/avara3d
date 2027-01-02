//
//  City.cc
//  city
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "City.h"

#include <algorithm>
#include <random>
#include <stdexcept>
#include <utility>

#include "a3d/mesh/Mesh.h"
#include "a3d/mesh/MeshElement.h"
#include "a3d/mesh/primitive/Box.h"
#include "a3d/mesh/primitive/RoundedBox.h"
#include "a3d/scene/Node.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::city {

namespace {

    constexpr unsigned BLOCK_SIZE = 16;

    shared_ptr<Mesh> UnitBox() {
        return Box::Mesh(1, 1, 1);
    }

    vector<vec2> BlockCenters() {
        // Leave wider avenues between groups of four blocks.
        const auto center = [](int i) {
            return (float(i) + 0.5f) * 4.7f + (math::floor(float(i) / 4.0f) + 0.5f) * 0.7f;
        };
        vector<vec2> blocks;
        for (int z = -32; z < 32; ++z) {
            for (int x = -32; x < 32; ++x) {
                blocks.emplace_back(center(x), center(z));
            }
        }

        // Each larger preset adds an elliptical ring around the existing city.
        const auto rank = [](vec2 p) {
            return p.x * p.x + 1.75f * p.y * p.y;
        };
        stable_sort(blocks.begin(), blocks.end(), [&](vec2 a, vec2 b) {
            return rank(a) < rank(b);
        });
        blocks.resize(City::SIZES.back() / BLOCK_SIZE);
        return blocks;
    }

    float Skyline(vec2 p) {
        const auto peak = [p](vec2 center, float radius) {
            const vec2 v = (p - center) / radius;
            return math::exp(-dot(v, v));
        };
        return 10.0f * peak({0, 0}, 7.0f) + 4.0f * peak({-14, 5}, 4.5f) + 5.5f * peak({26, -12}, 9.0f)
               + 6.5f * peak({-49, -23}, 13.0f) + 4.5f * peak({-24, 48}, 10.0f) + 5.0f * peak({76, 28}, 18.0f);
    }

} // namespace

// [Public Lifecycle Functions]

City::City(Node& root, uint32_t seed):
    _root {Node::NamedNode("City")},
    _seed {seed},
    _blocks {BlockCenters()},
    _blockBounds(_blocks.size()),
    _unique {},
    _shared {},
    _mode {Mode::Unique},
    _buildings {0} {
    root.addChild(_root);
    show(SIZES.front(), Mode::Unique);
}

// [Public Member Functions]

void City::show(unsigned buildings, Mode mode) {
    if (find(SIZES.begin(), SIZES.end(), buildings) == SIZES.end()) {
        throw invalid_argument("Unknown city size.");
    }

    auto& previous = _mode == Mode::Unique ? _unique : _shared;
    auto& next = mode == Mode::Unique ? _unique : _shared;
    for (size_t i = 0; i < SIZES.size(); ++i) {
        const bool wasVisible = SIZES[i] <= _buildings;
        const bool visible = SIZES[i] <= buildings;
        if (wasVisible && (!visible || mode != _mode)) {
            previous[i]->removeFromParent();
        }
        if (visible) {
            if (!next[i]) {
                next[i] = buildDistrict(i ? SIZES[i - 1] : 0, SIZES[i], mode);
            }
            if (!wasVisible || mode != _mode) {
                _root->addChild(next[i]);
            }
        }
    }
    _mode = mode;
    if (_mode == Mode::Shared) purgeUnused();
    _buildings = buildings;
}

void City::purgeUnused() {
    for (size_t i = 0; i < SIZES.size(); ++i) {
        if (_mode != Mode::Unique || SIZES[i] > _buildings) {
            _unique[i] = {};
        }
        if (_mode != Mode::Shared || SIZES[i] > _buildings) {
            _shared[i] = {};
        }
    }
    if (_mode != Mode::Shared) {
        _sharedBox.reset();
    }
}

City::Mode City::mode() const {
    return _mode;
}

unsigned City::buildingCount() const {
    return _buildings;
}

// unsigned City::activeMeshCount() const {
//     return _mode == Mode::Unique ? _buildings : 1;
// }

unsigned City::retainedMeshCount() const {
    unsigned unique = 0;
    for (size_t i = 0; i < SIZES.size(); ++i) {
        if (_unique[i]) {
            unique = SIZES[i];
        }
    }
    return unique + (_sharedBox ? 1 : 0);
}

span<const AABB> City::blockBounds() const {
    return {_blockBounds.data(), _buildings / BLOCK_SIZE};
}

// [Private Member Functions]

shared_ptr<Node> City::buildDistrict(unsigned first, unsigned end, Mode mode) {
    auto district = Node::NamedNode("District");
    if (mode == Mode::Shared && !_sharedBox) {
        _sharedBox = UnitBox();
    }
    const auto unit = mode == Mode::Shared ? _sharedBox : UnitBox();

    for (unsigned i = first / BLOCK_SIZE; i < end / BLOCK_SIZE; ++i) {
        const auto center = _blocks[i];
        auto       bounds = AABB::Invalid();
        auto       block = Node::NamedNode("Block");
        block->position({center.x, 0, center.y});

        // Independent streams keep each block identical across modes, growth and purges.
        mt19937    random(_seed + i);
        const auto sample = [&] {
            return float(random() >> 8) / 16777216.0f;
        };
        const float base = 0.4f + sample() * 1.3f;
        for (unsigned j = 0; j < BLOCK_SIZE; ++j) {
            const vec2  lot {float(j % 4) - 1.5f, float(j / 4) - 1.5f};
            const float height = 0.28f + (base + Skyline(center + lot)) * (0.15f + sample() * 0.85f);
            const vec3  size {0.62f + 0.33f * sample(), height, 0.62f + 0.33f * sample()};
            auto        building = make_shared<Node>();
            if (mode == Mode::Shared) {
                building->mesh(unit);
                building->scale(size);
            }
            else {
                // Bake the same scale into an independent mesh, including any bevels.
                const auto transform = scale(mat4(1.0f), size);
                auto       element = make_unique<MeshElement>(*unit->elements().front(), transform);
                building->mesh(make_shared<Mesh>(std::move(element)));
            }
            building->position({lot.x, height * 0.5f, lot.y});
            block->addChild(building);
            const auto position = block->position() + building->position();
            bounds |= AABB {position - size * 0.5f, position + size * 0.5f};
        }
        _blockBounds[i] = bounds;
        district->addChild(block);
    }
    return district;
}

} // namespace sandbox::city
