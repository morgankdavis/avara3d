//
//  PassAssembler.cc
//  avara3d
//
//  Created by Morgan Davis on 12/28/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/PassAssembler.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "a3d/render/PassAssembly.h"
#include "a3d/render/PipelineDescBuilder.h"
#include "a3d/render/ScenePacket.h"

using namespace std;

namespace a3d {

// [Internal Static Member Functions]

PassAssembly PassAssembler::Assemble(ScenePacket& scenePacket) {
    using Style = ScenePacket::Style;

    PassAssembly assembly {};

    assembly.environment.surface = std::move(scenePacket.surface);
    assembly.environment.fog = std::move(scenePacket.fog);
    assembly.environment.atmosphere = std::move(scenePacket.atmosphere);
    assembly.environment.lightNodes = std::move(scenePacket.lightNodes);
    assembly.environment.defaultLightingEnabled = scenePacket.defaultLightingEnabled;

    assembly.backgroundPass.desc = PipelineDescBuilder::MakeBackgroundDesc();
    assembly.backgroundPass.contents = std::move(scenePacket.background.contents);
    assembly.backgroundPass.orientation = scenePacket.background.orientation;

    if (scenePacket.ground) {
        assembly.groundPass.desc = PipelineDescBuilder::MakeGroundDesc();
        assembly.groundPass.ground = std::move(scenePacket.ground);
    }

    // most scenes are predominantly opaque. Let the other lists grow on demand.
    assembly.opaquePassItems.reserve(scenePacket.items.size());

    for (const auto& source : scenePacket.items) {
        const auto emitItem = [&](vector<PassAssembly::Item>& items, const PipelineDesc& desc) {
            const auto sequence = static_cast<uint32_t>(items.size());
            auto&      item = items.emplace_back();
            item.desc = desc;
            item.elementIndex = source.elementIndex;
            item.element = source.element;
            item.material = source.material;
            item.tint = source.tint;
            item.model = source.model;
            item.depth = source.depth;
            item.renderOrder = source.renderOrder;
            item.sequence = sequence;
        };

        if (source.style == Style::Normal || source.style == Style::WireframeOverlay) {
            const auto& material = *source.material;
            switch (material.alphaMode()) {
                case Material::AlphaMode::Opaque:
                    emitItem(assembly.opaquePassItems,
                             PipelineDescBuilder::MakeOpaqueDesc(material, source.layout));
                    break;
                case Material::AlphaMode::Mask:
                    emitItem(assembly.maskPassItems,
                             PipelineDescBuilder::MakeMaskDesc(material, source.layout));
                    break;
                case Material::AlphaMode::Blend:
                    emitItem(assembly.transparentPassItems,
                             PipelineDescBuilder::MakeTransparentDesc(material, source.layout));
                    break;
            }
        }

        if (source.style == Style::Wireframe || source.style == Style::WireframeOverlay) {
            emitItem(assembly.wireframePassItems, PipelineDescBuilder::MakeWireframeDesc(source.layout));
        }
    }

    assembly.linesPass.lines = std::move(scenePacket.lines);
    if (!assembly.linesPass.lines.empty()) {
        assembly.linesPass.desc = PipelineDescBuilder::MakeLinesDesc();
    }

    return assembly;
}

} // namespace a3d
