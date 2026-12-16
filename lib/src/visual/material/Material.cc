//
//  Material.cc
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/visual/material/Material.h"

#include <utility>

#include "a3d/Color.h"

using namespace a3d::math;
using namespace std;

namespace a3d {

// [Public Static Member Functions]

Material Material::DefaultMaterial() {
    Material material {Color(0.75f), Color(0.75f), Color(0.85f)};
    material.name("Default material");
    material.doubleSided(true);
    material.specularExponent(75);
    return material;
}

Material Material::DiffuseMaterial(Property property) {
    Material material;
    material._diffuse = std::move(property);
    return material;
}

Material Material::EmissionMaterial(Property property) {
    Material material;
    material._emission = std::move(property);
    return material;
}

// [Public Lifecycle Functions]

Material::Material():
    _name {},
    _ambient {},
    _diffuse {},
    _diffuseTextureFactor {Color::White()},
    _specular {},
    _emission {},
    _specularTextureFactor {Color::White()},
    _specularExponent {75},
    _locksAmbientWithDiffuse {true},
    _doubleSided {false},
    _fillMode {FillMode::Fill},
    _alphaMode {AlphaMode::Opaque},
    _alphaCutoff {0.5f},
    _blendFunction {BlendFunction::Disabled},
    _depthTestEnabled {true},
    _depthWriteEnabled {true} {}

Material::Material(const Property& ambient, const Property& diffuse, const Property& specular):
    Material() {

    _ambient = ambient;
    _diffuse = diffuse;
    _specular = specular;
}

Material::Material(const Property& ambient,
                   const Property& diffuse,
                   const Property& specular,
                   const Property& emission):
    Material() {

    _ambient = ambient;
    _diffuse = diffuse;
    _specular = specular;
    _emission = emission;
}

// [Public Member Functions]

const optional<string>& Material::name() const {
    return _name;
}

void Material::name(const string& name) {
    _name = name;
}

const Material::Property& Material::ambient() const {
    return _ambient;
}

void Material::ambient(const Property& property) {
    _ambient = property;
}

const Material::Property& Material::diffuse() const {
    return _diffuse;
}

void Material::diffuse(const Property& property) {
    _diffuse = property;
}

const Color& Material::diffuseTextureFactor() const {
    return _diffuseTextureFactor;
}

void Material::diffuseTextureFactor(const Color& factor) {
    _diffuseTextureFactor = factor;
}

const Material::Property& Material::specular() const {
    return _specular;
}

void Material::specular(const Property& property) {
    _specular = property;
}

const Color& Material::specularTextureFactor() const {
    return _specularTextureFactor;
}

void Material::specularTextureFactor(const Color& factor) {
    _specularTextureFactor = factor;
}

const Material::Property& Material::emission() const {
    return _emission;
}

void Material::emission(const Property& property) {
    _emission = property;
}

float Material::specularExponent() const {
    return _specularExponent;
}

void Material::specularExponent(float exponent) {
    _specularExponent = exponent;
}

bool Material::locksAmbientWithDiffuse() const {
    return _locksAmbientWithDiffuse;
}

void Material::locksAmbientWithDiffuse(bool flag) {
    _locksAmbientWithDiffuse = flag;
}

bool Material::doubleSided() const {
    return _doubleSided;
}

void Material::doubleSided(bool flag) {
    _doubleSided = flag;
}

Material::FillMode Material::fillMode() const {
#ifdef A3D_GL_ES
    return FILL_MODE::FILL;
#else
    return _fillMode;
#endif
}

void Material::fillMode(FillMode mode) {
#ifdef A3D_GL_ES
    if (mode == FILL_MODE::LINES || mode == FILL_MODE::POINTS) {
        throw Exception("Fill mode not supported with this rendering API.");
    }
#endif

    _fillMode = mode;
}

Material::AlphaMode Material::alphaMode() const {
    return _alphaMode;
}

void Material::alphaMode(AlphaMode mode) {
    _alphaMode = mode;
}

float Material::alphaCutoff() const {
    return _alphaCutoff;
}

void Material::alphaCutoff(float cutoff) {
    _alphaCutoff = cutoff;
}

Material::BlendFunction Material::blendFunction() const {
    return _blendFunction;
}

void Material::blendFunction(BlendFunction function) {
    _blendFunction = function;
}

bool Material::depthTestEnabled() const {
    return _depthTestEnabled;
}

void Material::depthTestEnabled(bool enabled) {
    _depthTestEnabled = enabled;
}

bool Material::depthWriteEnabled() const {
    return _depthWriteEnabled;
}

void Material::depthWriteEnabled(bool enabled) {
    _depthWriteEnabled = enabled;
}

// [Internal Static Member Functions]

Material Material::MissingTextureMaterial() {
    auto material = EmissionMaterial(MissingTextureProperty());
    material.name("Missing texture material");
    material.doubleSided(true);
    return material;
}

Material::Property Material::MissingTextureProperty() {
    return {Color::Magenta()};
}

// [Internal Member Functions]

Material::PropertyList Material::properties() const {
    return {{
        {&_ambient, PropertyType::Ambient},
        {&_diffuse, PropertyType::Diffuse},
        {&_specular, PropertyType::Specular},
        {&_emission, PropertyType::Emission},
    }};
}

} // namespace a3d
