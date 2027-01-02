//
//  Wave.cc
//  wave
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "Wave.h"

#include <array>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "a3d/a3d.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::wave {

namespace {

    constexpr float WIDTH = 96.0f;
    constexpr float EDGE = 0.75f;
    constexpr float WAVELENGTH = 44.0f;
    constexpr float SPEED = 6.0f;
    constexpr float K = TWO_PI / WAVELENGTH;
    constexpr array FRUIT {"apple_lod", "orange_lod", "pineapple_lod", "banana_lod", "pear_lod"};

    // each row shares a phase offset and a smaller transverse wave.
    // only one cosine per cube remains in the inner loop.
    struct WaveRow {
        float crest;
        float lift;

        float height(float x) const {
            return 3.6f * math::cos(K * (x - crest)) + lift;
        }
    };

    WaveRow RowAt(float z, float t) {
        return {SPEED * t - 0.55f * math::sin(0.12f * z) / K,
                0.8f * math::sin(0.21f * z - 2.0f * K * SPEED * t)};
    }

    shared_ptr<Mesh> LoadModel(const string& name) {
        auto mesh = util::fs::MeshAt(name + "/" + name + ".gltf");
        if (!mesh || mesh->elements().empty()) {
            throw runtime_error("Could not load wave model " + name);
        }
        return mesh;
    }

    shared_ptr<Mesh> BeachBall() {
        const array                     colors {Color::Red(),  Color::White(), Color::Yellow(), Color::White(),
                                                Color::Blue(), Color::White(), Color::Teal(),   Color::White()};
        vector<unique_ptr<MeshElement>> panels;
        vector<Material>                materials;
        for (size_t i = 0; i < colors.size(); ++i) {
            // dome currently passes the first pair to Generator's polar sweep
            // and the second pair to its sweep around Z.
            panels.push_back(make_unique<Dome>(2.25f, 0.0f, PI, float(i) * PI_OVER_4, PI_OVER_4, 12, 48));
            materials.push_back(Material::DiffuseMaterial(colors[i]));
        }
        return make_shared<Mesh>("Beach ball", panels, std::move(materials));
    }

    void Clear(Node& parent) {
        // children() keeps each node alive while removeFromParent() erases it.
        for (const auto& child : parent.children()) {
            child->removeFromParent();
        }
    }

} // namespace

// [Public Lifecycle Functions]

Wave::Wave(Node& root):
    _cube {Box::Mesh(EDGE, EDGE, EDGE, 1, 1, 1, Material::DiffuseMaterial(Color {"#6485c8"}))},
    _water {Node::NamedNode("Water")},
    _columns {46},
    _time {0.0} {
    // _riders {Node::NamedNode("Riders")} {
    cubeMaterial().specular(Material::Property {Color(1.0f)});
    cubeMaterial().specularExponent(10.0f);
    root.addChild(_water);
    // root.addChild(_riders);
    buildGrid();
}

// [Public Member Functions]

Material& Wave::cubeMaterial() {
    return *_cube->firstMaterial();
}

unsigned Wave::columns() const {
    return _columns;
}

void Wave::columns(unsigned count) {
    if (count != _columns && count >= 2 && count % 2 == 0) {
        _columns = count;
        buildGrid();
    }
}

// Wave::Riders Wave::riders() const {
//     return riderCount() ? _kind : Riders::None;
// }

// void Wave::replaceRiders(Riders kind) {
//     // construct the incoming group before releasing the old one. only the
//     // attached nodes retain these meshes after this function returns.
//     shared_ptr<Mesh> duck, board, ball;
//     if (kind == Riders::Ducks) {
//         duck = LoadModel("rubber_duck");
//         board = Sphere::Mesh(1.0f, 8, Material::DiffuseMaterial(Color {"#FFAC46"}));
//     }
//     else if (kind == Riders::Balls) {
//         ball = BeachBall();
//     }
//
//     vector<shared_ptr<Node>> incoming;
//     if (kind != Riders::None) {
//         for (size_t i = 0; i < FRUIT.size(); ++i) {
//             auto rider = make_shared<Node>();
//             if (duck) {
//                 auto surfboard = Node::MeshNode(board);
//                 surfboard->scale({4.15f, 0.24f, 1.68f});
//                 rider->addChild(surfboard);
//
//                 auto        model = Node::MeshNode(duck);
//                 const float scale = 4.7f / duck->localExtent().y;
//                 model->scale(vec3(scale));
//                 model->rotation({0, 1, 0}, 1.26f);
//                 model->position({0, 0.19f - scale * duck->localAABB().min.y, 0});
//                 rider->addChild(model);
//             }
//             else if (ball) {
//                 rider->mesh(ball);
//             }
//             else {
//                 auto        mesh = LoadModel(FRUIT[i]);
//                 auto        model = Node::MeshNode(mesh);
//                 const float scale = 5.5f / math::max(mesh->localExtent());
//                 model->scale(vec3(scale));
//                 vec3 center = AABB::Center(mesh->localAABB());
//                 center.y = mesh->localAABB().min.y;
//                 model->position(-center * scale);
//                 rider->addChild(model);
//             }
//             incoming.push_back(std::move(rider));
//         }
//     }
//
//     Clear(*_riders);
//     _riders->addChildren(incoming);
//     _kind = kind;
//     placeRiders();
// }
//
// void Wave::removeLastRider() {
//     if (riderCount()) {
//         auto last = _riders->childrenView().back();
//         last->removeFromParent();
//     }
// }

void Wave::update(double simulationTime) {
    // several render frames can share the same completed simulation step.
    if (_time == simulationTime) {
        return;
    }
    _time = simulationTime;
    updatePositions();
}

size_t Wave::cubeCount() const {
    return _columns * (_columns / 2);
}

// size_t Wave::riderCount() const {
//     return _riders->childrenView().size();
// }

// [Private Member Functions]

void Wave::buildGrid() {
    Clear(*_water);
    const float spacing = WIDTH / float(_columns);
    for (unsigned z = 0; z < _columns / 2; ++z) {
        auto row = make_shared<Node>();
        for (unsigned x = 0; x < _columns; ++x) {
            auto cube = Node::MeshNode(_cube);
            cube->scale(vec3(spacing));
            cube->position({(float(x) + 0.5f) * spacing - WIDTH / 2, 0,
                            (float(z) + 0.5f) * spacing - WIDTH / 4});
            row->addChild(cube);
        }
        _water->addChild(row);
    }
    updatePositions();
}

void Wave::updatePositions() {
    const float t = static_cast<float>(_time);
    for (const auto& row : _water->childrenView()) {
        const auto cubes = row->childrenView();
        const auto wave = RowAt(cubes.front()->position().z, t);
        for (const auto& cube : cubes) {
            const auto& p = cube->position();
            cube->position({p.x, wave.height(p.x), p.z});
        }
    }
    // placeRiders();
}

// void Wave::placeRiders() {
//     const float t = static_cast<float>(_time);
//     const float top = 0.5f * EDGE * WIDTH / float(_columns);
//     const auto  riders = _riders->childrenView();
//     for (size_t i = 0; i < riders.size(); ++i) {
//         const auto& rider = riders[i];
//         const float lane = float(i);
//         const float z = (lane - 2.0f) * 8.6f + 0.95f * math::sin(1.48f * t + lane * 1.9f);
//         // follow the forward shoulder of two adjacent crests. wrapping by
//         // two wavelengths puts the rider on the same part of the wave.
//         const auto  wave = RowAt(z, t);
//         const float travel = wave.crest + 2.0f;
//         const float x = math::mod(travel + float(i % 2) * WAVELENGTH, 2 * WAVELENGTH) - WAVELENGTH;
//         const float y = wave.height(x) + top;
//         if (_kind == Riders::Balls) {
//             rider->position({x, y + 2.27f, z});
//             rider->orientation(quaternion({0, 0, 1}, lane - 1.9f * t) * quaternion({1, 0, 0}, 0.7f));
//         }
//         else {
//             const float slope = wave.height(x + 0.5f) - wave.height(x - 0.5f);
//             rider->position({x, y + 0.17f, z});
//             rider->rotation({0, 0, 1}, math::atan(slope));
//         }
//     }
// }

} // namespace sandbox::wave
