//
//  Camera.cc
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/visual/camera/Camera.h"

#include <iostream>

#include "a3d/log/Log.h"

using namespace std;
using namespace a3d::math;

namespace a3d {

// [Public Lifecycle Functions]

Camera::Camera():
    _name {},
    _contrast {0.0f} {}

Camera::Camera(const string& name):
    _name {name},
    _contrast {0.0f} {}

Camera::~Camera() {

    if (_name != nullopt) {
        log::d()("Destroying Camera '{}' ({:p})", *_name, static_cast<void*>(this));
    }
    else {
        log::d()("Destroying Camera {:p}", static_cast<void*>(this));
    }
}

// [Public Member Functions]

const optional<string>& Camera::name() const {
    return _name;
}

void Camera::name(const string& name) {
    _name = name;
}

float Camera::contrast() const {
    return _contrast;
}

void Camera::contrast(float strength) {
    _contrast = math::is_nan(strength) ? 0.0f : math::clamp_01(strength);
}

} // namespace a3d
