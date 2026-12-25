//
//  Panel.cc
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/Panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>

#include <imgui/imgui.h>

#include "a3d/Assert.h"
#include "a3d/Math.h"
#include "a3d/util/String.h"

using namespace std;

namespace a3d::ui {
namespace {

    // [Private Constants]

    constexpr float PANEL_FONT_SIZE {15.0f};
    constexpr float SHADOW_OFFSET {1.0f};
    constexpr float VALUE_GAP {12.0f};
    constexpr float SECTION_LINE_GAP {4.0f};
    constexpr float TOGGLE_BOX_SIZE {16.0f};
    constexpr float TOGGLE_LABEL_GAP {8.0f};
    constexpr float SLIDER_GRAB_WIDTH {8.0f};
    constexpr float SCROLLBAR_WIDTH {6.0f};
    constexpr float SCROLLBAR_GAP {6.0f};

    constexpr ImVec4 CONTROL_BACKGROUND_COLOR {0.03f, 0.03f, 0.03f, 0.34f};
    constexpr ImVec4 SLIDER_GRAB_COLOR {0.65f, 0.65f, 0.65f, 0.9f};

    constexpr int PANEL_STYLE_VAR_COUNT {11};
    constexpr int PANEL_STYLE_COLOR_COUNT {10};

    // [Private Non-Member Prototypes]

    float SnapPixel(float value);
    void DrawSectionArrow(const ImVec2& center, float radius, bool expanded, float shadowOffset);
    void DrawShadowedText(const ImVec2&      position,
                          const std::string& text,
                          float              shadowOffset,
                          float              wrapWidth = 0.0f);

    void DrawShadowedLine(const ImVec2& start,
                          const ImVec2& end,
                          ImU32         color,
                          float         thickness,
                          float         shadowOffset);

} // namespace

// [Public Lifecycle Functions]

Panel::Panel(string_view id, const Options& options):
    _windowName {},
    _scale {options.scale},
    _shadowOffset {},
    _scrollbarGap {},
    _interactive {options.interactive},
    _indentDepth {0},
    _rowItemsRemaining {0},
    _rowItemCount {0},
    _rowItemWidth {0.0f},
    _rowSpacing {0.0f},
    _segmentedRow {false},
    _visible {false},
    _hovered {false} {

    if (!ImGui::GetCurrentContext()) {
        throw logic_error("Cannot create a Panel without an active UI context.");
    }

    if (id.empty()) {
        throw invalid_argument("Panel id cannot be empty.");
    }

    if (!a3d::math::is_finite(_scale) || _scale <= 0.0f) {
        throw invalid_argument("Panel scale must be finite and greater than zero.");
    }

    const float width = scaled(options.width);
    const float margin = scaled(options.margin);

    if (!a3d::math::is_finite(width) || width <= 0.0f) {
        throw invalid_argument("Panel width must be finite and greater than zero.");
    }

    if (!a3d::math::is_finite(margin) || margin < 0.0f) {
        throw invalid_argument("Panel margin must be finite and non-negative.");
    }

    ImGuiIO& io = ImGui::GetIO();

    // ImGui keeps auto-sized windows at least four pixels tall.
    const float maxMargin = a3d::math::max(0.0f, (io.DisplaySize.y - 4.0f) * 0.5f);
    const float verticalMargin = a3d::math::min(margin, maxMargin);
    float heightLimit = io.DisplaySize.y - 2.0f * verticalMargin;
    if (options.maxHeight) {
        const float maxHeight = scaled(*options.maxHeight);
        if (!a3d::math::is_finite(maxHeight) || maxHeight <= 0.0f) {
            throw invalid_argument("Panel maximum height must be finite and greater than zero.");
        }
        heightLimit = a3d::math::min(heightLimit, maxHeight);
    }

    _windowName = "##a3d_panel_";
    _windowName.append(id.data(), id.size());

    ImFont* panelFont = io.FontDefault;

    if (!panelFont) {
        throw logic_error("Cannot create a Panel without the default A3D UI font.");
    }

    // Keep shadows distinct when text positions snap to whole pixels.
    _shadowOffset = a3d::math::max(1.0f, SnapPixel(scaled(SHADOW_OFFSET)));

    ImGui::PushFont(panelFont, scaled(PANEL_FONT_SIZE));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);

    // ImGui truncates cursor positions toward zero. Keep vertical advances integral
    // so rows above the viewport take up exactly the same space when scrolled.
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(scaled(6.0f), SnapPixel(scaled(2.0f))));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(scaled(8.0f), SnapPixel(scaled(1.0f))));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, scaled(1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, scaled(2.0f));

    const float scrollbarWidth = a3d::math::max(1.0f, SnapPixel(scaled(SCROLLBAR_WIDTH)));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, scrollbarWidth);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarPadding, SnapPixel(scaled(1.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, scaled(2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, scaled(16.0f));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.16f, 0.16f, 0.44f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.28f, 0.28f, 0.28f, 0.48f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.70f));
    ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, SLIDER_GRAB_COLOR);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.85f, 0.85f, 0.85f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

    const bool right = options.anchor == Anchor::TopRight || options.anchor == Anchor::BottomRight;
    const bool bottom = options.anchor == Anchor::BottomLeft || options.anchor == Anchor::BottomRight;

    // Let ImGui apply the pivot after computing the automatic panel height.
    const ImVec2 position {
        right ? io.DisplaySize.x - margin : margin,
        bottom ? io.DisplaySize.y - verticalMargin : verticalMargin,
    };
    const ImVec2 pivot {right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f};
    ImGui::SetNextWindowPos(position, ImGuiCond_Always, pivot);
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, heightLimit));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                             | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove
                             | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav
                             | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize
                             | ImGuiWindowFlags_NoFocusOnAppearing;

    if (!_interactive) {
        flags |= ImGuiWindowFlags_NoInputs;
        // Begin() handles the scrollbar itself, including any drag already in progress.
        ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
        ImGui::BeginDisabled();
    }

    _visible = ImGui::Begin(_windowName.c_str(), nullptr, flags);
    _hovered = _interactive && ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);

    if (ImGui::GetScrollMaxY() > 0.0f) {
        // ImGui already reserves the track. Round the combined width once so
        // the gap absorbs any fractional pixel at non-integer scales.
        const float reserved = SnapPixel(scaled(SCROLLBAR_WIDTH + SCROLLBAR_GAP));
        _scrollbarGap = a3d::math::max(0.0f, reserved - scrollbarWidth);
    }

    if (_scrollbarGap > 0.0f) {
        // Keep long labels and shadows out of the gap as well.
        const ImVec2 origin = ImGui::GetWindowPos();
        const ImVec2 limit {origin.x + availableWidth(), origin.y + ImGui::GetWindowHeight()};
        ImGui::PushClipRect(origin, limit, true);
    }

    if (!_interactive) {
        // Keep active clicks and drags from carrying over to read-only controls.
        ImGui::PushID("##read-only");
    }
}

Panel::~Panel() {

    A3D_ASSERT_MSG(_rowItemsRemaining == 0, "Panel destroyed with an incomplete row.");

    while (_indentDepth != 0) {
        popIndent();
    }

    if (!_interactive) {
        ImGui::PopID();
    }

    if (_scrollbarGap > 0.0f) {
        ImGui::PopClipRect();
    }

    ImGui::End();

    if (!_interactive) {
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
    }

    ImGui::PopStyleColor(PANEL_STYLE_COLOR_COUNT);
    ImGui::PopStyleVar(PANEL_STYLE_VAR_COUNT);
    ImGui::PopFont();
}

// [Public Member Functions]

bool Panel::section(string_view text, SectionConfig config, Padding padding) {
    return drawSection(text, {}, nullptr, config, padding);
}

bool Panel::section(string_view   text,
                    string_view   summary,
                    bool&         expanded,
                    SectionConfig config,
                    Padding       padding) {
    return drawSection(text, summary, &expanded, config, padding);
}

void Panel::text(string_view text, Padding padding) {

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return;
    }

    const string bodyText {text};
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const ImVec2 textSize = ImGui::CalcTextSize(bodyText.c_str(), nullptr, false, contentWidth);
    const float  textHeight = textSize.y > 0.0f ? textSize.y : ImGui::GetTextLineHeight();
    const float  height = padding.top + textHeight + padding.bottom;

    ImGui::Dummy(ImVec2(width, height));
    DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), SnapPixel(contentPosition.y)), bodyText,
                     _shadowOffset, contentWidth);

    endItem();
}

void Panel::value(string_view label, string_view value, Padding padding) {

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return;
    }

    const string labelText {label};
    const string valueText {value};

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const ImVec2 labelSize = ImGui::CalcTextSize(labelText.c_str());
    const ImVec2 valueSize = ImGui::CalcTextSize(valueText.c_str());
    const float  textHeight = a3d::math::max(labelSize.y, valueSize.y);
    const float  contentHeight = ImGui::GetTextLineHeight();
    const float  height = padding.top + contentHeight + padding.bottom;

    ImGui::Dummy(ImVec2(width, height));

    const float textY = SnapPixel(contentPosition.y + (contentHeight - textHeight) * 0.5f);

    DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), textY), labelText, _shadowOffset);

    float       valueX = contentPosition.x + contentWidth - valueSize.x;
    const float minimumValueX = contentPosition.x + labelSize.x + scaled(VALUE_GAP);

    if (valueX < minimumValueX) {
        valueX = minimumValueX;
    }

    DrawShadowedText(ImVec2(SnapPixel(valueX), textY), valueText, _shadowOffset);

    endItem();
}

void Panel::spacer(float height) {

    if (height < 0.0f) {
        throw invalid_argument("Panel spacer height must be non-negative.");
    }

    const float width = beginItem();

    if (_visible) {
        ImGui::Dummy(ImVec2(width, SnapPixel(scaled(height))));
    }

    endItem();
}

void Panel::indent(float width) {

    const float amount = scaled(width);
    if (width < 0.0f || !a3d::math::is_finite(amount)) {
        throw invalid_argument("Panel indent width must be finite and non-negative.");
    }

    if (_rowItemsRemaining != 0) {
        throw logic_error("Cannot indent before the current Panel row is complete.");
    }

    // Use ImGui's style stack to remember each width without allocating a
    // separate stack for every transient Panel. Leave at least one pixel.
    const float available = availableWidth() - 1.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, a3d::math::min(SnapPixel(amount), available));
    ImGui::Indent();
    ++_indentDepth;
}

void Panel::unindent() {

    if (_rowItemsRemaining != 0) {
        throw logic_error("Cannot unindent before the current Panel row is complete.");
    }

    if (_indentDepth == 0) {
        throw logic_error("Cannot unindent a Panel without a matching indent.");
    }

    popIndent();
}

void Panel::row(unsigned itemCount) {

    if (itemCount == 0) {
        throw invalid_argument("Panel row item count must be greater than zero.");
    }

    if (_rowItemsRemaining != 0) {
        throw logic_error("Cannot begin a Panel row before the previous row is complete.");
    }

    _rowItemsRemaining = itemCount;
    _rowItemCount = 0;
    _segmentedRow = false;

    if (!_visible) {
        _rowItemWidth = 0.0f;
        _rowSpacing = 0.0f;
        return;
    }

    _rowSpacing = ImGui::GetStyle().ItemSpacing.x;

    const float totalSpacing = _rowSpacing * static_cast<float>(itemCount - 1);

    _rowItemWidth = (availableWidth() - totalSpacing) / static_cast<float>(itemCount);

    if (_rowItemWidth < 1.0f) {
        _rowItemWidth = 1.0f;
    }
}

void Panel::segmentedRow(unsigned itemCount) {

    if (itemCount == 0) {
        throw invalid_argument("Panel segmented row item count must be greater than zero.");
    }

    if (_rowItemsRemaining != 0) {
        throw logic_error("Cannot begin a Panel segmented row before the previous row is complete.");
    }

    _rowItemsRemaining = itemCount;
    _rowItemCount = itemCount;
    _segmentedRow = true;

    if (!_visible) {
        _rowItemWidth = 0.0f;
        _rowSpacing = 0.0f;
        return;
    }

    _rowSpacing = 0.0f;

    _rowItemWidth = availableWidth() / static_cast<float>(itemCount);

    if (_rowItemWidth < 1.0f) {
        _rowItemWidth = 1.0f;
    }
}

bool Panel::button(string_view label, Padding padding) {

    return drawButton(label, false, padding);
}

bool Panel::option(string_view label, bool selected, Padding padding) {

    return drawButton(label, selected, padding);
}

bool Panel::subOption(string_view label, bool selected, Padding padding) {

    const auto framePadding = ImGui::GetStyle().FramePadding;

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(framePadding.x, 0.0f));

    if (!selected) {
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.24f, 0.24f, 0.47f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.34f, 0.34f, 0.34f, 0.49f));
    }

    const bool pressed = drawButton(label, selected, padding, -1.0f, -1.0f);

    if (!selected) {
        ImGui::PopStyleColor(2);
    }

    ImGui::PopStyleVar();

    return pressed;
}

bool Panel::slider(string_view label,
                   float&      value,
                   float       minimum,
                   float       maximum,
                   string_view formatString,
                   Padding     padding) {

    if (label.empty()) {
        throw invalid_argument("Panel slider label cannot be empty.");
    }

    if (minimum >= maximum) {
        throw invalid_argument("Panel slider range must be increasing.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const string labelText {label};
    const string formatText {formatString};

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const ImVec2 labelSize = ImGui::CalcTextSize(labelText.c_str());
    const float  contentHeight = ImGui::GetFrameHeight();
    const float  height = padding.top + contentHeight + padding.bottom;

    const float sliderX = contentPosition.x + labelSize.x + scaled(VALUE_GAP);
    const float sliderWidth = a3d::math::max(1.0f, contentPosition.x + contentWidth - sliderX);

    const float labelY = SnapPixel(contentPosition.y + (contentHeight - labelSize.y) * 0.5f);

    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(width, height));

    DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), labelY), labelText, _shadowOffset);

    ImGui::SetCursorScreenPos(ImVec2(sliderX, contentPosition.y));
    ImGui::SetNextItemWidth(sliderWidth);

    ImGui::PushID(labelText.c_str());

    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, scaled(SLIDER_GRAB_WIDTH));

    ImGui::PushStyleColor(ImGuiCol_FrameBg, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, CONTROL_BACKGROUND_COLOR);

    ImGui::PushStyleColor(ImGuiCol_SliderGrab, SLIDER_GRAB_COLOR);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    const bool changed = ImGui::SliderFloat("##slider", &value, minimum, maximum, formatText.c_str(),
                                            ImGuiSliderFlags_AlwaysClamp);

    const ImVec2 sliderMin = ImGui::GetItemRectMin();
    const ImVec2 sliderMax = ImGui::GetItemRectMax();

    char valueBuffer[64];
    std::snprintf(valueBuffer, sizeof(valueBuffer), formatText.c_str(), value);

    const ImVec2 valueSize = ImGui::CalcTextSize(valueBuffer);

    const ImVec2 valuePosition {
        SnapPixel(sliderMin.x + ((sliderMax.x - sliderMin.x) - valueSize.x) * 0.5f),
        SnapPixel(sliderMin.y + ((sliderMax.y - sliderMin.y) - valueSize.y) * 0.5f),
    };

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // Normal white value text.
    DrawShadowedText(valuePosition, valueBuffer, _shadowOffset);

#ifdef INVERT_SLIDER_TEXT
    constexpr float GRAB_PADDING = 2.0f;
    const float     sliderSize = (sliderMax.x - sliderMin.x) - GRAB_PADDING * 2.0f;
    const float     grabSize = a3d::math::min(ImGui::GetStyle().GrabMinSize, sliderSize);
    const float     usableSize = sliderSize - grabSize;
    const float     usableMin = sliderMin.x + GRAB_PADDING + grabSize * 0.5f;
    const float     usableMax = sliderMax.x - GRAB_PADDING - grabSize * 0.5f;
    const float     t = a3d::math::clamp_01((value - minimum) / (maximum - minimum));
    const float     grabPosition = usableMin + (usableMax - usableMin) * t;

    const ImVec2 grabMin {
        grabPosition - grabSize * 0.5f,
        sliderMin.y + GRAB_PADDING,
    };

    const ImVec2 grabMax {
        grabPosition + grabSize * 0.5f,
        sliderMax.y - GRAB_PADDING,
    };

    drawList->PushClipRect(grabMin, grabMax, true);

    drawList->AddText(valuePosition, IM_COL32(0, 0, 0, 255), valueBuffer);

    drawList->PopClipRect();
#endif

    ImGui::PopStyleColor();

    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar();
    ImGui::PopID();

    ImGui::EndGroup();

    endItem();

    return changed;
}

bool Panel::slider(string_view label,
                   int&        value,
                   int         minimum,
                   int         maximum,
                   string_view formatString,
                   Padding     padding) {

    if (label.empty()) {
        throw invalid_argument("Panel slider label cannot be empty.");
    }

    if (minimum >= maximum) {
        throw invalid_argument("Panel slider range must be increasing.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const string labelText {label};
    const string formatText {formatString};

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const ImVec2 labelSize = ImGui::CalcTextSize(labelText.c_str());
    const float  contentHeight = ImGui::GetFrameHeight();
    const float  height = padding.top + contentHeight + padding.bottom;

    const float sliderX = contentPosition.x + labelSize.x + scaled(VALUE_GAP);
    const float sliderWidth = a3d::math::max(1.0f, contentPosition.x + contentWidth - sliderX);

    const float labelY = SnapPixel(contentPosition.y + (contentHeight - labelSize.y) * 0.5f);

    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(width, height));

    DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), labelY), labelText, _shadowOffset);

    ImGui::SetCursorScreenPos(ImVec2(sliderX, contentPosition.y));
    ImGui::SetNextItemWidth(sliderWidth);

    ImGui::PushID(labelText.c_str());

    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, scaled(SLIDER_GRAB_WIDTH));

    ImGui::PushStyleColor(ImGuiCol_FrameBg, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, CONTROL_BACKGROUND_COLOR);

    ImGui::PushStyleColor(ImGuiCol_SliderGrab, SLIDER_GRAB_COLOR);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    const bool changed = ImGui::SliderInt("##slider", &value, minimum, maximum, formatText.c_str(),
                                          ImGuiSliderFlags_AlwaysClamp);

    const ImVec2 sliderMin = ImGui::GetItemRectMin();
    const ImVec2 sliderMax = ImGui::GetItemRectMax();

    char valueBuffer[64];
    std::snprintf(valueBuffer, sizeof(valueBuffer), formatText.c_str(), value);

    const ImVec2 valueSize = ImGui::CalcTextSize(valueBuffer);

    const ImVec2 valuePosition {
        SnapPixel(sliderMin.x + ((sliderMax.x - sliderMin.x) - valueSize.x) * 0.5f),
        SnapPixel(sliderMin.y + ((sliderMax.y - sliderMin.y) - valueSize.y) * 0.5f),
    };

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // Normal white value text.
    DrawShadowedText(valuePosition, valueBuffer, _shadowOffset);

#ifdef INVERT_SLIDER_TEXT
    constexpr float GRAB_PADDING = 2.0f;
    const float     sliderSize = (sliderMax.x - sliderMin.x) - GRAB_PADDING * 2.0f;
    const float     grabSize = a3d::math::min(ImGui::GetStyle().GrabMinSize, sliderSize);
    const float     usableSize = sliderSize - grabSize;
    const float     usableMin = sliderMin.x + GRAB_PADDING + grabSize * 0.5f;
    const float     usableMax = sliderMax.x - GRAB_PADDING - grabSize * 0.5f;
    const float     t =
        a3d::math::clamp_01(static_cast<float>(value - minimum) / static_cast<float>(maximum - minimum));
    const float grabPosition = usableMin + (usableMax - usableMin) * t;

    const ImVec2 grabMin {
        grabPosition - grabSize * 0.5f,
        sliderMin.y + GRAB_PADDING,
    };

    const ImVec2 grabMax {
        grabPosition + grabSize * 0.5f,
        sliderMax.y - GRAB_PADDING,
    };

    drawList->PushClipRect(grabMin, grabMax, true);

    drawList->AddText(valuePosition, IM_COL32(0, 0, 0, 255), valueBuffer);

    drawList->PopClipRect();
#endif

    ImGui::PopStyleColor();

    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar();
    ImGui::PopID();

    ImGui::EndGroup();

    endItem();

    return changed;
}

bool Panel::toggle(string_view label, bool& value, Padding padding) {

    if (label.empty()) {
        throw invalid_argument("Panel toggle label cannot be empty.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const string toggleLabel {label};
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const float contentHeight = ImGui::GetFrameHeight();
    const float height = padding.top + contentHeight + padding.bottom;

    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(width, height));
    ImGui::SetCursorScreenPos(contentPosition);

    ImGui::PushID(toggleLabel.c_str());
    const bool pressed = ImGui::InvisibleButton("##toggle", ImVec2(contentWidth, contentHeight));
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    ImGui::PopID();

    if (pressed) {
        value = !value;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    if (active) {
        drawList->AddRectFilled(contentPosition,
                                ImVec2(contentPosition.x + contentWidth, contentPosition.y + contentHeight),
                                IM_COL32(48, 48, 48, 112), scaled(2.0f));
    }
    else if (hovered) {
        drawList->AddRectFilled(contentPosition,
                                ImVec2(contentPosition.x + contentWidth, contentPosition.y + contentHeight),
                                IM_COL32(24, 24, 24, 88), scaled(2.0f));
    }

    const ImVec2 labelSize = ImGui::CalcTextSize(toggleLabel.c_str());
    const ImVec2 labelPosition {
        SnapPixel(contentPosition.x),
        SnapPixel(contentPosition.y + (contentHeight - labelSize.y) * 0.5f),
    };

    const float boxSize = a3d::math::min(scaled(TOGGLE_BOX_SIZE), contentHeight);

    const ImVec2 boxMin {
        contentPosition.x + contentWidth - boxSize,
        contentPosition.y + (contentHeight - boxSize) * 0.5f,
    };

    const ImVec2 boxMax {
        boxMin.x + boxSize,
        boxMin.y + boxSize,
    };

    const float labelClipMaximumX = a3d::math::max(contentPosition.x, boxMin.x - scaled(TOGGLE_LABEL_GAP));

    drawList->PushClipRect(contentPosition, ImVec2(labelClipMaximumX, contentPosition.y + contentHeight), true);
    DrawShadowedText(labelPosition, toggleLabel, _shadowOffset);
    drawList->PopClipRect();

    drawList->AddRect(ImVec2(boxMin.x + _shadowOffset, boxMin.y + _shadowOffset),
                      ImVec2(boxMax.x + _shadowOffset, boxMax.y + _shadowOffset), IM_COL32(0, 0, 0, 255),
                      scaled(2.0f), 0, scaled(1.0f));

    const ImU32 boxFill = active    ? IM_COL32(72, 72, 72, 120)
                          : hovered ? IM_COL32(48, 48, 48, 112)
                                    : ImGui::GetColorU32(CONTROL_BACKGROUND_COLOR);

    drawList->AddRectFilled(boxMin, boxMax, boxFill, scaled(2.0f));
    drawList->AddRect(boxMin, boxMax, IM_COL32(255, 255, 255, 224), scaled(2.0f), 0, scaled(1.0f));

    if (value) {
        const float pad = boxSize * 0.22f;

        const ImVec2 p1 {boxMin.x + pad, boxMin.y + boxSize * 0.54f};
        const ImVec2 p2 {boxMin.x + boxSize * 0.43f, boxMax.y - pad};
        const ImVec2 p3 {boxMax.x - pad, boxMin.y + pad};

        drawList->AddLine(ImVec2(p1.x + _shadowOffset, p1.y + _shadowOffset),
                          ImVec2(p2.x + _shadowOffset, p2.y + _shadowOffset), IM_COL32(0, 0, 0, 255),
                          scaled(3.0f));
        drawList->AddLine(ImVec2(p2.x + _shadowOffset, p2.y + _shadowOffset),
                          ImVec2(p3.x + _shadowOffset, p3.y + _shadowOffset), IM_COL32(0, 0, 0, 255),
                          scaled(3.0f));

        drawList->AddLine(p1, p2, IM_COL32(255, 255, 255, 255), scaled(2.0f));
        drawList->AddLine(p2, p3, IM_COL32(255, 255, 255, 255), scaled(2.0f));
    }

    ImGui::EndGroup();

    endItem();

    return pressed;
}

bool Panel::hovered() const {
    return _hovered;
}

// [Private Member Functions]

float Panel::scaled(float units) const {
    return units * _scale;
}

float Panel::availableWidth() const {
    return a3d::math::max(1.0f, ImGui::GetContentRegionAvail().x - _scrollbarGap);
}

void Panel::popIndent() {
    ImGui::Unindent();
    ImGui::PopStyleVar();
    --_indentDepth;
}

float Panel::beginItem(Padding& padding) const {
    padding = {SnapPixel(scaled(padding.top)), SnapPixel(scaled(padding.bottom)),
               scaled(padding.left), scaled(padding.right)};
    return beginItem();
}

float Panel::beginItem() const {

    if (!_visible) {
        return 0.0f;
    }

    if (_rowItemsRemaining != 0) {
        return _rowItemWidth;
    }

    return availableWidth();
}

void Panel::endItem() {

    if (_rowItemsRemaining == 0) {
        return;
    }

    --_rowItemsRemaining;

    if (_rowItemsRemaining != 0) {
        if (_visible) {
            ImGui::SameLine(0.0f, _rowSpacing);
        }

        return;
    }

    _rowItemCount = 0;
    _rowItemWidth = 0.0f;
    _rowSpacing = 0.0f;
    _segmentedRow = false;
}

bool Panel::drawSection(string_view   text,
                        string_view   summary,
                        bool*         expanded,
                        SectionConfig config,
                        Padding       padding) {

    if ((expanded || config.collapsible) && text.empty()) {
        throw invalid_argument("A collapsible Panel section requires a heading.");
    }

    if (!expanded && config.collapsible) {
        // Window storage is already local to this panel. Keep the key independent
        // of the summary, capitalization and the temporary read-only ID scope.
        const auto key = static_cast<ImGuiID>(hash<string_view> {}(text));
        expanded = ImGui::GetStateStorage()->GetBoolRef(key, config.initiallyExpanded);
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return !expanded || *expanded;
    }

    const string sectionText = config.uppercase ? util::string::Uppercase(text) : string {text};
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 origin {position.x + padding.left, position.y + padding.top};
    const ImVec2 textSize = ImGui::CalcTextSize(sectionText.c_str());
    const float  textHeight = a3d::math::max(textSize.y, ImGui::GetTextLineHeight());
    const float  lineSpace = config.line ? SnapPixel(scaled(SECTION_LINE_GAP + 1.0f)) : 0.0f;
    const float  height = padding.top + textHeight + lineSpace + padding.bottom;
    const ImVec2 limit {origin.x + contentWidth, origin.y + textHeight + lineSpace};

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    float       labelX = origin.x;

    if (expanded) {
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(width, height));
        ImGui::SetCursorScreenPos(origin);
        ImGui::PushID(text.data(), text.data() + text.size());
        const bool pressed = ImGui::InvisibleButton("##section", ImVec2(contentWidth, textHeight + lineSpace));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        ImGui::PopID();
        ImGui::EndGroup();

        if (pressed) {
            *expanded = !*expanded;
        }
        if (hovered || active) {
            const ImU32 fill = active ? IM_COL32(48, 48, 48, 224) : IM_COL32(24, 24, 24, 176);
            drawList->AddRectFilled(origin, limit, fill, scaled(2.0f));
        }

        const ImVec2 center {origin.x + scaled(4.0f), origin.y + textHeight * 0.5f};
        DrawSectionArrow(center, scaled(4.0f), *expanded, _shadowOffset);
        labelX += scaled(12.0f);
    }
    else {
        ImGui::Dummy(ImVec2(width, height));
    }

    const float textY = SnapPixel(origin.y + (textHeight - textSize.y) * 0.5f);
    float       labelRight = limit.x;
    if (!summary.empty() && (!expanded || !*expanded || config.showSummaryWhenExpanded)) {
        const string value {summary};
        const float  valueX = limit.x - ImGui::CalcTextSize(value.c_str()).x;
        if (valueX > labelX + scaled(VALUE_GAP)) {
            DrawShadowedText(ImVec2(SnapPixel(valueX), textY), value, _shadowOffset);
            labelRight = valueX - scaled(VALUE_GAP);
        }
    }

    const ImVec2 labelPosition {SnapPixel(labelX), textY};
    if (labelX + textSize.x <= labelRight) {
        DrawShadowedText(labelPosition, sectionText, _shadowOffset);
    }
    else if (labelX < labelRight) {
        drawList->PushClipRect(origin, ImVec2(labelRight, limit.y + _shadowOffset), true);
        DrawShadowedText(labelPosition, sectionText, _shadowOffset);
        drawList->PopClipRect();
    }

    if (config.line) {
        const float lineY = SnapPixel(origin.y + textHeight + scaled(SECTION_LINE_GAP));
        DrawShadowedLine(ImVec2(origin.x, lineY), ImVec2(limit.x, lineY), IM_COL32(255, 255, 255, 128),
                         scaled(1.0f), _shadowOffset);
    }

    endItem();
    return !expanded || *expanded;
}

bool Panel::drawButton(string_view label,
                       bool        selected,
                       Padding     padding,
                       float       heightAdjustment,
                       float       textYOffset) {

    if (label.empty()) {
        throw invalid_argument("Panel button label cannot be empty.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const string buttonLabel {label};
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const float    contentHeight = ImGui::GetFrameHeight() + SnapPixel(scaled(heightAdjustment));
    const float    height = padding.top + contentHeight + padding.bottom;
    const float    rounding = ImGui::GetStyle().FrameRounding;
    const float    borderSize = ImGui::GetStyle().FrameBorderSize;
    const ImU32    borderColor = ImGui::GetColorU32(ImGuiCol_Border);
    const bool     segmented = _segmentedRow;
    const unsigned segmentIndex = segmented ? _rowItemCount - _rowItemsRemaining : 0;

    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(width, height));
    ImGui::SetCursorScreenPos(contentPosition);

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    if (!segmented) {
        drawList->AddRect(ImVec2(contentPosition.x + _shadowOffset, contentPosition.y + _shadowOffset),
                          ImVec2(contentPosition.x + contentWidth + _shadowOffset,
                                 contentPosition.y + contentHeight + _shadowOffset),
                          IM_COL32(0, 0, 0, 255), rounding, 0, borderSize);
    }
    else if (segmentIndex == 0) {
        const float  groupWidth = contentWidth + static_cast<float>(_rowItemCount - 1) * _rowItemWidth;
        const ImVec2 groupMaximum {
            contentPosition.x + groupWidth,
            contentPosition.y + contentHeight,
        };

        drawList->AddRect(ImVec2(contentPosition.x + _shadowOffset, contentPosition.y + _shadowOffset),
                          ImVec2(groupMaximum.x + _shadowOffset, groupMaximum.y + _shadowOffset),
                          IM_COL32(0, 0, 0, 255), rounding, ImDrawFlags_RoundCornersAll, borderSize);
    }

    bool pressed;

    if (!segmented) {
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.24f, 0.24f, 0.47f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.32f, 0.32f, 0.32f, 0.49f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.40f, 0.40f, 0.40f, 0.50f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        }

        pressed = ImGui::Button(buttonLabel.c_str(), ImVec2(contentWidth, contentHeight));

        if (selected) {
            ImGui::PopStyleColor(4);
        }
    }
    else {
        ImGui::PushID(buttonLabel.c_str());
        pressed = ImGui::InvisibleButton("##segment", ImVec2(contentWidth, contentHeight));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        ImGui::PopID();

        const ImVec2 segmentMaximum {
            contentPosition.x + contentWidth,
            contentPosition.y + contentHeight,
        };

        ImDrawFlags cornerFlags = ImDrawFlags_RoundCornersNone;

        if (segmentIndex == 0) {
            cornerFlags |= ImDrawFlags_RoundCornersTopLeft | ImDrawFlags_RoundCornersBottomLeft;
        }
        if (_rowItemsRemaining == 1) {
            cornerFlags |= ImDrawFlags_RoundCornersTopRight | ImDrawFlags_RoundCornersBottomRight;
        }

        const ImGuiCol fillColorIndex = active    ? ImGuiCol_ButtonActive
                                        : hovered ? ImGuiCol_ButtonHovered
                                                  : ImGuiCol_Button;

        const ImU32 fillColor = selected ? ImGui::GetColorU32(SLIDER_GRAB_COLOR)
                                         : ImGui::GetColorU32(fillColorIndex);
        drawList->AddRectFilled(contentPosition, segmentMaximum, fillColor, rounding, cornerFlags);

        if (segmentIndex != 0 && borderSize > 0.0f) {
            drawList->AddLine(ImVec2(contentPosition.x, contentPosition.y + borderSize * 0.5f),
                              ImVec2(contentPosition.x, segmentMaximum.y - borderSize), borderColor,
                              borderSize);
        }

        const ImVec2 textSize = ImGui::CalcTextSize(buttonLabel.c_str());
        const ImVec2 textPosition {
            SnapPixel(contentPosition.x + (contentWidth - textSize.x) * 0.5f),
            SnapPixel(contentPosition.y + (contentHeight - textSize.y) * 0.5f + scaled(textYOffset)),
        };

        drawList->PushClipRect(contentPosition, segmentMaximum, true);
        if (selected) {
            DrawShadowedText(textPosition, buttonLabel, _shadowOffset);
        }
        else {
            drawList->AddText(textPosition, ImGui::GetColorU32(ImGuiCol_Text), buttonLabel.c_str());
        }
        drawList->PopClipRect();

        if (_rowItemsRemaining == 1 && borderSize > 0.0f) {
            const ImVec2 groupMinimum {
                contentPosition.x - static_cast<float>(segmentIndex) * _rowItemWidth,
                contentPosition.y,
            };

            drawList->AddRect(groupMinimum, segmentMaximum, borderColor, rounding, ImDrawFlags_RoundCornersAll,
                              borderSize);
        }
    }

    ImGui::EndGroup();

    endItem();

    return pressed;
}

namespace {

    // [Private Non-Member Functions]

    float SnapPixel(float value) {

        return a3d::math::floor(value + 0.5f);
    }

    void DrawSectionArrow(const ImVec2& center, float radius, bool expanded, float shadowOffset) {

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const auto  triangle = [&](float offset, ImU32 color) {
            const float x = SnapPixel(center.x) + offset;
            const float y = SnapPixel(center.y) + offset;
            const float half = radius * 0.75f;

            if (expanded) {
                drawList->AddTriangleFilled({x - radius, y - half}, {x + radius, y - half},
                                            {x, y + half}, color);
            }
            else {
                drawList->AddTriangleFilled({x - half, y - radius}, {x + half, y},
                                            {x - half, y + radius}, color);
            }
        };

        triangle(shadowOffset, IM_COL32(0, 0, 0, 255));
        triangle(0.0f, IM_COL32(255, 255, 255, 255));
    }

    void DrawShadowedText(const ImVec2& position, const string& text, float shadowOffset, float wrapWidth) {

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImFont*     font = ImGui::GetFont();
        const float fontSize = ImGui::GetFontSize();

        const char* textBegin = text.c_str();
        const char* textEnd = textBegin + text.size();

        drawList->AddText(font, fontSize, ImVec2(position.x + shadowOffset, position.y + shadowOffset),
                          IM_COL32(0, 0, 0, 255), textBegin, textEnd, wrapWidth);
        drawList->AddText(font, fontSize, position, IM_COL32(255, 255, 255, 255), textBegin, textEnd,
                          wrapWidth);
    }

    void DrawShadowedLine(const ImVec2& start,
                          const ImVec2& end,
                          ImU32         color,
                          float         thickness,
                          float         shadowOffset) {

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        drawList->AddLine(ImVec2(start.x + shadowOffset, start.y + shadowOffset),
                          ImVec2(end.x + shadowOffset, end.y + shadowOffset), IM_COL32(0, 0, 0, 255),
                          thickness);
        drawList->AddLine(start, end, color, thickness);
    }

} // namespace
} // namespace a3d::ui
