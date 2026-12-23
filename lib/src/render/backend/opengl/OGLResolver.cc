//
//  OGLResolver.cc
//  avara3d
//
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLResolver.h"

#include <format>
#include <memory>
#include <stdexcept>
#include <variant>
#include <vector>

#include "a3d/CubeImage.h"
#include "a3d/log/Log.h"
#include "a3d/render/backend/opengl/gl.h"
#include "a3d/render/backend/opengl/OGLDebugLines.h"

using namespace a3d::math;
using namespace std;

namespace a3d {

// [Internal Lifecycle Functions]

OGLResolver::OGLResolver(OGLResourceCache& cache,
                         OGLDebugLines&    debugLines,
                         bool              polygonModeSupported,
                         gl::uint_t        environmentBinding):
    _cache {cache},
    _debugLines {debugLines} {

    if (polygonModeSupported) {
        _wireframeProgram.emplace("wireframe");
    }

    const auto bindEnvironment = [environmentBinding](GLSLProgram& program) {
        const GLuint index = glGetUniformBlockIndex(program.glID(), "EnvironmentBlock");
        if (index != GL_INVALID_INDEX) {
            glUniformBlockBinding(program.glID(), index, environmentBinding);
        }
    };
    bindEnvironment(_skyboxProgram);
    bindEnvironment(_groundProgram);
    bindEnvironment(_defaultProgram);
    if (_wireframeProgram) {
        bindEnvironment(*_wireframeProgram);
    }
}

// [Internal Member Functions]

OGLDrawPacket OGLResolver::resolve(const PassAssembly& assembly) {
    OGLDrawPacket packet;

    const auto& background = assembly.backgroundPass;
    const auto  resolveBackground = [&](const vec4& color, OGLTextureBinding cubemap) {
        const auto& pipeline = resolvePipeline(background.desc);
        const auto& element = resolveElement(_skyboxElement, background.desc);
        const auto  rotation = mat3_cast(inverse(background.orientation));
        packet.backgroundPass.emplace(OGLDrawPacket::BackgroundPass {pipeline, element, rotation, color,
                                                                     cubemap});
    };

    if (const auto* color = get_if<Color>(&background.contents)) {
        resolveBackground(color->rgba(), {});
    }
    else if (const auto* binding = get_if<TextureBinding>(&background.contents)) {
        if (!holds_alternative<shared_ptr<const CubeImage>>(binding->texture())) {
            log::e()("Skybox requires a CubeImage.");
        }
        else {
            const auto cubemap = _cache.resolveTextureBinding(*binding);
            if (cubemap.texture && cubemap.sampler) {
                resolveBackground(vec4 {0.0f}, cubemap);
            }
            else {
                log::e()("Failed to resolve the skybox texture or sampler.");
            }
        }
    }

    const auto& groundPass = assembly.groundPass;
    if (const auto& ground = groundPass.ground) {
        const auto& pipeline = resolvePipeline(groundPass.desc);
        const auto* material = get_if<Material>(&ground->fill);
        const auto* resolved = material ? &resolveMaterial(packet, *material, pipeline) : nullptr;
        packet.groundPass.emplace(OGLDrawPacket::GroundPass {pipeline, *ground, resolved});
    }

    // flatten the sorted lists in submission order. The assembly retains transforms and tint
    packet.items.reserve(assembly.opaquePassItems.size() + assembly.maskPassItems.size()
                         + assembly.transparentPassItems.size() + assembly.wireframePassItems.size());
    const auto resolveItems = [&](const vector<PassAssembly::Item>& items) {
        for (const auto& item : items) {
            if (!item.element) {
                continue;
            }

            const auto&        pipeline = resolvePipeline(item.desc);
            const auto&        element = resolveElement(*item.element, item.desc);
            const OGLMaterial* material = nullptr;
            if (item.desc.shaderKind == PipelineDesc::ShaderKind::Default) {
                if (!item.material) {
                    throw logic_error("Default shader requires a material.");
                }
                material = &resolveMaterial(packet, *item.material, pipeline);
            }
            packet.items.push_back({item, pipeline, element, material});
        }
    };
    resolveItems(assembly.opaquePassItems);
    resolveItems(assembly.maskPassItems);
    resolveItems(assembly.transparentPassItems);
    if (_wireframeProgram) {
        resolveItems(assembly.wireframePassItems);
    }

    const auto& lines = assembly.linesPass;
    if (!lines.lines.empty()) {
        const auto& pipeline = resolvePipeline(lines.desc);
        _debugLines.upload(lines.lines);
        packet.linesPass.emplace(OGLDrawPacket::LinesPass {pipeline, lines.model, _debugLines.vao,
                                                           _debugLines.vertexCount});
    }

    return packet;
}

// [Private Member Functions]

const OGLPipeline& OGLResolver::resolvePipeline(const PipelineDesc& desc) {
    return _cache.ensurePipeline(desc, programForShaderKind(desc.shaderKind), _wireframeProgram.has_value());
}

const OGLMeshElement& OGLResolver::resolveElement(MeshElement& element, const PipelineDesc& desc) {
    if (element.vertexLayout() != desc.vertexLayoutKey) {
        throw logic_error(std::format("VertexLayout mismatch: element={}, pipeline={}",
                                      static_cast<uint32_t>(element.vertexLayout()),
                                      static_cast<uint32_t>(desc.vertexLayoutKey)));
    }
    return _cache.ensureMeshElement(element);
}

const OGLMaterial& OGLResolver::resolveMaterial(OGLDrawPacket&     packet,
                                                const Material&    material,
                                                const OGLPipeline& pipeline) {
    // Construct in place on first use, independent of the layout or shader.
    const auto& resolved = packet.materials.try_emplace(&material, material, _cache).first->second;

    // The same material may be valid for another element. Only copy on the first incompatible property.
    OGLMaterial* fallback = nullptr;
    for (size_t i = 0; i < resolved.properties.size(); ++i) {
        const auto& property = resolved.properties[i];
        if (property.contents != OGLMaterial::Contents::Texture || pipeline.supportsMapping(property)) {
            continue;
        }
        if (!fallback) {
            fallback = &packet.fallbackMaterials.emplace_front(resolved);
        }
        fallback->properties[i] = {OGLMaterial::Contents::Color, Color::Magenta().rgba()};
    }

    return fallback ? *fallback : resolved;
}

GLSLProgram& OGLResolver::programForShaderKind(PipelineDesc::ShaderKind kind) {
    using ShaderKind = PipelineDesc::ShaderKind;
    switch (kind) {
        case ShaderKind::Skybox:
            return _skyboxProgram;
        case ShaderKind::Ground:
            return _groundProgram;
        case ShaderKind::Default:
            return _defaultProgram;
        case ShaderKind::Wireframe:
            return _wireframeProgram.value();
        case ShaderKind::Lines:
            return _linesProgram;
    }
    throw logic_error("Unsupported shader kind.");
}

} // namespace a3d
