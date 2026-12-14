//
//  VertexLayoutDesc.cc
//  avara3d
//
//  Created by Morgan Davis on 1/4/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/mesh/VertexLayoutDesc.h"

#include <cstddef>

#include "a3d/mesh/VertexFormats.h"

namespace a3d {
namespace {

    constexpr VertexAttribDesc PNT_DESC[] =
        {{VertexSemantic::Position, 0, VertexAttribFormat::F32x3, offsetof(VertexPNT, position)},
         {VertexSemantic::Normal, 1, VertexAttribFormat::F32x3, offsetof(VertexPNT, normal)},
         {VertexSemantic::TexCoord0, 2, VertexAttribFormat::F32x2, offsetof(VertexPNT, texCoord)}};

    constexpr VertexAttribDesc PNT2_DESC[] = {
        {VertexSemantic::Position, 0, VertexAttribFormat::F32x3, offsetof(VertexPNT2, position)},
        {VertexSemantic::Normal, 1, VertexAttribFormat::F32x3, offsetof(VertexPNT2, normal)},
        {VertexSemantic::TexCoord0, 2, VertexAttribFormat::F32x2, offsetof(VertexPNT2, texCoord0)},
        {VertexSemantic::TexCoord1, 3, VertexAttribFormat::F32x2, offsetof(VertexPNT2, texCoord1)},
    };

    constexpr VertexAttribDesc PC_DESC[] = {{VertexSemantic::Position, 0, VertexAttribFormat::F32x3,
                                             offsetof(VertexPC, position)},
                                            {VertexSemantic::Color0, 1, VertexAttribFormat::F32x3,
                                             offsetof(VertexPC, color)}};

} // namespace

const VertexLayoutDesc& GetVertexLayoutDesc(VertexLayout layout) {
    static constexpr VertexLayoutDesc PNT {sizeof(VertexPNT), PNT_DESC};
    static constexpr VertexLayoutDesc PNT2 {sizeof(VertexPNT2), PNT2_DESC};
    static constexpr VertexLayoutDesc PC {sizeof(VertexPC), PC_DESC};
    static constexpr VertexLayoutDesc NONE {0, {}};

    switch (layout) {
        case VertexLayout::PNT:
            return PNT;
        case VertexLayout::PNT2:
            return PNT2;
        case VertexLayout::PC:
            return PC;
        default:
            return NONE;
    }
}

} // namespace a3d
