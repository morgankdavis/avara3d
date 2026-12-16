//
//  DrawPacketizer.cc
//  avara3d
//
//  Created by Morgan Davis on 12/28/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/DrawPacketizer.h"

#include <utility>

#include "a3d/mesh/Line.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/render/DrawPacket.h"
#include "a3d/render/GatherOutput.h"
#include "a3d/render/PacketSorter.h"
#include "a3d/render/PipelineDesc.h"
#include "a3d/render/PipelineDescBuilder.h"
#include "a3d/scene/Scene.h"
#include "a3d/visual/material/Material.h"

using namespace a3d::math;
using namespace std;

namespace a3d {

// [Internal Static Member Functions]

DrawPacket DrawPacketizer::Packetize(GatherOutput& gatherOutput) {

    DrawPacket packet {};

    // most scenes are predominantly opaque. let the other lists grow on demand.
    packet.opaquePassItems.reserve(gatherOutput.renderItems.size());

    packet.backgroundPass.pipelineId = INVALID_PIPELINE_ID;
    packet.backgroundPass.desc = PipelineDescBuilder::MakeBackgroundDesc();
    packet.backgroundPass.contents = std::move(gatherOutput.backgroundContents);
    packet.backgroundPass.orientation = gatherOutput.backgroundOrientation;

    if (gatherOutput.ground) {
        packet.groundPass.desc = PipelineDescBuilder::MakeGroundDesc();
        packet.groundPass.ground = std::move(gatherOutput.ground);
    }

    for (const RenderItem& ri : gatherOutput.renderItems) {

        const auto emitItem = [&](vector<DrawItem>& items, const PipelineDesc& desc) {
            const auto sequence = static_cast<uint32_t>(items.size());
            auto&      di = items.emplace_back();
            di.desc = desc;
            di.elementIndex = ri.elementIndex;
            di.element = ri.element;
            di.material = ri.material;
            di.tint = ri.tint;
            di.model = ri.model;
            di.depth = ri.depth;
            di.renderOrder = ri.renderOrder;
            di.sequence = sequence;
        };

        if (ri.style == RenderStyle::Normal || ri.style == RenderStyle::WireframeOverlay) {
            const auto& material = *ri.material;
            switch (material.alphaMode()) {
                case Material::AlphaMode::Opaque:
                    emitItem(packet.opaquePassItems, PipelineDescBuilder::MakeOpaqueDesc(material, ri.layout));
                    break;
                case Material::AlphaMode::Mask:
                    emitItem(packet.maskPassItems, PipelineDescBuilder::MakeMaskDesc(material, ri.layout));
                    break;
                case Material::AlphaMode::Blend:
                    emitItem(packet.transparentPassItems,
                             PipelineDescBuilder::MakeTransparentDesc(material, ri.layout));
                    break;
            }
        }

        if (ri.style == RenderStyle::Wireframe || ri.style == RenderStyle::WireframeOverlay) {
            emitItem(packet.wireframePassItems, PipelineDescBuilder::MakeWireframeDesc(ri.layout));
        }
    }

    packet.environment = std::move(gatherOutput.environment);

    packet.linesPass.model = mat4(1.0f);
    packet.linesPass.lines = std::move(gatherOutput.debugLines);

    if (!packet.linesPass.lines.empty()) {
        packet.linesPass.desc = PipelineDescBuilder::MakeLinesDesc();
        packet.linesPass.pipelineId = INVALID_PIPELINE_ID;
    }

    PacketSorter::SortPacket(packet); // ohhh yeaahhhhhh

    return packet;
}

} // namespace a3d
