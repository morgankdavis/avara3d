//
//  PipelineDescBuilder.cc
//  avara3d
//
//  Created by Morgan Davis on 1/4/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/PipelineDescBuilder.h"

#include "a3d/visual/material/Material.h"

namespace a3d {
namespace {

    // [Private Non-Member Prototypes]

    PipelineDesc MakeBaseDesc(const Material& material, VertexLayout layout);

} // namespace

// [Internal Static Member Functions]

PipelineDesc PipelineDescBuilder::MakeBackgroundDesc() {
    PipelineDesc desc {};
    desc.passKind = PipelineDesc::PassKind::Background;
    desc.shaderKind = PipelineDesc::ShaderKind::Skybox;
    desc.vertexLayoutKey = VertexLayout::PNT;
    desc.fillMode = Material::FillMode::Fill;
    desc.doubleSided = true; // change winding order instead??
    desc.depthTest = true;
    desc.depthWrite = false;
    desc.depthFunc = PipelineDesc::DepthFunc::Lequal;
    desc.blendFunction = Material::BlendFunction::Disabled;
    desc.polygonOffset = false;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeGroundDesc() {
    PipelineDesc desc {};
    desc.passKind = PipelineDesc::PassKind::Ground;
    desc.shaderKind = PipelineDesc::ShaderKind::Ground;
    desc.vertexLayoutKey = VertexLayout::None;
    desc.fillMode = Material::FillMode::Fill;
    desc.doubleSided = true;
    desc.depthTest = true;
    desc.depthWrite = true;
    desc.depthFunc = PipelineDesc::DepthFunc::Lequal;
    desc.blendFunction = Material::BlendFunction::Disabled;
    desc.polygonOffset = false;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeOpaqueDesc(const Material& material, VertexLayout layout) {
    PipelineDesc desc = MakeBaseDesc(material, layout);
    desc.passKind = PipelineDesc::PassKind::Opaque;
    desc.polygonOffset = false;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeMaskDesc(const Material& material, VertexLayout layout) {
    PipelineDesc desc = MakeBaseDesc(material, layout);
    desc.passKind = PipelineDesc::PassKind::Mask;
    desc.polygonOffset = false;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeTransparentDesc(const Material& material, VertexLayout layout) {
    PipelineDesc desc = MakeBaseDesc(material, layout);
    desc.passKind = PipelineDesc::PassKind::Transparent;
    desc.depthWrite = false;
    desc.blendFunction = material.blendFunction();
    if (desc.blendFunction == Material::BlendFunction::Disabled) {
        desc.blendFunction = Material::BlendFunction::Alpha;
    }
    desc.polygonOffset = false;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeWireframeDesc(VertexLayout layout) {
    PipelineDesc desc {};
    desc.passKind = PipelineDesc::PassKind::Wireframe;
    desc.shaderKind = PipelineDesc::ShaderKind::Wireframe;
    desc.vertexLayoutKey = layout;
    desc.fillMode = Material::FillMode::Lines;
    desc.doubleSided = true;
    desc.depthTest = true;
    desc.depthWrite = false;
    desc.depthFunc = PipelineDesc::DepthFunc::Lequal;
    desc.blendFunction = Material::BlendFunction::Disabled;
    desc.polygonOffset = true;
    return desc;
}

PipelineDesc PipelineDescBuilder::MakeLinesDesc() {
    PipelineDesc desc {};
    desc.passKind = PipelineDesc::PassKind::Lines;
    desc.shaderKind = PipelineDesc::ShaderKind::Lines;
    desc.vertexLayoutKey = VertexLayout::PC;
    desc.fillMode = Material::FillMode::Fill;
    desc.doubleSided = true;
    desc.depthTest = true;
    desc.depthWrite = false;
    desc.depthFunc = PipelineDesc::DepthFunc::Lequal;
    desc.blendFunction = Material::BlendFunction::Disabled;
    desc.polygonOffset = false;
    return desc;
}

namespace {

    // [Private Non-Member Functions]

    PipelineDesc MakeBaseDesc(const Material& material, VertexLayout layout) {
        PipelineDesc desc {};
        desc.vertexLayoutKey = layout;
        desc.fillMode = material.fillMode();
        desc.doubleSided = material.doubleSided();
        desc.depthTest = material.depthTestEnabled();
        desc.depthWrite = material.depthWriteEnabled();
        desc.depthFunc = PipelineDesc::DepthFunc::Less;
        desc.shaderKind = PipelineDesc::ShaderKind::Default;

        return desc;
    }

} // namespace
} // namespace a3d
