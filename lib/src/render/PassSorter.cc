//
//  PassSorter.cc
//  avara3d
//
//  Created by Morgan Davis on 1/4/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/PassSorter.h"

#include <algorithm>
#include <compare>

#include "a3d/render/PipelineDesc.h"

using namespace std;

namespace a3d {
namespace {

    // [Private Non-Member Prototypes]

    uint32_t PtrHash32(const void* p);
    uint16_t PtrHash16(const void* p);
    uint32_t PackPipelineState(const PipelineDesc& desc);
    void     SortBatchedItems(vector<PassAssembly::Item>& items);
    void     SortTransparentItems(vector<PassAssembly::Item>& items);

} // namespace

// [Internal Static Member Functions]

uint64_t PassSorter::MakeBatchKey(const PassAssembly::Item& item) {

    uint64_t batchKey = uint64_t {PackPipelineState(item.desc)} << 32;
    batchKey |= uint64_t {PtrHash16(item.material)} << 16;
    // the low 16 bits group geometry. collisions only affect batching
    batchKey |= static_cast<uint16_t>(item.meshIndex * 31u + item.elementIndex);

    return batchKey;
}

void PassSorter::SortItems(PassAssembly& assembly) {

    SortBatchedItems(assembly.opaquePassItems);
    SortBatchedItems(assembly.maskPassItems);
    SortTransparentItems(assembly.transparentPassItems);
    SortBatchedItems(assembly.wireframePassItems);
}

namespace {

    // [Private Non-Member Functions]

    uint32_t PtrHash32(const void* p) {
        uintptr_t v = reinterpret_cast<uintptr_t>(p) >> 4; // drop alignment bits

        uint32_t lo = static_cast<uint32_t>(v);
        uint32_t hi = 0;

        if constexpr (sizeof(uintptr_t) > 4) {
            hi = static_cast<uint32_t>(v >> 32);
        }

        uint32_t h = lo ^ hi;
        h ^= (h >> 16);
        return h;
    }

    uint16_t PtrHash16(const void* p) {
        uint32_t h = PtrHash32(p);
        return (uint16_t) (h ^ (h >> 16));
    }

    uint32_t PackPipelineState(const PipelineDesc& desc) {

        // higher bits take precedence. group program and vertex layout before
        // blend, depth and raster state. the list already determines passKind.
        // this is a sorting hint. the pipeline cache uses a full desc hash.
        uint32_t key = static_cast<uint32_t>(desc.shaderKind) << 24;
        key |= (static_cast<uint32_t>(desc.vertexLayoutKey) & 0xffu) << 16;
        key |= (static_cast<uint32_t>(desc.blendFunction) & 0xfu) << 12;
        key |= static_cast<uint32_t>(desc.depthTest) << 11;
        key |= (static_cast<uint32_t>(desc.depthFunc) & 0xfu) << 7;
        key |= static_cast<uint32_t>(desc.depthWrite) << 6;
        key |= static_cast<uint32_t>(desc.doubleSided) << 5;
        key |= (static_cast<uint32_t>(desc.fillMode) & 0xfu) << 1;
        key |= static_cast<uint32_t>(desc.polygonOffset);
        return key;
    }

    void SortBatchedItems(vector<PassAssembly::Item>& items) {

        for (auto& item : items) {
            item.batchKey = PassSorter::MakeBatchKey(item);
        }

        std::sort(items.begin(), items.end(), [](const PassAssembly::Item& a, const PassAssembly::Item& b) {
            if (a.renderOrder != b.renderOrder) {
                return a.renderOrder < b.renderOrder;
            }
            if (a.batchKey != b.batchKey) {
                return a.batchKey < b.batchKey;
            }
            return a.sequence < b.sequence;
        });
    }

    void SortTransparentItems(vector<PassAssembly::Item>& items) {

        std::sort(items.begin(), items.end(), [](const PassAssembly::Item& a, const PassAssembly::Item& b) {
            if (a.renderOrder != b.renderOrder) {
                return a.renderOrder < b.renderOrder;
            }

            // farther centers have more negative view-space Z. keep a strict
            // weak ordering even if a transform produced a NaN.
            if (const auto order = std::weak_order(a.depth, b.depth); order != 0) {
                return order < 0;
            }
            return a.sequence < b.sequence;
        });
    }

} // namespace
} // namespace a3d
