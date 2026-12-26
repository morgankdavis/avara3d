//
//  OGLResourceCache.h
//  avara3d
//
//  Created by Morgan Davis on 12/31/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOURCECACHE_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOURCECACHE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "a3d/Math.h"
#include "a3d/render/PipelineDesc.h"
#include "a3d/render/backend/opengl/GLTypes.h"
#include "a3d/visual/material/Material.h"
#include "a3d/visual/material/Sampler.h"
#include "a3d/visual/material/Texture.h"

namespace a3d {

class GLSLProgram;
class Mesh;
class MeshElement;
class OGLMemoryTracker;
class OGLResourceCache;
class TextureBinding;
struct GPUResourceStats;

// [Internal Types]

struct OGLMeshElement {
    gl::uint_t   vao             = 0;
    gl::uint_t   vbo             = 0;
    gl::uint_t   ebo             = 0;
    gl::enum_t   indexType       = gl::value::unsigned_int;
    uint32_t     indexCount      = 0;
    uint32_t     vertexCount     = 0;
    VertexLayout vertexLayoutKey = VertexLayout::None;
};

struct OGLMesh {
    // matches Mesh::elements() in order and stays fixed after upload
    std::vector<OGLMeshElement> elements;
};

struct OGLTexture {
    gl::uint_t id               = 0;
    bool       mipmapsGenerated = false;
};

struct OGLSampler {
    gl::uint_t id = 0;
};

struct OGLTextureBinding {
    gl::uint_t texture = 0;
    gl::uint_t sampler = 0;
};

// Resolved once per source material for the current submission.
struct OGLMaterial {
    enum class Contents : unsigned {
        None    = 0,
        Color   = 1,
        Texture = 2
    };

    struct Property {
        Contents          contents = Contents::None;
        math::vec4        color {0.0f}; // also the diffuse or specular texture factor
        OGLTextureBinding binding {};
        unsigned          uvChannel    = 0;
        bool              hasUVMapping = false;
        math::mat3        uvTransform {1.0f};
    };

    OGLMaterial(const Material& material, OGLResourceCache& cache);

    std::array<Property, Material::PROPERTY_COUNT> properties {};
    float                                          specularExponent        = 64.0f;
    bool                                           locksAmbientWithDiffuse = false;
    Material::AlphaMode                            alphaMode               = Material::AlphaMode::Opaque;
    float                                          alphaCutoff             = 0.0f;
};

struct OGLPipeline {
    OGLPipeline(const PipelineDesc& desc, GLSLProgram& program, bool polygonModeSupported);

    bool         supportsMapping(const OGLMaterial::Property& property) const;

    PipelineDesc desc;
    GLSLProgram& program;
    gl::enum_t   polygonMode = 0;
    bool         hasUV0      = false;
    bool         hasUV1      = false;
};

struct SamplerHash {
    std::size_t operator()(const Sampler& sampler) const noexcept;
};

class OGLResourceCache {

public:
    // [Internal Lifecycle Functions]

    explicit OGLResourceCache(OGLMemoryTracker& memoryTracker);

    OGLResourceCache(const OGLResourceCache&)            = delete;
    OGLResourceCache& operator=(const OGLResourceCache&) = delete;

    OGLResourceCache(OGLResourceCache&&)            = delete;
    OGLResourceCache& operator=(OGLResourceCache&&) = delete;

    ~OGLResourceCache();

    // [Internal Member Functions]

    void                  collect(GPUResourceStats& stats) const;
    void                  releaseExpiredResources();
    const OGLPipeline&    ensurePipeline(const PipelineDesc& desc,
                                         GLSLProgram&        program,
                                         bool                polygonModeSupported);
    const OGLMesh&        ensureMesh(const std::shared_ptr<Mesh>& mesh);
    OGLTextureBinding     resolveTextureBinding(const TextureBinding& binding);
    OGLTexture            ensureTexture(const Texture& texture, bool mipmapsRequired = false);
    const OGLSampler&     ensureSampler(const Sampler& sampler);

private:
    // [Private Types]

    struct CachedMesh {
        std::weak_ptr<Mesh> owner;
        OGLMesh             resource;
    };

    struct CachedTexture {
        std::weak_ptr<const void> image;
        OGLTexture                resource;
    };

    // [Private Member Functions]

    void releaseExpiredMeshes();
    void releaseExpiredTextures();
    void uploadMeshElement(const MeshElement& element, OGLMeshElement& resource);
    void releaseMesh(OGLMesh& resource);
    void destroyMeshElements(OGLMesh& resource);
    void releaseTexture(OGLTexture& resource);

    // [Private Member Variables]

    OGLMemoryTracker&                                               _memoryTracker;
    std::unordered_map<PipelineDesc, OGLPipeline, PipelineDescHash> _pipelineMap;
    std::unordered_map<const Mesh*, CachedMesh>                     _meshMap;
    std::unordered_map<const void*, CachedTexture>                  _textureMap;
    std::unordered_map<Sampler, OGLSampler, SamplerHash>            _samplerMap;
    std::uint32_t                                                  _elementCount {0};
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLRESOURCECACHE_H
