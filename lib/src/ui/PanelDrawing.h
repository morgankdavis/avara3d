//
//  PanelDrawing.h
//  avara3d
//
//  Created by Morgan Davis on 12/26/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_SRC_UI_PANELDRAWING_H
#define AVARA3D_SRC_UI_PANELDRAWING_H

#include <string_view>

#include "a3d/Math.h"

struct ImVec2;

namespace a3d::ui::panel {

constexpr float VALUE_GAP {12.0f};

inline float SnapPixel(float value) {
    return a3d::math::floor(value + 0.5f);
}

void DrawLabelValue(const ImVec2&    origin,
                    const ImVec2&    limit,
                    std::string_view label,
                    std::string_view value,
                    float            gap,
                    float            shadowOffset);

} // namespace a3d::ui::panel

#endif // AVARA3D_SRC_UI_PANELDRAWING_H
