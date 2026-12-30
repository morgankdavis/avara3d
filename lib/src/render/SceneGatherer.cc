//
//  SceneGatherer.cc
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/SceneGatherer.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "a3d/Color.h"
#include "a3d/mesh/AABB.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/mesh/MeshElement.h"
#include "a3d/mesh/PrimitiveTopology.h"
#include "a3d/physics/PhysicsWorld.h"
#include "a3d/profile/FrameStats.h"
#include "a3d/render/LinesBuilder.h"
#include "a3d/render/SceneGlob.h"
#include "a3d/scene/Node.h"
#include "a3d/scene/Scene.h"
#include "a3d/util/Bitmask.h"
#include "a3d/visual/VisualWorld.h"
#include "a3d/visual/light/AmbientLight.h"
#include "a3d/visual/light/DirectionalLight.h"
#include "a3d/visual/light/PointLight.h"
#include "a3d/visual/light/SpotLight.h"
#include "a3d/visual/material/Material.h"

using namespace a3d::math;
using namespace std;

namespace a3d {
namespace {

    // [Private Constants]

    const Color     MESH_OBB_COLOR {0.5f, 0.5f, 0.5f, 1.0f};
    const Color     MESH_AABB_COLOR {1.0f, 0.0f, 0.0f, 1.0f};
    const Color     SCENE_AABB_COLOR {0.0f, 0.5f, 0.0f, 1.0f};
    const Color     HIGHLIGHT_BOX_COLOR {1.0f, 1.0f, 0.0f, 1.0f};
    const vec4      HIGHLIGHT_TINT_COLOR {1.0f, 1.0f, 0.0f, 0.5f};
    constexpr float MESH_DEBUG_FRAME_MARGIN = 0.1f;

    // [Private Types]

    struct MeshInfo {
        explicit MeshInfo(Mesh& mesh) {
            const auto& geometry = mesh.elements();
            elements = geometry.size();
            for (const auto& element : geometry) {
                if (element->topology() != PrimitiveTopology::Triangles) {
                    continue;
                }
                const auto indices = element->indexCount();
                triangles += (indices ? indices : element->vertexCount()) / 3u;
            }
        }

        uint64_t           elements {0};
        uint64_t           triangles {0};
        optional<uint32_t> visibleIndex {};
    };

    struct SceneInventory {
        SceneStats                           stats {};
        unordered_map<const Mesh*, MeshInfo> meshes;
        const Mesh*                          lastMesh {};
        MeshInfo*                            lastInfo {};
        vector<const Node*>                  pending;

        MeshInfo* collect(const Node& node) {
            ++stats.nodes;
            if (node.camera()) {
                ++stats.cameras;
            }
            if (const auto* light = node.light().get()) {
                ++stats.lights;
                if (dynamic_cast<const AmbientLight*>(light)) {
                    ++stats.ambientLights;
                }
                else if (dynamic_cast<const PointLight*>(light)) {
                    ++stats.pointLights;
                }
                else if (dynamic_cast<const SpotLight*>(light)) {
                    ++stats.spotLights;
                }
                else if (dynamic_cast<const DirectionalLight*>(light)) {
                    ++stats.directionalLights;
                }
            }

            const auto& mesh = node.mesh();
            if (!mesh) {
                return nullptr;
            }

            // reuse the geometry counts for every instance of this mesh
            if (mesh.get() != lastMesh) {
                const auto [it, inserted] = meshes.try_emplace(mesh.get(), *mesh); // HEAP ALLOCATION !
                lastMesh = mesh.get();
                lastInfo = &it->second;
                if (inserted) {
                    ++stats.uniqueMeshes;
                }
            }

            ++stats.meshInstances;
            stats.elements += lastInfo->elements;
            stats.triangles += lastInfo->triangles;
            return lastInfo;
        }

        void collectSubtree(const Node& root) {
            pending.push_back(&root);
            while (!pending.empty()) {
                const auto* node = pending.back();
                pending.pop_back();
                collect(*node);
                for (const auto& child : node->childrenView()) {
                    pending.push_back(child.get());
                }
            }
        }
    };

} // namespace

// [Internal Member Functions]

void SceneStats::collect(const Scene& scene) {
    SceneInventory inventory;
    inventory.collectSubtree(*scene.rootNode());
    *this = inventory.stats;
}

// [Internal Static Member Functions]

SceneGlob SceneGatherer::Gather(const Scene&               scene,
                                const math::mat4&          view,
                                const PhysicsWorld*        physicsWorld,
                                VisualWorld::DebugOptions  debugOptions,
                                SceneStats&                stats,
                                vector<shared_ptr<Mesh>>&& meshes) {

    static const Material defaultMaterial = Material::DefaultMaterial();

    SceneGlob sceneGlob {};
    sceneGlob.meshes = std::move(meshes);
    sceneGlob.items.reserve(1024);
    sceneGlob.lightNodes.reserve(64);

    SceneInventory inventory;
    inventory.meshes.reserve(sceneGlob.meshes.size());

    // assign indices only to visible meshes, even if a hidden instance was visited first
    uint32_t visibleMeshes = 0;
    const auto retainMesh = [&](const shared_ptr<Mesh>& mesh, MeshInfo& info) -> uint32_t {
        if (info.visibleIndex) {
            return *info.visibleIndex;
        }

        auto&      meshes = sceneGlob.meshes;
        const auto next = visibleMeshes++;
        info.visibleIndex = next;
        if (next == meshes.size()) {
            meshes.push_back(mesh);
        }
        else if (meshes[next] != mesh) {
            meshes[next] = mesh;
        }
        return next;
    };

    struct StackEntry {
        Node*      node;
        math::mat4 parentWorld;
    };

    vector<StackEntry> stack;
    stack.reserve(256);
    stack.push_back({scene.rootNode().get(), mat4(1.0)});

    using DebugOptions = VisualWorld::DebugOptions;
    const bool wireframe = util::bitmask::contains(debugOptions, DebugOptions::ShowMeshWireframes);
    const bool showMeshBounds = util::bitmask::contains(debugOptions, DebugOptions::ShowMeshBounds);
    const bool showMeshFrames = util::bitmask::contains(debugOptions, DebugOptions::ShowMeshFrames);
    auto       visibleMeshAABB = AABB::Invalid();

    const auto& visualWorld = *scene.visualWorld();
    sceneGlob.background.contents = visualWorld.backgroundContents();

    if (const auto& background = visualWorld.background()) {
        if (const auto* skybox = std::get_if<VisualWorld::Skybox>(&*background)) {
            sceneGlob.background.orientation = skybox->orientation;
        }
    }

    sceneGlob.surface = visualWorld.surface();
    sceneGlob.ground = visualWorld.ground();
    sceneGlob.fog = visualWorld.fog();
    sceneGlob.atmosphere = visualWorld.atmosphere();
    sceneGlob.defaultLightingEnabled = visualWorld.defaultLightingEnabled();

    while (!stack.empty()) {
        auto [n, parentWorld] = stack.back();
        stack.pop_back();

        if (n->hidden()) {
            inventory.collectSubtree(*n);
            continue;
        }

        auto*      meshInfo = inventory.collect(*n);
        const mat4 world = parentWorld * n->transform();
        const bool showHighlightBox =
            util::bitmask::contains(n->debugOptions(), Node::DebugOptions::ShowHighlightBox);
        const bool showHighlightTint =
            util::bitmask::contains(n->debugOptions(), Node::DebugOptions::ShowHighlightTint);

        if (meshInfo) {
            const auto& mesh = n->mesh();
            const auto& elements = mesh->elements();
            const auto  materials = mesh->materials();

            const auto meshIndex = elements.empty() ? 0u : retainMesh(mesh, *meshInfo);
            for (size_t e = 0; e < elements.size(); ++e) {
                auto* element = elements[e].get();

                const Material& material =
                    materials.empty() ? defaultMaterial : materials[e % materials.size()];

                SceneGlob::Item item;
                item.meshIndex = meshIndex;
                item.layout = element->vertexLayout();
                item.elementIndex = static_cast<uint32_t>(e);
                item.material = &material;
                item.model = world;
                item.aabb = element->worldAABB(world, false);
                item.renderOrder = n->renderOrder();

                if (showHighlightTint) {
                    item.tint = HIGHLIGHT_TINT_COLOR;
                }

                item.style = wireframe ? SceneGlob::Style::Wireframe : SceneGlob::Style::Normal;

                // depth: view-space Z of bounds center
                const vec3 center = (item.aabb.min + item.aabb.max) / 2.0f;
                const vec4 vpos = view * vec4(center, 1.0f);
                item.depth = vpos.z;

                sceneGlob.items.push_back(item);
            }

            if (showMeshBounds) {

                const auto meshAABB = mesh->worldAABB(world, false);
                visibleMeshAABB |= meshAABB;

                if (!showHighlightBox) {
                    LinesBuilder::AppendOBBFromLocalAABB(sceneGlob.lines, mesh->localAABB(), world,
                                                         MESH_OBB_COLOR);
                }

                LinesBuilder::AppendAABB(sceneGlob.lines, meshAABB, MESH_AABB_COLOR);
            }

            if (showMeshFrames) {

                const auto& aabb = mesh->localAABB();
                const vec3  extent = aabb.max - aabb.min;
                const vec3  margin = extent * MESH_DEBUG_FRAME_MARGIN;

                const vec3 frameSize {
                    math::max(0.0f, aabb.max.x) + margin.x,
                    math::max(0.0f, aabb.max.y) + margin.y,
                    math::max(0.0f, aabb.max.z) + margin.z,
                };

                LinesBuilder::AppendFrame(sceneGlob.lines, world, frameSize);
            }

            if (showHighlightBox) {
                LinesBuilder::AppendOBBFromLocalAABB(sceneGlob.lines, mesh->localAABB(), world,
                                                     HIGHLIGHT_BOX_COLOR);
            }
        }

        if (n->light()) {
            sceneGlob.lightNodes.push_back(n);
        }

        for (const auto& c : n->childrenView()) {
            stack.push_back({c.get(), world});
        }
    }

    // release unused owners, including when the entire scene is hidden
    sceneGlob.meshes.resize(visibleMeshes);
    stats = inventory.stats;

    if (physicsWorld) {
        physicsWorld->appendDebugLines(sceneGlob.lines, debugOptions);
    }

    if (showMeshBounds && visibleMeshAABB.valid()) {
        // TODO: maybe give this its own debug option
        LinesBuilder::AppendAABB(sceneGlob.lines, visibleMeshAABB, SCENE_AABB_COLOR);
    }

    return sceneGlob;
}

} // namespace a3d
