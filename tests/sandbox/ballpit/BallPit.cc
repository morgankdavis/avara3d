//
//  BallPit.cc
//  ballpit
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "BallPit.h"

#include <array>
#include <random>
#include <utility>

#include "a3d/Color.h"
#include "a3d/mesh/primitive/Box.h"
#include "a3d/mesh/primitive/Sphere.h"
#include "a3d/physics/PhysicsBody.h"
#include "a3d/physics/shape/primitive/BoxPhysicsShape.h"
#include "a3d/physics/shape/primitive/SpherePhysicsShape.h"
#include "a3d/scene/Node.h"
#include "a3d/visual/material/Material.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::ballpit {

namespace {

    constexpr float EDGE = 10.0f;
    constexpr float HALF = EDGE * 0.5f;
    constexpr array COLORS {"#FF0000", "#FFFFFF"};

    shared_ptr<Node> MakeGlass() {
        auto glass = Material::DiffuseMaterial(
            Color {0.004f, 0.007f, 0.010f});

        glass.specular(Color {0.18f, 0.22f, 0.26f});
        glass.specularExponent(50.0f);
        glass.alphaMode(Material::AlphaMode::Blend);
        glass.blendFunction(Material::BlendFunction::Additive);
        glass.doubleSided(true);

        return Node::MeshNode(Box::Mesh(EDGE, EDGE, EDGE, 1, 1, 1, glass));
    }

    void AddWalls(Node& enclosure) {
        // extend past the corners so all six slabs overlap along their edges
        constexpr float thickness = 0.6f;
        constexpr float span = EDGE + 2.0f * thickness;
        constexpr float offset = HALF + thickness * 0.5f;
        const auto      slab = make_shared<BoxPhysicsShape>(span, thickness, span);
        const auto      addWall = [&](vec3 position, vec3 axis, float angle) {
            auto wall = Node::NamedNode("Wall");
            wall->position(position);
            wall->rotation(axis, angle);
            auto body = PhysicsBody::KinematicBody(slab);
            body->restitution(1.0f);
            wall->physicsBody(std::move(body));
            enclosure.addChild(wall);
        };

        for (float side : {-offset, offset}) {
            addWall({side, 0, 0}, {0, 0, 1}, PI_OVER_2);
            addWall({0, side, 0}, {1, 0, 0}, 0.0f);
            addWall({0, 0, side}, {1, 0, 0}, PI_OVER_2);
        }
    }

} // namespace

// [Public Lifecycle Functions]

BallPit::BallPit(Node& root):
    _enclosure {Node::NamedNode("Enclosure")},
    _glass {MakeGlass()},
    _balls {Node::NamedNode("Balls")},
    _angle {0.0f} {

    _enclosure->addChild(_glass);
    AddWalls(*_enclosure);
    root.addChild(_enclosure);

    // only the walls tumble. Bullet writes world poses back through this fixed parent
    _balls->position({0, -HALF, 0});
    _balls->rotation({0, 1, 0}, PI_OVER_2);
    root.addChild(_balls);
}

// [Public Member Functions]

void BallPit::reset(unsigned count, bool allowResting, float restitution) {
    for (const auto& layer : _balls->children()) {
        layer->removeFromParent();
    }
    _angle = 0.0f;
    _enclosure->rotation({1, 0, 0}, _angle);

    // keep total ball volume constant. Leave headroom and jitter within each cell
    const float diameter = EDGE * math::cbrt(0.45f / float(count));
    const float radius = diameter * 0.5f;
    const auto  columns = static_cast<unsigned>(math::ceil(math::cbrt(1.5f * float(count))));
    const float pitch = EDGE / float(columns);
    const vec3  jitter {0.4f * (pitch - diameter)};

    const auto shape = make_shared<SpherePhysicsShape>(radius);

    array<shared_ptr<Mesh>, COLORS.size()> meshes;
    for (size_t i = 0; i < meshes.size(); ++i) {
        auto material = Material::DiffuseMaterial(Color {COLORS[i]});
        material.specular(Color {0.65f});
        material.specularExponent(48.0f);
        meshes[i] = Sphere::Mesh(radius, 4, material);
    }

    // bound the sibling lists scanned by Node::addChild when building large presets
    mt19937 random(33);
    for (unsigned first = 0; first < count; first += columns * columns) {
        auto       layer = Node::NamedNode("Layer");
        const auto y = first / (columns * columns);
        layer->position({0, (float(y) + 0.5f) * pitch, 0});
        const auto size = math::min(columns * columns, count - first);
        for (unsigned i = 0; i < size; ++i) {
            const float x = (float(i % columns) + 0.5f) * pitch - HALF;
            const float z = (float(i / columns) + 0.5f) * pitch - HALF;
            auto        ball = Node::MeshNode(meshes[random() % meshes.size()]);
            ball->position(vec3 {x, 0, z} + uniform_linear(&random, -jitter, jitter));

            auto body = PhysicsBody::DynamicBody(shape);
            body->friction(0.35f);
            body->linearDamping(0.04f);
            body->angularDamping(0.1f);
            ball->physicsBody(std::move(body));
            layer->addChild(ball);
        }
        _balls->addChild(layer);
    }
    configureBalls(allowResting, restitution);
}

void BallPit::configureBalls(bool allowResting, float restitution) {
    for (const auto& layer : _balls->childrenView()) {
        for (const auto& ball : layer->childrenView()) {
            auto* body = ball->physicsBody();
            if (body->allowsResting() != allowResting) {
                body->allowsResting(allowResting);
            }
            body->restitution(restitution);
        }
    }
}

void BallPit::glassVisible(bool visible) {
    _glass->hidden(!visible);
}

void BallPit::rotateBy(float radians) {
    _angle = math::mod(_angle + radians, TWO_PI);
    _enclosure->rotation({1, 0, 0}, _angle);
}

void BallPit::explode(const vec3& center, float radius, float strength) {
    if (strength <= 0.0f) {
        return;
    }
    for (const auto& layer : _balls->childrenView()) {
        for (const auto& ball : layer->childrenView()) {
            const auto offset = ball->worldPosition() - center;
            const auto distance = length(offset);
            if (distance >= radius || distance < F32_EPSILON) {
                continue;
            }
            const float falloff = 1.0f - distance / radius;
            ball->physicsBody()->applyForce(offset * (strength * falloff * falloff / distance), true);
        }
    }
}

} // namespace sandbox::ballpit
