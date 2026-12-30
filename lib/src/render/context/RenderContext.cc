//
//  RenderContext.cc
//  avara3d
//
//  Created by Morgan Davis on 4/24/18.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/context/RenderContext.h"

#include <stdexcept>

#include "a3d/Buffer.h"
#include "a3d/Image.h"
#include "a3d/log/Log.h"
#include "a3d/render/Renderer.h"
#include "a3d/render/backend/opengl/OGLRenderer.h"
#include "a3d/scene/Node.h"
#include "a3d/visual/camera/PerspectiveCamera.h"

using namespace a3d::math;
using namespace std;

namespace a3d {

// [Public Member Functions]

RenderContext::Antialiasing RenderContext::antialiasing() const {
    return _antialiasing;
}

optional<Image> RenderContext::snapshot() const {
    if (_renderer) {
        return _renderer->snapshot(*this);
    }
    return nullopt;
}

VisualWorld* RenderContext::visualWorld() const {
    return _visualWorld;
}

// [Internal Lifescycle Functions]

RenderContext::RenderContext():
    _antialiasing {Antialiasing::None},
    _visualWorld {},
    _renderer {make_unique<OGLRenderer>()} {}

RenderContext::~RenderContext() {
    log::d()("Destroying RenderContext {:p}", static_cast<void*>(this));
}

// [Internal Member Functions]

void RenderContext::pollEvents() {}

vec2 RenderContext::viewportScale() const {
    // use the actual pixel ratio after rounding to whole logical units.
    const auto pixels = framebufferSize();
    const auto logical = viewportLogicalSize();
    if (!logical.x || !logical.y || !pixels.x || !pixels.y) {
        return vec2 {1.0f, 1.0f};
    }
    return vec2 {static_cast<float>(pixels.x) / logical.x, static_cast<float>(pixels.y) / logical.y};
}

void RenderContext::attachedToVisualWorld(VisualWorld* world) {
    log::t()("world: {:p}", static_cast<void*>(world));

    _visualWorld = world;
}

void RenderContext::detachedFromVisualWorld(VisualWorld* world) {
    log::t()("world: {:p}", static_cast<void*>(world));

    _visualWorld = nullptr;
}

Renderer* RenderContext::renderer() const {
    return _renderer.get();
}

} // namespace a3d
