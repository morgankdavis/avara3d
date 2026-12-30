//
//  OGLStatsPanel.cc
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLStatsPanel.h"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include <imgui/imgui.h>

#include "a3d/Buffer.h"
#include "a3d/BuildInfo.h"
#include "a3d/Font.h"
#include "a3d/Math.h"
#include "a3d/render/backend/opengl/ImguiContext.h"
#include "a3d/ui/Panel.h"
#include "a3d/ui/StatsPanelData.h"
#include "a3d/util/Filesystem.h"
#include "a3d/util/String.h"
#include "a3d/visual/VisualWorld.h"

using namespace std;

namespace a3d {
namespace {

    // [Private Constants]

    constexpr float STATS_WIDTH {200.0f};
    constexpr float STATS_INSET {12.0f};
    constexpr float STATS_TOP_MARGIN {4.0f};
    constexpr float STATS_HEADER_GAP {8.0f};
    constexpr float STATS_TITLE_FONT_SIZE {21.0f};
    constexpr float STATS_BODY_FONT_SIZE {15.0f};
    const string    STATS_TITLE_FONT {"Neuropol Nova Xp.ttf"};

    // [Private Non-Member Functions]

    void DrawHeader(ImFont& titleFont, ImFont& bodyFont, bool active, float scale) {

        static const auto build = [] {
            const auto& info = BuildInfo::Info();
            const auto  version = info.version();
            return std::format("v{}.{}.{} build {}\n{}", version.major, version.minor, version.patch,
                               info.number(), util::string::Lowercase(BuildInfo::TypeString(info.type())));
        }();

        // reserve space inside the panel so both fonts share its position and clip rectangle
        const auto line = [active, scale](ImFont& font, float size, const char* text) {
            ImGui::PushFont(&font, size * scale);
            const auto pos = ImGui::GetCursorScreenPos();
            ImGui::Dummy({1.0f, ImGui::CalcTextSize(text).y});
            auto* list = ImGui::GetWindowDrawList();
            if (active) {
                const float shadow = math::max(1.0f, math::round(scale));
                list->AddText({pos.x + shadow, pos.y + shadow}, IM_COL32(0, 0, 0, 255), text);
            }
            list->AddText(pos, IM_COL32(255, 255, 255, active ? 255 : 89), text);
            ImGui::PopFont();
        };

        line(titleFont, STATS_TITLE_FONT_SIZE, "avara3d");
        line(bodyFont, STATS_BODY_FONT_SIZE, build.c_str());
    }

} // namespace

// [Internal Lifecycle Functions]

OGLStatsPanel::OGLStatsPanel():
    _titleImFont {nullptr},
    _bodyImFont {nullptr} {}

OGLStatsPanel::~OGLStatsPanel() = default;

// [Internal Member Functions]

void OGLStatsPanel::initialize(ImguiContext& context) {

    _bodyImFont = context.defaultFont();

    if (!_bodyImFont) {
        throw runtime_error("ImguiContext has no default UI font.");
    }

    auto panelTitleFont = util::fs::FontAt(STATS_TITLE_FONT);

    if (panelTitleFont && panelTitleFont->buffer() && panelTitleFont->buffer()->size()) {
        _titleImFont = context.addFont(std::move(*panelTitleFont));
    }
    else {
        throw runtime_error(std::format("Unable to load font: {}", STATS_TITLE_FONT));
    }
}

void OGLStatsPanel::draw() {

    auto&       data = ui::StatsPanelData::Current();
    const auto& world = data.world();
    const bool  visible = world.statsPanelVisible();
    const float scale = world.statsPanelConfig().scale;

    // Panel applies scale to its width and padding. Convert measured screen positions back to panel units.
    const auto  viewport = ImGui::GetIO().DisplaySize;
    const float width = math::clamp(viewport.x / scale - 2.0f * STATS_INSET, 1.0f, STATS_WIDTH);
    float       bodyTop = 0.0f;
    {
        ui::Panel header("a3d.stats.header", {.width = width,
                                              .padding = {.top = STATS_TOP_MARGIN, .left = STATS_INSET},
                                              .anchor = ui::Panel::Anchor::TopLeft,
                                              .scale = scale,
                                              .interactive = false});
        DrawHeader(*_titleImFont, *_bodyImFont, visible, scale);
        bodyTop = ImGui::GetItemRectMax().y / scale + STATS_HEADER_GAP;
    }

    if (!visible || bodyTop + STATS_INSET >= viewport.y / scale) {
        return;
    }

    ui::Panel panel("a3d.stats", {.width = width,
                                  .padding = {.top = bodyTop, .bottom = STATS_INSET, .left = STATS_INSET},
                                  .anchor = ui::Panel::Anchor::TopLeft,
                                  .scale = scale});
    data.drawContents(panel);
}

} // namespace a3d
