//
//  OGLResolver.cc
//  avara3d
//
//  Created by Morgan Davis on 12/23/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLResolver.h"

#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <variant>
#include <vector>

#include "a3d/CubeImage.h"
#include "a3d/log/Log.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/mesh/primitive/Box.h"
#include "a3d/render/backend/opengl/gl.h"
#include "a3d/render/backend/opengl/OGLEnvironmentBuffer.h"
#include "a3d/render/backend/opengl/OGLLines.h"
#include "a3d/scene/Node.h"
#include "a3d/util/Enum.h"
#include "a3d/visual/Surface.h"
#include "a3d/visual/light/AmbientLight.h"
#include "a3d/visual/light/DirectionalLight.h"
#include "a3d/visual/light/PointLight.h"
#include "a3d/visual/light/SpotLight.h"

using namespace a3d::math;
using namespace std;

namespace a3d {

namespace {

    // [Private Non-Member Prototypes]

    const OGLMeshElement& ResolveElement(const OGLMesh& mesh, uint32_t elementIndex, const PipelineDesc& desc);
    void                  ResolveEnvironment(OGLEnvironmentBuffer::Block&     out,
                                             const PassAssembly::Environment& environment,
                                             const Renderer::FrameParams&     frame);

} // namespace

// [Internal Lifecycle Functions]

OGLResolver::OGLResolver(OGLResourceCache&     cache,
                         OGLLines&             lines,
                         OGLEnvironmentBuffer& environmentBuffer,
                         bool                  polygonModeSupported):
    _cache {cache},
    _lines {lines},
    _environmentBuffer {environmentBuffer},
    _backgroundMesh {Box::Mesh(1.0f, 1.0f, 1.0f)},
    _skyboxProgram {"skybox"},
    _groundProgram {"ground"},
    _defaultProgram {"default"},
    _linesProgram {"lines"},
    _programCount {0} {

    if (polygonModeSupported) {
        _wireframeProgram.emplace("wireframe");
    }

    for (auto* program : {&_skyboxProgram, &_groundProgram, &_defaultProgram, &_linesProgram,
                          _wireframeProgram ? &*_wireframeProgram : nullptr}) {
        if (!program) {
            continue;
        }
        ++_programCount;

        const GLuint index = glGetUniformBlockIndex(program->glID(), "EnvironmentBlock");
        if (index != GL_INVALID_INDEX) {
            glUniformBlockBinding(program->glID(), index, OGLEnvironmentBuffer::BINDING_POINT);
        }
    }
}

// [Internal Member Functions]

std::uint32_t OGLResolver::programCount() const {
    return _programCount;
}

OGLDrawPacket OGLResolver::resolve(const PassAssembly& assembly, const Renderer::FrameParams& frame) {

    // release expired resources before allocating new ones
    _cache.releaseExpiredResources();

    OGLDrawPacket packet;

    OGLEnvironmentBuffer::Block environment {};
    ResolveEnvironment(environment, assembly.environment, frame);
    _environmentBuffer.upload(environment);

    const auto& background = assembly.backgroundPass;
    const auto  resolveBackground = [&](const vec4& color, OGLTextureBinding cubemap) {
        const auto& pipeline = resolvePipeline(background.desc);
        const auto& element = ResolveElement(_cache.ensureMesh(_backgroundMesh), 0, background.desc);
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

    // flatten the sorted lists in submission order. the assembly retains transforms and tint
    packet.items.reserve(assembly.opaquePassItems.size() + assembly.maskPassItems.size()
                         + assembly.transparentPassItems.size() + assembly.wireframePassItems.size());

    // one cache lookup per distinct mesh, shared by all passes
    vector<const OGLMesh*> resolvedMeshes(assembly.meshes.size());
    const auto             resolveItems = [&](const vector<PassAssembly::Item>& items) {
        for (const auto& item : items) {
            auto& mesh = resolvedMeshes.at(item.meshIndex);
            if (!mesh) {
                mesh = &_cache.ensureMesh(assembly.meshes[item.meshIndex]);
            }

            const auto&        pipeline = resolvePipeline(item.desc);
            const auto&        element = ResolveElement(*mesh, item.elementIndex, item.desc);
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

    const auto& linesPass = assembly.linesPass;
    if (!linesPass.lines.empty()) {
        const auto& pipeline = resolvePipeline(linesPass.desc);
        _lines.upload(linesPass.lines);
        packet.linesPass.emplace(OGLDrawPacket::LinesPass {pipeline, linesPass.model, _lines.vao,
                                                           _lines.vertexCount});
    }

    return packet;
}

// [Private Member Functions]

const OGLPipeline& OGLResolver::resolvePipeline(const PipelineDesc& desc) {
    return _cache.ensurePipeline(desc, programForShaderKind(desc.shaderKind), _wireframeProgram.has_value());
}

const OGLMaterial& OGLResolver::resolveMaterial(OGLDrawPacket&     packet,
                                                const Material&    material,
                                                const OGLPipeline& pipeline) {
    // construct in place on first use, independent of the layout or shader
    const auto& resolved = packet.materials.try_emplace(&material, material, _cache).first->second;

    // the same material may be valid for another element. only copy on the first incompatible property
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

namespace {

    // [Private Non-Member Functions]

    const OGLMeshElement& ResolveElement(const OGLMesh& mesh, uint32_t elementIndex, const PipelineDesc& desc) {
        const auto& element = mesh.elements.at(elementIndex);
        if (element.vertexLayoutKey != desc.vertexLayoutKey) {
            throw logic_error(std::format("VertexLayout mismatch: element={}, pipeline={}",
                                          static_cast<uint32_t>(element.vertexLayoutKey),
                                          static_cast<uint32_t>(desc.vertexLayoutKey)));
        }
        return element;
    }

    void ResolveEnvironment(OGLEnvironmentBuffer::Block&     out,
                            const PassAssembly::Environment& environment,
                            const Renderer::FrameParams&     frame) {
        using Environment = OGLEnvironmentBuffer::Block;

        out.viewPosition_world = translation(inverse(frame.view));
        out.contrast = frame.contrast;

        if (const auto& surface = environment.surface) {
            if (const auto* plane = get_if<PlaneSurface>(&*surface)) {
                out.surface.type = Environment::SurfaceType::Plane;
                out.surface.planeHeight = plane->height;
            }
            else if (const auto* sphere = get_if<SphereSurface>(&*surface)) {
                out.surface.type = Environment::SurfaceType::Sphere;
                out.surface.sphereCenter = sphere->center;
                out.surface.sphereRadius = sphere->radius;
            }
        }

        if (const auto& fog = environment.fog) {
            out.fog.color = fog->color.rgba();
            out.fog.startDistance = fog->startDistance;
            out.fog.endDistance = fog->endDistance;
            out.fog.transitionExponent = fog->transitionExponent;
            out.fog.enabled = 1u;
            out.fogAffectsGround = fog->affectsGround ? 1u : 0u;
        }

        if (const auto& atmosphere = environment.atmosphere) {
            out.atmosphere.enabled = 1u;
            out.atmosphere.scaleHeight = atmosphere->scaleHeight;

            if (const auto& haze = atmosphere->haze) {
                out.atmosphere.haze.color = haze->color.rgba();
                out.atmosphere.haze.density = haze->density;
                out.atmosphere.haze.enabled = 1u;
            }

            if (const auto& glow = atmosphere->limbGlow) {
                out.atmosphere.limbGlow.color = glow->color.rgba();
                out.atmosphere.limbGlow.intensity = glow->intensity;
                out.atmosphere.limbGlow.enabled = 1u;
            }
        }

        if (environment.defaultLightingEnabled) {
            out.defaultLightingEnabled = 1u;
            return;
        }

        const mat3 viewRotation {frame.view};
        for (const auto* node : environment.lightNodes) {
            const auto* light = node->light().get();
            if (const auto* ambient = dynamic_cast<const AmbientLight*>(light)) {
                if (out.numAmbientLights < Environment::MAX_AMBIENT_LIGHTS) {
                    out.ambientLights[out.numAmbientLights++].color = ambient->color().rgba();
                }
            }
            else if (const auto* directional = dynamic_cast<const DirectionalLight*>(light)) {
                if (out.numDirectionalLights < Environment::MAX_DIRECTIONAL_LIGHTS) {
                    auto& dst = out.directionalLights[out.numDirectionalLights++];
                    dst.color = directional->color().rgba();
                    dst.intensity = directional->intensity();
                    dst.direction_eye = normalize(viewRotation * node->worldForward());
                }
            }
            else if (const auto* point = dynamic_cast<const PointLight*>(light)) {
                if (out.numPointLights < Environment::MAX_POINT_LIGHTS) {
                    auto& dst = out.pointLights[out.numPointLights++];
                    dst.color = point->color().rgba();
                    dst.intensity = point->intensity();
                    dst.position_eye = vec3(frame.view * vec4 {node->worldPosition(), 1.0f});
                    dst.constantAttenuation = point->attenuation().constant;
                    dst.linearAttenuation = point->attenuation().linear;
                    dst.quadraticAttenuation = point->attenuation().quadratic;
                }
            }
            else if (const auto* spot = dynamic_cast<const SpotLight*>(light)) {
                if (out.numSpotLights < Environment::MAX_SPOT_LIGHTS) {
                    auto& dst = out.spotLights[out.numSpotLights++];
                    dst.color = spot->color().rgba();
                    dst.intensity = spot->intensity();
                    dst.position_eye = vec3(frame.view * vec4 {node->worldPosition(), 1.0f});
                    dst.direction_eye = normalize(viewRotation * node->worldForward());
                    dst.innerAngleCos = spot->innerAngleCos();
                    dst.outerAngleCos = spot->outerAngleCos();
                    dst.featheringMode = util::enums::to_underlying(spot->featheringMode());
                    dst.constantAttenuation = spot->attenuation().constant;
                    dst.linearAttenuation = spot->attenuation().linear;
                    dst.quadraticAttenuation = spot->attenuation().quadratic;
                }
            }
        }
    }

} // namespace
} // namespace a3d
