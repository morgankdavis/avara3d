//
//  OGLResourceCache.cc
//  avara3d
//
//  Created by Morgan Davis on 12/31/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLResourceCache.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>
#include <variant>

#include "a3d/Assert.h"
#include "a3d/Buffer.h"
#include "a3d/Image.h"
#include "a3d/CubeImage.h"
#include "a3d/log/Log.h"
#include "a3d/mesh/IndexAccess.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/mesh/MeshElement.h"
#include "a3d/mesh/VertexAccess.h"
#include "a3d/mesh/VertexLayout.h"
#include "a3d/mesh/VertexLayoutDesc.h"
#include "a3d/render/backend/opengl/gl.h"
#include "a3d/render/backend/opengl/OGLMemoryTracker.h"
#include "a3d/visual/material/Material.h"
#include "a3d/visual/material/Sampler.h"
#include "a3d/visual/material/Texture.h"
#include "a3d/visual/material/TextureBinding.h"

using namespace std;

namespace a3d {

// [Internal Member Functions]

OGLMaterial::OGLMaterial(const Material& material, OGLResourceCache& cache):
    properties {},
    specularExponent {material.specularExponent()},
    locksAmbientWithDiffuse {material.locksAmbientWithDiffuse()},
    alphaMode {material.alphaMode()},
    alphaCutoff {material.alphaCutoff()} {

    for (const auto& [property, type] : material.properties()) {
        auto& out = properties[static_cast<size_t>(type)];
        if (const auto* color = get_if<Color>(property)) {
            out.contents = Contents::Color;
            out.color = color->rgba();
        }
        else if (const auto* binding = get_if<TextureBinding>(property)) {
            const auto& mapping = binding->uvMapping();
            if (!holds_alternative<shared_ptr<const Image>>(binding->texture())
                || (mapping && mapping->channel > 1)) {
                out = {Contents::Color, Color::Magenta().rgba()};
                continue;
            }

            const auto pair = cache.resolveTextureBinding(*binding);
            if (!pair.texture || !pair.sampler) {
                out = {Contents::Color, Color::Magenta().rgba()};
                continue;
            }

            out.contents = Contents::Texture;
            out.binding = pair;
            if (mapping) {
                out.hasUVMapping = true;
                out.uvChannel = mapping->channel;
                out.uvTransform = mapping->transform;
            }
            if (type == Material::PropertyType::Diffuse) {
                out.color = material.diffuseTextureFactor().rgba();
            }
            else if (type == Material::PropertyType::Specular) {
                out.color = material.specularTextureFactor().rgba();
            }
        }
    }
}

OGLPipeline::OGLPipeline(const PipelineDesc& desc, GLSLProgram& program, bool polygonModeSupported):
    desc {desc},
    program {program},
    polygonMode {0},
    hasUV0 {false},
    hasUV1 {false} {

    const auto& layout = GetVertexLayoutDesc(desc.vertexLayoutKey);
    const auto  has = [&](VertexSemantic semantic) {
        return VertexAccess::FindAttrib(layout, semantic) != nullptr;
    };
    using ShaderKind = PipelineDesc::ShaderKind;
    if (desc.shaderKind != ShaderKind::Ground && !has(VertexSemantic::Position)) {
        throw logic_error("Vertex layout lacks positions.");
    }
    if (desc.shaderKind == ShaderKind::Default && !has(VertexSemantic::Normal)) {
        throw logic_error("Default shader requires vertex normals.");
    }
    if (desc.shaderKind == ShaderKind::Lines && !has(VertexSemantic::Color0)) {
        throw logic_error("Lines require vertex colors.");
    }
    hasUV0 = has(VertexSemantic::TexCoord0);
    hasUV1 = has(VertexSemantic::TexCoord1);

    if (!polygonModeSupported) {
        return;
    }
#ifdef A3D_GL_DESKTOP
    switch (desc.fillMode) {
        case Material::FillMode::Fill:
            polygonMode = GL_FILL;
            break;
        case Material::FillMode::Lines:
            polygonMode = GL_LINE;
            break;
        case Material::FillMode::Points:
            polygonMode = GL_POINT;
            break;
    }
#elif defined(A3D_GL_WEB)
    // WEBGL_polygon_mode lacks point mode. Restore fill after a previous lines pipeline.
    polygonMode = desc.fillMode == Material::FillMode::Lines ? GL_LINE_WEBGL : GL_FILL_WEBGL;
#endif
}

bool OGLPipeline::supportsMapping(const OGLMaterial::Property& property) const {
    if (desc.shaderKind == PipelineDesc::ShaderKind::Ground) {
        // Ground generates UV0 from world-space XZ and accepts an omitted mapping.
        return property.uvChannel == 0;
    }
    return property.hasUVMapping && (property.uvChannel == 0 ? hasUV0 : hasUV1);
}

std::size_t SamplerHash::operator()(const Sampler& sampler) const noexcept {

    std::size_t seed = 0;

    auto combine = [&seed](std::size_t hash) {
        seed ^= hash + 0x9e3779b9u + (seed << 6u) + (seed >> 2u);
    };

    combine(std::hash<uint16_t> {}(static_cast<uint16_t>(sampler.minificationFilter())));
    combine(std::hash<uint16_t> {}(static_cast<uint16_t>(sampler.magnificationFilter())));
    combine(std::hash<float> {}(sampler.maxAnisotropy()));
    combine(std::hash<uint16_t> {}(static_cast<uint16_t>(sampler.wrapS())));
    combine(std::hash<uint16_t> {}(static_cast<uint16_t>(sampler.wrapT())));
    combine(std::hash<uint16_t> {}(static_cast<uint16_t>(sampler.wrapR())));

    return seed;
}

namespace {

    // [Private Non-Member Prototypes]

    GLenum   GLFilterModeForFilterMode(Sampler::FilterMode mode);
    GLenum   GLWrapModeForWrapMode(Sampler::WrapMode mode);
    bool     UsesMipmaps(Sampler::FilterMode mode);
    void     GLAttribFor(VertexAttribFormat f, GLint& comps, GLenum& type);
    GLenum   GLTargetForTexture(const Texture& texture);
    unsigned BufferTextureContents(const Texture& texture);
    GLenum   GLIndexTypeForIndexFormat(IndexFormat format);
    uint64_t TextureStorageBytes(const Texture& texture, bool includeMipmaps);

} // namespace

// [Internal Lifecycle Functions]

OGLResourceCache::OGLResourceCache(OGLMemoryTracker& memoryTracker):
    _memoryTracker {memoryTracker},
    _elementCount {0} {}

OGLResourceCache::~OGLResourceCache() {
    log::d()("Destroying OGLResourceCache {:p}", static_cast<void*>(this));

    for (auto& entry : _meshMap) {
        releaseMesh(entry.second.resource);
    }

    for (auto& entry : _textureMap) {
        releaseTexture(entry.second.resource);
    }

    for (const auto& entry : _samplerMap) {

        const auto& resource = entry.second;

        if (resource.id != 0) {

            const GLuint id = resource.id;

            glDeleteSamplers(1, &id);
        }
    }
}

// [Internal Member Functions]

void OGLResourceCache::collect(GPUResourceStats& stats) const {
    stats.meshes = static_cast<uint32_t>(_meshMap.size());
    stats.elements = _elementCount;
    stats.textures = static_cast<uint32_t>(_textureMap.size());
    stats.samplers = static_cast<uint32_t>(_samplerMap.size());
    stats.pipelines = static_cast<uint32_t>(_pipelineMap.size());
    _memoryTracker.collect(stats);
}

void OGLResourceCache::releaseExpiredResources() {
    releaseExpiredMeshes();
    releaseExpiredTextures();
}

const OGLPipeline& OGLResourceCache::ensurePipeline(const PipelineDesc& desc,
                                                    GLSLProgram&        program,
                                                    bool                polygonModeSupported) {
    // Packet references to map entries remain valid when later insertions rehash the map.
    const auto [it, inserted] = _pipelineMap.try_emplace(desc, desc, program, polygonModeSupported);
    if (inserted) {
        _memoryTracker.recordCreation();
    }
    return it->second;
}

const OGLMesh& OGLResourceCache::ensureMesh(const shared_ptr<Mesh>& mesh) {
    if (!mesh) {
        throw invalid_argument("Cannot upload a null mesh.");
    }

    auto [it, inserted] = _meshMap.try_emplace(mesh.get());
    auto& entry = it->second;
    if (!inserted) {
        if (!entry.owner.expired()) {
            return entry.resource;
        }
        // a new mesh can reuse a previous owner's address
        releaseMesh(entry.resource);
    }

    try {
        const auto& elements = mesh->elements();
        auto&       resources = entry.resource.elements;
        resources.reserve(elements.size());
        for (const auto& element : elements) {
            uploadMeshElement(*element, resources.emplace_back());
        }
        entry.owner = mesh;
    }
    catch (...) {
        // include the partially uploaded element and allow a clean retry
        destroyMeshElements(entry.resource);
        _meshMap.erase(it);
        throw;
    }

    _elementCount += static_cast<uint32_t>(entry.resource.elements.size());
    _memoryTracker.recordCreation();
    return entry.resource;
}

OGLTextureBinding OGLResourceCache::resolveTextureBinding(const TextureBinding& binding) {

    const bool  mipmapsRequired = UsesMipmaps(binding.sampler().minificationFilter());
    const auto  texture = ensureTexture(binding.texture(), mipmapsRequired);
    const auto& sampler = ensureSampler(binding.sampler());

    return {.texture = texture.id, .sampler = sampler.id};
}

OGLTexture OGLResourceCache::ensureTexture(const Texture& texture, bool mipmapsRequired) {

    const auto* key = std::visit(
        [](const auto& image) -> const void* {
            return image.get();
        },
        texture);
    if (!key) {
        return {};
    }

    auto& entry = _textureMap[key];
    auto& resource = entry.resource;

    // A new image can reuse an old address before the next cleanup.
    if (resource.id && entry.image.expired()) {
        releaseTexture(resource);
    }

    if (!resource.id) {
        resource.id = BufferTextureContents(texture);
        if (!resource.id) {
            _textureMap.erase(key);
            log::e()("Failed to upload texture for image {:p}", key);
            return {};
        }

        std::visit(
            [&entry](const auto& image) {
                entry.image = image;
            },
            texture);
        const auto bytes = TextureStorageBytes(texture, false);
        _memoryTracker.recordCreation();
        _memoryTracker.recordUpload(bytes);
        _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Texture, resource.id},
                                     OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::Texture, bytes);
    }

    if (mipmapsRequired && !resource.mipmapsGenerated) {
        const GLenum target = GLTargetForTexture(texture);
        glBindTexture(target, resource.id);
        glGenerateMipmap(target);
        resource.mipmapsGenerated = true;

        _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Texture, resource.id},
                                     OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::Texture,
                                     TextureStorageBytes(texture, true));
    }

    return resource;
}

const OGLSampler& OGLResourceCache::ensureSampler(const Sampler& sampler) {

    if (const auto it = _samplerMap.find(sampler); it != _samplerMap.end()) {
        return it->second;
    }

    GLuint id = 0;
    glGenSamplers(1, &id);

    if (id == 0) {
        throw runtime_error("Unable to create OpenGL sampler.");
    }

    glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER,
                        static_cast<GLint>(GLFilterModeForFilterMode(sampler.minificationFilter())));
    glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER,
                        static_cast<GLint>(GLFilterModeForFilterMode(sampler.magnificationFilter())));
    glSamplerParameteri(id, GL_TEXTURE_WRAP_S, static_cast<GLint>(GLWrapModeForWrapMode(sampler.wrapS())));
    glSamplerParameteri(id, GL_TEXTURE_WRAP_T, static_cast<GLint>(GLWrapModeForWrapMode(sampler.wrapT())));
    glSamplerParameteri(id, GL_TEXTURE_WRAP_R, static_cast<GLint>(GLWrapModeForWrapMode(sampler.wrapR())));

#ifdef A3D_GL_DESKTOP
    if (GLAD_GL_EXT_texture_filter_anisotropic) {
        GLfloat largest = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &largest);

        glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_EXT, math::min(sampler.maxAnisotropy(), largest));
    }
#endif

    const auto [it, inserted] = _samplerMap.emplace(sampler, OGLSampler {.id = id});

    if (inserted) {
        _memoryTracker.recordCreation();
    }
    else {
        glDeleteSamplers(1, &id);
    }

    return it->second;
}

// [Private Member Functions]

void OGLResourceCache::releaseExpiredMeshes() {

    for (auto it = _meshMap.begin(); it != _meshMap.end();) {
        if (it->second.owner.expired()) {
            releaseMesh(it->second.resource);
            it = _meshMap.erase(it);
        }
        else {
            ++it;
        }
    }
}

void OGLResourceCache::releaseExpiredTextures() {

    for (auto it = _textureMap.begin(); it != _textureMap.end();) {
        if (it->second.image.expired()) {
            releaseTexture(it->second.resource);
            it = _textureMap.erase(it);
        }
        else {
            ++it;
        }
    }
}

void OGLResourceCache::uploadMeshElement(const MeshElement& element, OGLMeshElement& resource) {

    resource.vertexLayoutKey = element.vertexLayout();
    resource.vertexCount = element.vertexCount();
    const auto& desc = GetVertexLayoutDesc(resource.vertexLayoutKey);
    const auto  vertices = element.vertexBytes();
    const auto  stride = element.vertexStride();

    A3D_ASSERT(desc.stride == stride);
    A3D_ASSERT(vertices.size() == size_t(resource.vertexCount) * size_t(stride));

    glGenVertexArrays(1, &resource.vao);
    glGenBuffers(1, &resource.vbo);
    if (!resource.vao || !resource.vbo) {
        throw runtime_error("Couldn't create mesh vertex array or buffer.");
    }

    glBindVertexArray(resource.vao);
    glBindBuffer(GL_ARRAY_BUFFER, resource.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size()), vertices.data(), GL_STATIC_DRAW);
    _memoryTracker.recordUpload(vertices.size());

    _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, resource.vbo},
                                 OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::VertexBuffer,
                                 vertices.size());

    for (const auto& a : desc.attribs) {
        GLint  comps = 0;
        GLenum type = 0;
        GLAttribFor(a.format, comps, type);
        glEnableVertexAttribArray(a.location);
        glVertexAttribPointer(a.location, comps, type, a.normalized ? GL_TRUE : GL_FALSE, stride,
                              reinterpret_cast<const void*>(static_cast<uintptr_t>(a.offset)));
    }

    const auto indices = IndexAccess::GetIndexStreamView(element);
    if (!indices) {
        return;
    }

    const auto indexBytes = element.indexBytes().size();
    A3D_ASSERT(indices->base == element.indexBytes().data());
    A3D_ASSERT(indices->count == element.indexCount());
    A3D_ASSERT(indices->format == element.indexFormat());
    A3D_ASSERT(IndexStride(indices->format) == 2u || IndexStride(indices->format) == 4u);
    A3D_ASSERT(indexBytes == size_t(indices->count) * size_t(IndexStride(indices->format)));

    resource.indexCount = indices->count;
    resource.indexType = GLIndexTypeForIndexFormat(indices->format);
    glGenBuffers(1, &resource.ebo);
    if (!resource.ebo) {
        throw runtime_error("Couldn't create mesh index buffer.");
    }

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, resource.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indexBytes), indices->base, GL_STATIC_DRAW);
    _memoryTracker.recordUpload(indexBytes);

    _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, resource.ebo},
                                 OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::IndexBuffer,
                                 indexBytes);
}

void OGLResourceCache::releaseMesh(OGLMesh& resource) {
    _elementCount -= static_cast<uint32_t>(resource.elements.size());
    _memoryTracker.recordRelease();
    destroyMeshElements(resource);
}

void OGLResourceCache::destroyMeshElements(OGLMesh& resource) {
    for (const auto& element : resource.elements) {
        if (element.vao) {
            glDeleteVertexArrays(1, &element.vao);
        }
        if (element.vbo) {
            _memoryTracker.removeAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, element.vbo});
            glDeleteBuffers(1, &element.vbo);
        }
        if (element.ebo) {
            _memoryTracker.removeAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, element.ebo});
            glDeleteBuffers(1, &element.ebo);
        }
    }
    resource.elements.clear();
}

void OGLResourceCache::releaseTexture(OGLTexture& resource) {
    if (resource.id) {
        _memoryTracker.recordRelease();
        _memoryTracker.removeAllocation({OGLMemoryTracker::ObjectNamespace::Texture, resource.id});
        const GLuint id = resource.id;
        glDeleteTextures(1, &id);
        resource = {};
    }
}

namespace {

    // [Private Non-Member Functions]

    GLenum GLFilterModeForFilterMode(Sampler::FilterMode mode) {
        switch (mode) {
            case Sampler::FilterMode::Nearest:
                return GL_NEAREST;
            case Sampler::FilterMode::Linear:
                return GL_LINEAR;
            case Sampler::FilterMode::NearestMipmapNearest:
                return GL_NEAREST_MIPMAP_NEAREST;
            case Sampler::FilterMode::LinearMipmapNearest:
                return GL_LINEAR_MIPMAP_NEAREST;
            case Sampler::FilterMode::NearestMipmapLinear:
                return GL_NEAREST_MIPMAP_LINEAR;
            case Sampler::FilterMode::LinearMipmapLinear:
                return GL_LINEAR_MIPMAP_LINEAR;
        }
        return GL_LINEAR;
    }

    GLenum GLWrapModeForWrapMode(Sampler::WrapMode mode) {
        switch (mode) {
            case Sampler::WrapMode::ClampToEdge:
                return GL_CLAMP_TO_EDGE;
            case Sampler::WrapMode::Repeat:
                return GL_REPEAT;
            default:
                return GL_MIRRORED_REPEAT;
        }
    }

    bool UsesMipmaps(Sampler::FilterMode mode) {
        switch (mode) {
            case Sampler::FilterMode::NearestMipmapNearest:
            case Sampler::FilterMode::NearestMipmapLinear:
            case Sampler::FilterMode::LinearMipmapNearest:
            case Sampler::FilterMode::LinearMipmapLinear:
                return true;
            default:
                return false;
        }
    }

    void GLAttribFor(VertexAttribFormat f, GLint& comps, GLenum& type) {
        switch (f) {
            case VertexAttribFormat::F32x2:
                comps = 2;
                type = GL_FLOAT;
                break;
            case VertexAttribFormat::F32x3:
                comps = 3;
                type = GL_FLOAT;
                break;
            case VertexAttribFormat::F32x4:
                comps = 4;
                type = GL_FLOAT;
                break;
        }
    }

    GLenum GLTargetForTexture(const Texture& texture) {
        return holds_alternative<shared_ptr<const Image>>(texture) ? GL_TEXTURE_2D : GL_TEXTURE_CUBE_MAP;
    }

    unsigned BufferTextureContents(const Texture& texture) {

        GLuint id = 0;
        glGenTextures(1, &id);
        if (!id) {
            return 0;
        }

        glBindTexture(GLTargetForTexture(texture), id);

        const auto upload = [](GLenum target, const Image& image) {
            const GLint internalFormat = image.encoding() == Image::Encoding::SRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;
            glTexImage2D(target, 0, internalFormat, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         image.buffer().data());
        };

        if (const auto* image = get_if<shared_ptr<const Image>>(&texture)) {
            upload(GL_TEXTURE_2D, **image);
        }
        else {
            const auto& cube = get<shared_ptr<const CubeImage>>(texture);
            using Face = CubeImage::Face;

            // OpenGL numbers cubemap targets consecutively in this order.
            constexpr array faces {Face::X_Pos, Face::X_Neg, Face::Y_Pos,
                                   Face::Y_Neg, Face::Z_Pos, Face::Z_Neg};
            for (size_t i = 0; i < faces.size(); ++i) {
                upload(GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(i), cube->face(faces[i]));
            }
        }

        return id;
    }

    GLenum GLIndexTypeForIndexFormat(IndexFormat format) {
        switch (format) {
            case IndexFormat::U16:
                return GL_UNSIGNED_SHORT;
            case IndexFormat::U32:
                return GL_UNSIGNED_INT;
            default:
                return GL_UNSIGNED_INT;
        }
    }

    uint64_t TextureStorageBytes(const Texture& texture, bool includeMipmaps) {

        auto [width, height] = std::visit(
            [](const auto& image) {
                return pair<uint64_t, uint64_t> {image->width(), image->height()};
            },
            texture);

        if (width == 0 || height == 0) {
            return 0;
        }

        constexpr uint64_t BYTES_PER_PIXEL = 4;

        uint64_t bytes = 0;

        while (true) {
            bytes += width * height * BYTES_PER_PIXEL;

            if (!includeMipmaps || (width == 1 && height == 1)) {
                break;
            }

            width = math::max<uint64_t>(1, width / 2);
            height = math::max<uint64_t>(1, height / 2);
        }

        // CubeImage requires all six faces to have identical dimensions.
        return holds_alternative<shared_ptr<const CubeImage>>(texture) ? 6 * bytes : bytes;
    }

} // namespace
} // namespace a3d
