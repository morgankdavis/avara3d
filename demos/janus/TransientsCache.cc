//
//  TransientsCache.cc
//  janus
//
//  Created by Morgan Davis on 8/29/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "TransientsCache.h"

#include <utility>

#include "a3d/a3d.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace demo::janus {

// [Public Member Functions]

void TransientsCache::init(const Node& transientAssetsRoot) {

    initRocks(*transientAssetsRoot.childNamed("rocks"));
    initCoin(*transientAssetsRoot.childNamed("coin"));
    initBall(*transientAssetsRoot.childNamed("ball"));
    initHammer(*transientAssetsRoot.childNamed("hammer"));
    initHula(*transientAssetsRoot.childNamed("hula"));
    initDuck(*transientAssetsRoot.childNamed("quack"));
}

const vector<TransientsCache::Entry>& TransientsCache::rocks() const {
    return _rocks;
}

const TransientsCache::Entry& TransientsCache::coin() const {
    return _coin;
}

const TransientsCache::Entry& TransientsCache::ball() const {
    return _ball;
}

const TransientsCache::Entry& TransientsCache::hammer() const {
    return _hammer;
}

const TransientsCache::Entry& TransientsCache::hula() const {
    return _hula;
}

const TransientsCache::Entry& TransientsCache::duck() const {
    return _duck;
}

// [Private Member Functions]

void TransientsCache::initRocks(const Node& rocksRoot) {

    const auto nodes = rocksRoot.children();

    _rocks.clear();
    _rocks.reserve(nodes.size());

    for (const auto& node : nodes) {

        auto mesh = node->mesh();
        if (!mesh) {
            continue;
        }

        auto physicsShape = PhysicsShape::ConvexHullShape(mesh);

        { // force shape backend creation now
            auto body = PhysicsBody::DynamicBody(physicsShape);
        }

        _rocks.push_back(Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)});
    }
}

void TransientsCache::initCoin(const Node& node) {

    auto mesh = node.mesh();

    // the baked coin lies in the XZ plane. Y is its thickness
    const auto  extent = mesh->localExtent();
    const float radius = math::max(extent.x, extent.z) * 0.5f;
    const float height = extent.y;
    auto        physicsShape = make_shared<CylinderPhysicsShape>(radius, height);

    { // force shape backend creation now
        auto body = PhysicsBody::DynamicBody(physicsShape);
    }

    mesh->firstMaterial()->specular(Color::LightGray());
    mesh->firstMaterial()->specularExponent(16.0f);

    _coin = Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)};
}

void TransientsCache::initBall(const Node& node) {

    auto mesh = node.mesh();

    const float radius = math::max(mesh->localExtent()) * 0.5f;
    auto        physicsShape = make_shared<SpherePhysicsShape>(radius);

    { // force shape backend creation now
        auto body = PhysicsBody::DynamicBody(physicsShape);
    }

    mesh->firstMaterial()->specular(Color::LightGray());
    mesh->firstMaterial()->specularExponent(16.0f);

    mesh->firstMaterial()->alphaMode(Material::AlphaMode::Opaque);

    _ball = Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)};
}

void TransientsCache::initHammer(const Node& node) {

    auto mesh = node.mesh();

    auto physicsShape = PhysicsShape::ConvexHullShape(mesh);

    { // force shape backend creation now
        auto body = PhysicsBody::DynamicBody(physicsShape);
    }

    _hammer = Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)};
}

void TransientsCache::initHula(const Node& node) {

    auto mesh = node.mesh();

    auto physicsShape = PhysicsShape::ConcavePolyhedronShape(mesh);

    { // force shape backend creation now
        auto body = PhysicsBody::DynamicBody(physicsShape);
    }

    _hula = Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)};
}

void TransientsCache::initDuck(const Node& node) {

    auto mesh = node.mesh();

    auto physicsShape = PhysicsShape::ConvexHullShape(mesh);

    { // force shape backend creation now
        auto body = PhysicsBody::DynamicBody(physicsShape);
    }

    _duck = Entry {.mesh = std::move(mesh), .physicsShape = std::move(physicsShape)};
}

} // namespace demo::janus
