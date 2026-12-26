//
//  OGLMemoryTracker.h
//  avara3d
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLMEMORYTRACKER_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLMEMORYTRACKER_H

#include <cstdint>
#include <string>
#include <unordered_map>

#include "a3d/profile/FrameStats.h"
#include "a3d/render/backend/opengl/GLTypes.h"

namespace a3d {

class OGLMemoryTracker {

public:
    // [Internal Types]

    enum class ObjectNamespace : std::uint8_t {
        Buffer,
        Texture,
        Renderbuffer,
        Synthetic,
    };

    enum class Source : std::uint8_t {
        A3D,
        ImGui,
    };

    enum class Category : std::uint8_t {
        Texture,
        VertexBuffer,
        IndexBuffer,
        UniformBuffer,
        RenderTarget,
        Other,
    };

    struct AllocationKey {
        ObjectNamespace type {};
        gl::uint_t      id {};

        friend bool     operator==(const AllocationKey&, const AllocationKey&) = default;
    };

    // [Internal Member Functions]

    void              beginFrame();
    void              recordCreation();
    void              recordRelease();
    void              recordUpload(std::uint64_t bytes);
    void              collect(GPUResourceStats& stats) const;

    void              setAllocation(AllocationKey key,
                                    Source        source,
                                    Category      category,
                                    std::uint64_t bytes,
                                    std::string   label = {});

    void              removeAllocation(AllocationKey key);
    void              clearSource(Source source);

    RenderMemoryStats stats() const;

private:
    // [Private Types]

    struct AllocationKeyHash {
        std::size_t operator()(const AllocationKey& key) const noexcept;
    };

    struct Entry {
        Source        source {};
        Category      category {};
        std::uint64_t bytes {};
        std::string   label {};
    };

    // [Private Member Functions]

    std::uint64_t& usageBytes(const Entry& entry);

    // [Private Member Variables]

    std::unordered_map<AllocationKey, Entry, AllocationKeyHash> _allocations;
    RenderMemoryStats                                           _stats {};
    std::uint32_t                                               _created {0};
    std::uint32_t                                               _released {0};
    std::uint64_t                                               _uploadedBytes {0};
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLMEMORYTRACKER_H
