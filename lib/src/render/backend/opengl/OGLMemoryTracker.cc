//
//  OGLMemoryTracker.cc
//  avara3d
//
//  Created by Morgan Davis on 8/17/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLMemoryTracker.h"

#include <algorithm>
#include <functional>
#include <utility>

using namespace std;

namespace a3d {

// [Internal Lifecycle Functions]

OGLMemoryTracker::OGLMemoryTracker() noexcept(std::is_nothrow_default_constructible_v<decltype(_allocations)>):
    _allocations {},
    _stats {},
    _created {0},
    _released {0},
    _uploadedBytes {0} {}

// [Internal Member Functions]

void OGLMemoryTracker::beginFrame() {
    _created = 0;
    _released = 0;
    _uploadedBytes = 0;
}

void OGLMemoryTracker::recordCreation() {
    ++_created;
}

void OGLMemoryTracker::recordRelease() {
    ++_released;
}

void OGLMemoryTracker::recordUpload(uint64_t bytes) {
    _uploadedBytes += bytes;
}

void OGLMemoryTracker::collect(GPUResourceStats& stats) const {
    stats.created = _created;
    stats.released = _released;
    stats.uploadedBytes = _uploadedBytes;
    stats.memory = _stats;
}

void OGLMemoryTracker::setAllocation(AllocationKey key,
                                     Source        source,
                                     Category      category,
                                     uint64_t      bytes,
                                     string        label) {

    if (bytes == 0) {
        removeAllocation(key);
        return;
    }

    // a reused key may change both source and category.
    auto [it, inserted] = _allocations.try_emplace(key);
    auto& entry = it->second;
    if (!inserted) {
        usageBytes(entry) -= entry.bytes;
    }

    entry = {source, category, bytes, std::move(label)};
    usageBytes(entry) += bytes;
    _stats.peakTotalBytes = std::max(_stats.peakTotalBytes, _stats.totalBytes());
}

void OGLMemoryTracker::removeAllocation(AllocationKey key) {
    if (const auto it = _allocations.find(key); it != _allocations.end()) {
        usageBytes(it->second) -= it->second.bytes;
        _allocations.erase(it);
    }
}

void OGLMemoryTracker::clearSource(Source source) {

    for (auto it = _allocations.begin(); it != _allocations.end();) {
        if (it->second.source == source) {
            usageBytes(it->second) -= it->second.bytes;
            it = _allocations.erase(it);
        }
        else {
            ++it;
        }
    }
}

RenderMemoryStats OGLMemoryTracker::stats() const {
    return _stats;
}

// [Private Member Functions]

uint64_t& OGLMemoryTracker::usageBytes(const Entry& entry) {
    auto& usage = entry.source == Source::A3D ? _stats.engine : _stats.ui;
    switch (entry.category) {
        case Category::Texture:
            return usage.textureBytes;
        case Category::VertexBuffer:
            return usage.vertexBufferBytes;
        case Category::IndexBuffer:
            return usage.indexBufferBytes;
        case Category::UniformBuffer:
            return usage.uniformBufferBytes;
        case Category::RenderTarget:
            return usage.renderTargetBytes;
        case Category::Other:
            return usage.otherBytes;
    }
    return usage.otherBytes;
}

size_t OGLMemoryTracker::AllocationKeyHash::operator()(const AllocationKey& key) const noexcept {

    const size_t typeHash = static_cast<size_t>(key.type) * 0x9e3779b9u;
    const size_t idHash = hash<gl::uint_t> {}(key.id);
    return typeHash ^ idHash;
}

} // namespace a3d
