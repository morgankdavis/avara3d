//
//  CubeImage.cc
//  avara3d
//
//  Created by Morgan Davis on 4/30/18.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/CubeImage.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "a3d/Image.h"

using namespace std;

namespace a3d {

// [Public Lifecycle Functions]

CubeImage::CubeImage(array<Image, 6> faces):
    _faces {std::move(faces)} {

    const auto& first = _faces.front();
    for (size_t i = 1; i < _faces.size(); ++i) {
        const auto& image = _faces[i];
        if (image.width() != first.width() || image.height() != first.height()
            || image.bytesPerPixel() != first.bytesPerPixel()) {
            throw std::invalid_argument("CubeImage: all faces must have identical width/height/bytesPerPixel");
        }
        if (image.encoding() != first.encoding()) {
            throw std::invalid_argument("CubeImage: all faces must have the same RGB encoding");
        }
    }
}

CubeImage::CubeImage(CubeImage&&) noexcept = default;

CubeImage& CubeImage::operator=(CubeImage&&) noexcept = default;

CubeImage::~CubeImage() = default;

// [Public Member Functions]

unsigned CubeImage::width() const {
    return _faces.front().width();
}

unsigned CubeImage::height() const {
    return _faces.front().height();
}

unsigned CubeImage::bytesPerPixel() const {
    return _faces.front().bytesPerPixel();
}

const Image& CubeImage::face(Face face) const {
    return _faces[static_cast<size_t>(face)];
}

} // namespace a3d
