//
//  TextureBinding.cc
//  avara3d
//
//  Created by Morgan Davis on 10/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/visual/material/TextureBinding.h"

#include <stdexcept>
#include <utility>
#include <variant>

#include "a3d/visual/material/Texture.h"

using namespace std;

namespace a3d {
namespace {

    // [Private Non-Member Functions]

    void ValidateTexture(const Texture& texture) {
        if (!std::visit(
                [](const auto& image) {
                    return image != nullptr;
                },
                texture)) {
            throw invalid_argument("TextureBinding requires a non-null image.");
        }
    }

} // namespace

// [Public Lifecycle Functions]

TextureBinding::TextureBinding(Texture texture, Sampler sampler):
    TextureBinding(std::move(texture), std::move(sampler), UVMapping {}) {}

TextureBinding::TextureBinding(Texture texture, Sampler sampler, optional<UVMapping> uvMapping):
    _texture {std::move(texture)},
    _sampler {std::move(sampler)},
    _uvMapping {std::move(uvMapping)} {
    ValidateTexture(_texture);
}

// [Public Member Functions]

const Texture& TextureBinding::texture() const {
    return _texture;
}

void TextureBinding::texture(Texture texture) {
    ValidateTexture(texture);
    _texture = std::move(texture);
}

Sampler& TextureBinding::sampler() {
    return _sampler;
}

const Sampler& TextureBinding::sampler() const {
    return _sampler;
}

void TextureBinding::sampler(Sampler sampler) {
    _sampler = std::move(sampler);
}

optional<TextureBinding::UVMapping>& TextureBinding::uvMapping() {
    return _uvMapping;
}

const optional<TextureBinding::UVMapping>& TextureBinding::uvMapping() const {
    return _uvMapping;
}

void TextureBinding::uvMapping(optional<UVMapping> mapping) {
    _uvMapping = std::move(mapping);
}

} // namespace a3d
