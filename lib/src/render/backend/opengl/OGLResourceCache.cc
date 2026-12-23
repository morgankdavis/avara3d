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
#include <stdexcept>
#include <utility>
#include <variant>

#include "a3d/Assert.h"
#include "a3d/Buffer.h"
#include "a3d/Image.h"
#include "a3d/CubeImage.h"
#include "a3d/log/Log.h"
#include "a3d/mesh/IndexAccess.h"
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
    program {program} {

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
    _memoryTracker {memoryTracker} {}

OGLResourceCache::~OGLResourceCache() {
    log::d()("Destroying OGLResourceCache {:p}", static_cast<void*>(this));

    for (const auto& [element, resource] : _meshElementMap) {
        if (resource.ebo != 0) {
            _memoryTracker.removeAllocation({
                OGLMemoryTracker::ObjectNamespace::Buffer,
                resource.ebo,
            });

            const GLuint ebo = resource.ebo;
            glDeleteBuffers(1, &ebo);
        }

        if (resource.vbo != 0) {
            _memoryTracker.removeAllocation({
                OGLMemoryTracker::ObjectNamespace::Buffer,
                resource.vbo,
            });

            const GLuint vbo = resource.vbo;
            glDeleteBuffers(1, &vbo);
        }

        if (resource.vao != 0) {
            const GLuint vao = resource.vao;
            glDeleteVertexArrays(1, &vao);
        }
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

const OGLPipeline& OGLResourceCache::ensurePipeline(const PipelineDesc& desc,
                                                    GLSLProgram&        program,
                                                    bool                polygonModeSupported) {
    // Packet references to map entries remain valid when later insertions rehash the map.
    return _pipelineMap.try_emplace(desc, desc, program, polygonModeSupported).first->second;
}

const OGLMeshElement& OGLResourceCache::ensureMeshElement(MeshElement& element) {

    // find/create cache entry
    auto [it, inserted] = _meshElementMap.try_emplace(&element, OGLMeshElement {});
    auto& res = it->second;

    const VertexLayout layout = element.vertexLayout();

    const bool vDirty = util::bitmask::contains(element.dirtyMask(), MeshElement::DirtyMask::VertexData);
    const bool iDirty = util::bitmask::contains(element.dirtyMask(), MeshElement::DirtyMask::IndexData);

    const bool missing = (res.vao == 0);
    const bool layoutChanged = (!missing && res.vertexLayoutKey != layout);

    if (!vDirty && !iDirty && !missing && !layoutChanged) {
        return res;
    }

    // if rebuilding, delete old GL objects
    if (!missing) {
        _memoryTracker.removeAllocation({
            OGLMemoryTracker::ObjectNamespace::Buffer,
            res.vbo,
        });

        _memoryTracker.removeAllocation({
            OGLMemoryTracker::ObjectNamespace::Buffer,
            res.ebo,
        });

        glDeleteBuffers(1, (GLuint*) &res.vbo);
        glDeleteBuffers(1, (GLuint*) &res.ebo);
        glDeleteVertexArrays(1, (GLuint*) &res.vao);
        res = {};
    }

    res.vertexLayoutKey = layout;

    // create GL objects
    glGenVertexArrays(1, &res.vao);
    if (!res.vao) {
        throw runtime_error("Couldn't create mesh vertex array.");
    }
    glGenBuffers(1, &res.vbo);
    glGenBuffers(1, &res.ebo);
    if (!res.vbo || !res.ebo) {
        glDeleteBuffers(1, &res.vbo);
        glDeleteBuffers(1, &res.ebo);
        glDeleteVertexArrays(1, &res.vao);
        res = {};
        throw runtime_error("Couldn't create mesh buffers.");
    }

    glBindVertexArray((GLuint) res.vao);

    // vertex buffer

    const VertexLayoutDesc& desc = GetVertexLayoutDesc(layout);

    const auto     vb = element.vertexBytes();
    const uint32_t vcount = element.vertexCount();
    const uint16_t stride = element.vertexStride();

    A3D_ASSERT(desc.stride == stride);
    A3D_ASSERT(vb.size() == size_t(vcount) * size_t(stride));

    glBindBuffer(GL_ARRAY_BUFFER, (GLuint) res.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr) vb.size(), (const void*) vb.data(), GL_STATIC_DRAW);

    _memoryTracker.setAllocation(
        {
            OGLMemoryTracker::ObjectNamespace::Buffer,
            res.vbo,
        },
        OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::VertexBuffer, vb.size());

    // setup vertex attributes from the descriptor
    for (const auto& a : desc.attribs) {

        GLint      comps = 0;
        GLenum     type = 0;
        const bool isIntegerAttrib = false;

        GLAttribFor(a.format, comps, type);

        glEnableVertexAttribArray(a.location);

        glVertexAttribPointer(a.location, comps, type, a.normalized ? GL_TRUE : GL_FALSE, stride,
                              (const void*) (uintptr_t) a.offset);
    }

    // index buffer

    res.vertexCount = vcount;

    auto ivOpt = IndexAccess::GetIndexStreamView(element);
    if (!ivOpt) {
        // non-indexed mesh
        res.indexCount = 0;
        res.indexType = GL_UNSIGNED_INT;

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint) res.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, 0, nullptr, GL_STATIC_DRAW);

        _memoryTracker.setAllocation(
            {
                OGLMemoryTracker::ObjectNamespace::Buffer,
                res.ebo,
            },
            OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::IndexBuffer, 0);
    }
    else {
        const IndexStreamView iv = *ivOpt;

        A3D_ASSERT(iv.base != nullptr);
        A3D_ASSERT(iv.count == element.indexCount());
        A3D_ASSERT(iv.format == element.indexFormat());
        A3D_ASSERT(IndexStride(iv.format) == 2u || IndexStride(iv.format) == 4u);

        A3D_ASSERT(element.indexBytes().data() == iv.base);
        A3D_ASSERT(element.indexBytes().size() == size_t(iv.count) * size_t(IndexStride(iv.format)));

        res.indexCount = iv.count;
        res.indexType = GLIndexTypeForIndexFormat(iv.format);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint) res.ebo);

        const size_t indexBufferSize = size_t(iv.count) * size_t(IndexStride(iv.format));

        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr) indexBufferSize, (const void*) iv.base,
                     GL_STATIC_DRAW);

        _memoryTracker.setAllocation(
            {
                OGLMemoryTracker::ObjectNamespace::Buffer,
                res.ebo,
            },
            OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::IndexBuffer, indexBufferSize);
    }

    element.dirtyMask(util::bitmask::remove(element.dirtyMask(), MeshElement::DirtyMask::VertexData));
    element.dirtyMask(util::bitmask::remove(element.dirtyMask(), MeshElement::DirtyMask::IndexData));

    return res;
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

    // A new image can reuse an old address before the next frame's cleanup.
    if (resource.id && entry.image.expired()) {
        releaseTexture(resource);
    }

    if (!resource.id) {
        resource.id = BufferTextureContents(texture);
        if (!resource.id) {
            log::e()("Failed to upload texture for image {:p}", key);
            return {};
        }

        std::visit(
            [&entry](const auto& image) {
                entry.image = image;
            },
            texture);
        _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Texture, resource.id},
                                     OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::Texture,
                                     TextureStorageBytes(texture, false));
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

    if (!inserted) {
        glDeleteSamplers(1, &id);
    }

    return it->second;
}

// [Private Member Functions]

void OGLResourceCache::releaseTexture(OGLTexture& resource) {
    if (resource.id) {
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
