//
//  RenderGatherer.cc
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/RenderGatherer.h"

#include <variant>

#include "a3d/Color.h"
#include "a3d/mesh/AABB.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/mesh/MeshElement.h"
#include "a3d/physics/PhysicsWorld.h"
#include "a3d/profile/FrameStats.h"
#include "a3d/render/DebugLinesBuilder.h"
#include "a3d/render/GatherOutput.h"
#include "a3d/scene/Node.h"
#include "a3d/scene/Scene.h"
#include "a3d/util/Bitmask.h"
#include "a3d/visual/VisualWorld.h"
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

} // namespace

// [Internal Static Member Functions]

// "gather / collect / cull"
GatherOutput RenderGatherer::Gather(const Scene&               scene,
                                    const math::mat4&          view,
                                    const PhysicsWorld*        physicsWorld,
                                    const Scene::DebugOptions& debugOptions,
                                    FrameStats&                stats) {

    static const Material defaultMaterial = Material::DefaultMaterial();

    GatherOutput output {};
    output.renderItems.reserve(1024);
    output.environment.lightNodes.reserve(64);

    struct GatherEntry {
        Node*      node;
        math::mat4 parentWorld;
    };

    vector<GatherEntry> stack;
    stack.reserve(256);
    stack.push_back({scene.rootNode().get(), mat4(1.0)});

    const bool showMeshBounds = util::bitmask::contains(debugOptions, Scene::DebugOptions::ShowMeshBounds);
    const bool showMeshFrames = util::bitmask::contains(debugOptions, Scene::DebugOptions::ShowMeshFrames);
    auto       visibleMeshAABB = AABB::Invalid();

    const auto& visualWorld = *scene.visualWorld();
    output.backgroundContents = visualWorld.backgroundContents();

    if (const auto& background = visualWorld.background()) {
        if (const auto* skybox = std::get_if<VisualWorld::Skybox>(&*background)) {
            output.backgroundOrientation = skybox->orientation;
        }
    }

    output.ground = visualWorld.ground();

    output.environment.surface = visualWorld.surface();
    output.environment.fog = visualWorld.fog();
    output.environment.atmosphere = visualWorld.atmosphere();
    output.environment.defaultLightingEnabled = visualWorld.defaultLightingEnabled();

    output.scene = &scene; // TODO: maybe change to AABB directly?

    while (!stack.empty()) {
        auto [n, parentWorld] = stack.back();
        stack.pop_back();

        ++stats.nodes;

        if (n->hidden()) {
            continue;
        }

        const mat4 world = parentWorld * n->transform();
        const bool wireframe = util::bitmask::contains(debugOptions, Scene::DebugOptions::ShowMeshWireframes);
        const bool showHighlightBox =
            util::bitmask::contains(n->debugOptions(), Node::DebugOptions::ShowHighlightBox);
        const bool showHighlightTint =
            util::bitmask::contains(n->debugOptions(), Node::DebugOptions::ShowHighlightTint);

        if (auto* mesh = n->mesh().get()) {

            const auto& elements = mesh->elements();
            const auto  materials = mesh->materials();

            for (size_t e = 0; e < elements.size(); ++e) {
                auto* element = elements[e].get();

                const Material& material =
                    materials.empty() ? defaultMaterial : materials[e % materials.size()];

                RenderItem item;
                item.mesh = mesh;
                item.layout = element->vertexLayout();
                item.elementIndex = e;
                item.element = element;
                item.material = &material;
                item.model = world;
                item.aabb = element->worldAABB(world, false);
                item.renderOrder = n->renderOrder();
                item.transparent = (material.blendFunction() != Material::BlendFunction::Disabled);

                if (showHighlightTint) {
                    item.tint = HIGHLIGHT_TINT_COLOR;
                }

                // ! TEMPORARY !
                if (wireframe) {
                    item.style = RenderStyle::Wireframe; // TODO: test WireframeOverlay
                }
                else {
                    item.style = RenderStyle::Normal;
                }

                // depth: view-space Z of bounds center
                const vec3 center = (item.aabb.min + item.aabb.max) / 2.0f;
                const vec4 vpos = view * vec4(center, 1.0f);
                item.depth = vpos.z;

                output.renderItems.push_back(item);

                ++stats.elements;
                if (element->indexCount() > 0) {
                    stats.polygons += element->indexCount() / 3u;
                }
                else {
                    stats.polygons += element->vertexCount() / 3u;
                }
            }

            if (showMeshBounds) {

                const auto meshAABB = mesh->worldAABB(world, false);
                visibleMeshAABB |= meshAABB;

                if (!showHighlightBox) {
                    DebugLinesBuilder::AppendOBBFromLocalAABB(output.debugLines, mesh->localAABB(), world,
                                                              MESH_OBB_COLOR);
                }

                DebugLinesBuilder::AppendAABB(output.debugLines, meshAABB, MESH_AABB_COLOR);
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

                DebugLinesBuilder::AppendFrame(output.debugLines, world, frameSize);
            }

            if (showHighlightBox) {
                DebugLinesBuilder::AppendOBBFromLocalAABB(output.debugLines, mesh->localAABB(), world,
                                                          HIGHLIGHT_BOX_COLOR);
            }

            ++stats.meshes;
        }

        if (n->light()) {
            output.environment.lightNodes.push_back(n);
            ++stats.lights;
        }

        for (const auto& c : n->childrenView()) {
            stack.push_back({c.get(), world});
        }
    }

    if (physicsWorld) {
        physicsWorld->appendDebugLines(output.debugLines);
    }

    if (showMeshBounds && visibleMeshAABB.valid()) {
        // TODO: maybe give this its own debug option
        DebugLinesBuilder::AppendAABB(output.debugLines, visibleMeshAABB, SCENE_AABB_COLOR);
    }

    return output;
}

} // namespace a3d
