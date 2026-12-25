//
//  Panel.cc
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/Panel.h"

#include <cstdio>
#include <functional>
#include <limits>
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
    constexpr float TOGGLE_BOX_SIZE {16.0f};
    constexpr float TOGGLE_LABEL_GAP {8.0f};
    constexpr float SLIDER_MIN_WIDTH {48.0f};
    constexpr float SLIDER_GRAB_WIDTH {8.0f};
    constexpr float SCROLLBAR_WIDTH {6.0f};
    constexpr float SCROLLBAR_GAP {6.0f};

    constexpr ImVec4 CONTROL_BACKGROUND_COLOR {0.03f, 0.03f, 0.03f, 0.34f};
    constexpr ImVec4 SLIDER_GRAB_COLOR {0.65f, 0.65f, 0.65f, 0.9f};

    constexpr int PANEL_STYLE_VAR_COUNT {11};
    constexpr int PANEL_STYLE_COLOR_COUNT {10};

    // [Private Non-Member Prototypes]

    float SnapPixel(float value);
    void DrawLabelValue(const ImVec2&    origin,
                        const ImVec2&    limit,
                        std::string_view label,
                        std::string_view value,
                        float            gap,
                        float            shadowOffset);
    void DrawPlotSamples(std::span<const float>   samples,
                         const Panel::PlotConfig& config,
                         const ImVec2&            origin,
                         const ImVec2&            limit,
                         float                    thickness,
                         float                    shadowOffset);
    void DrawSectionArrow(const ImVec2& center, float radius, bool expanded, float shadowOffset);
    void DrawShadowedText(const ImVec2&    position,
                          std::string_view text,
                          float            shadowOffset,
                          float            wrapWidth = 0.0f,
                          const ImVec4*    clip = nullptr);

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
    if (!a3d::math::is_finite(width) || width <= 0.0f) {
        throw invalid_argument("Panel width must be finite and greater than zero.");
    }

    const auto inset = [this](float units) {
        const float value = scaled(units);
        if (!a3d::math::is_finite(value) || units < 0.0f) {
            throw invalid_argument("Panel padding must be finite and non-negative.");
        }
        return SnapPixel(value);
    };

    const Padding padding {
        inset(options.padding.top), inset(options.padding.bottom),
        inset(options.padding.left), inset(options.padding.right),
    };

    ImGuiIO& io = ImGui::GetIO();

    // Keep the anchored edge on screen even when the vertical insets cannot both fit.
    constexpr float MIN_HEIGHT {4.0f}; // ImGui's minimum for auto-sized windows.
    const float viewportHeight = a3d::math::max(MIN_HEIGHT, io.DisplaySize.y);
    const float topInset = a3d::math::min(padding.top, viewportHeight - MIN_HEIGHT);
    const float bottomInset = a3d::math::min(padding.bottom, viewportHeight - MIN_HEIGHT);
    float heightLimit = a3d::math::max(MIN_HEIGHT, viewportHeight - topInset - bottomInset);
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
        right ? io.DisplaySize.x - padding.right : padding.left,
        bottom ? viewportHeight - bottomInset : topInset,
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

    // ImGui otherwise subtracts its own safe area from the auto-fit height.
    // Use only the requested viewport padding for this panel.
    auto& safeArea = ImGui::GetStyle().DisplaySafeAreaPadding;
    const float savedY = safeArea.y;
    safeArea.y = 0.0f;
    _visible = ImGui::Begin(_windowName.c_str(), nullptr, flags);
    safeArea.y = savedY;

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

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const float textHeight = text.empty()
        ? ImGui::GetTextLineHeight()
        : ImGui::CalcTextSize(text.data(), text.data() + text.size(), false, contentWidth).y;
    const float height = padding.top + textHeight + padding.bottom;

    ImGui::Dummy(ImVec2(width, height));
    DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), SnapPixel(contentPosition.y)), text,
                     _shadowOffset, contentWidth);

    endItem();
}

void Panel::value(string_view label, string_view value, Padding padding) {

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  height = ImGui::GetTextLineHeight();
    ImGui::Dummy(ImVec2(width, padding.top + height + padding.bottom));

    if (ImGui::IsItemVisible()) {
        // Descenders and their shadows can extend below the font's nominal height.
        const ImVec2 origin {position.x + padding.left, position.y + padding.top};
        const float  bottom = origin.y + height + ImGui::GetStyle().ItemSpacing.y + _shadowOffset;
        const ImVec2 limit {position.x + width - padding.right, bottom};
        DrawLabelValue(origin, limit, label, value, scaled(VALUE_GAP), _shadowOffset);
    }

    endItem();
}

void Panel::plot(span<const float> samples, PlotConfig config, Padding padding) {

    const float height = scaled(config.height);
    if (!a3d::math::is_finite(height) || height <= 0.0f) {
        throw invalid_argument("Panel plot height must be finite and greater than zero.");
    }
    if ((config.minimum && !a3d::math::is_finite(*config.minimum))
        || (config.maximum && !a3d::math::is_finite(*config.maximum))
        || (config.minimum && config.maximum && *config.minimum >= *config.maximum)) {
        throw invalid_argument("Panel plot bounds must be finite and increasing.");
    }
    if (!config.markers.empty() && config.markers.size() != samples.size()) {
        throw invalid_argument("Panel plot markers must match the sample count.");
    }

    const float width = beginItem(padding);
    if (!_visible) {
        endItem();
        return;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const bool hasCaption = !config.label.empty() || !config.value.empty();
    const float captionHeight = hasCaption ? SnapPixel(ImGui::GetTextLineHeight() + scaled(3.0f)) : 0.0f;
    const float plotHeight = a3d::math::max(1.0f, SnapPixel(height));
    ImGui::Dummy(ImVec2(width, padding.top + captionHeight + plotHeight + padding.bottom));
    if (!ImGui::IsItemVisible()) {
        endItem();
        return;
    }

    const float textY = position.y + padding.top;
    const ImVec2 origin {position.x + padding.left, textY + captionHeight};
    const ImVec2 limit {position.x + width - padding.right, origin.y + plotHeight};
    if (limit.x <= origin.x) {
        endItem();
        return;
    }

    if (hasCaption) {
        DrawLabelValue({origin.x, textY}, {limit.x, origin.y}, config.label, config.value, scaled(VALUE_GAP),
                       _shadowOffset);
    }

    // Match the stats overlay's transparent frame and trace insets.
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRect(origin, limit, IM_COL32(255, 255, 255, 128), 0.0f, 0, scaled(0.5f));
    const ImVec2 inset {scaled(4.0f), scaled(3.0f)};
    const ImVec2 first {origin.x + inset.x, origin.y + inset.y};
    const ImVec2 last {limit.x - inset.x, limit.y - inset.y};
    if (!samples.empty() && first.x < last.x && first.y < last.y) {
        drawList->PushClipRect(origin, limit, true);
        DrawPlotSamples(samples, config, first, last, scaled(1.0f), _shadowOffset);
        drawList->PopClipRect();
    }

    endItem();
}

void Panel::spacer(float height) {

    const float amount = scaled(height);
    if (height < 0.0f || !a3d::math::is_finite(amount)) {
        throw invalid_argument("Panel spacer height must be finite and non-negative.");
    }

    const float width = beginItem();

    if (_visible) {
        ImGui::Dummy(ImVec2(width, SnapPixel(amount)));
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
    beginRow(itemCount, false);
}

void Panel::segmentedRow(unsigned itemCount) {
    beginRow(itemCount, true);
}

bool Panel::button(string_view label, Padding padding) {

    return drawButton(label, false, padding);
}

bool Panel::option(string_view label, bool selected, Padding padding) {

    return drawButton(label, selected, padding);
}

bool Panel::subOption(string_view label, bool selected, Padding padding) {

    return drawButton(label, selected, padding, true);
}

bool Panel::slider(string_view label,
                   float&      value,
                   float       minimum,
                   float       maximum,
                   string_view formatString,
                   Padding     padding) {
    return drawSlider(label, value, minimum, maximum, formatString, padding);
}

bool Panel::slider(string_view label,
                   int&        value,
                   int         minimum,
                   int         maximum,
                   string_view formatString,
                   Padding     padding) {
    return drawSlider(label, value, minimum, maximum, formatString, padding);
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

void Panel::beginRow(unsigned itemCount, bool segmented) {

    if (itemCount == 0) {
        throw invalid_argument("Panel row item count must be greater than zero.");
    }

    if (_rowItemsRemaining != 0) {
        throw logic_error("Cannot begin a Panel row before the previous row is complete.");
    }

    _rowItemsRemaining = itemCount;
    _rowItemCount = itemCount;
    _segmentedRow = segmented;

    if (_visible) {
        _rowSpacing = segmented ? 0.0f : ImGui::GetStyle().ItemSpacing.x;
        const float spacing = _rowSpacing * static_cast<float>(itemCount - 1);
        _rowItemWidth = a3d::math::max(1.0f, (availableWidth() - spacing) / static_cast<float>(itemCount));
    }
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
    const float  height = padding.top + textHeight + padding.bottom;
    const ImVec2 limit {origin.x + contentWidth, origin.y + textHeight};

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    float       labelX = origin.x;

    if (expanded) {
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(width, height));
        ImGui::SetCursorScreenPos(origin);
        ImGui::PushID(text.data(), text.data() + text.size());
        const bool pressed = ImGui::InvisibleButton("##section", ImVec2(contentWidth, textHeight));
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

    endItem();
    return !expanded || *expanded;
}

bool Panel::drawButton(string_view label, bool selected, Padding padding, bool subordinate) {

    if (label.empty()) {
        throw invalid_argument("Panel button label cannot be empty.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const string buttonLabel {label};
    if (subordinate) {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
        if (!selected) {
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.24f, 0.24f, 0.47f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.34f, 0.34f, 0.34f, 0.49f));
        }
    }

    const float  adjustment = subordinate ? scaled(-1.0f) : 0.0f;
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const ImVec2 contentPosition {
        position.x + padding.left,
        position.y + padding.top,
    };
    const float    contentHeight = ImGui::GetFrameHeight() + SnapPixel(adjustment);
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
            SnapPixel(contentPosition.y + (contentHeight - textSize.y) * 0.5f + adjustment),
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

    if (subordinate) {
        if (!selected) {
            ImGui::PopStyleColor(2);
        }
        ImGui::PopStyleVar();
    }

    endItem();

    return pressed;
}

template <typename T>
bool Panel::drawSlider(string_view label,
                       T&          value,
                       T           minimum,
                       T           maximum,
                       string_view formatString,
                       Padding     padding) {

    if (label.empty()) {
        throw invalid_argument("Panel slider label cannot be empty.");
    }

    // ImGui reserves one bit of headroom for range arithmetic.
    if (!(minimum < maximum) || minimum < numeric_limits<T>::lowest() / 2
        || maximum > numeric_limits<T>::max() / 2) {
        throw invalid_argument("Panel slider bounds must be increasing and within the supported range.");
    }

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return false;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = width - padding.left - padding.right;
    const float  contentHeight = ImGui::GetFrameHeight();
    const float  height = padding.top + contentHeight + padding.bottom;
    if (contentWidth < 1.0f) {
        ImGui::Dummy(ImVec2(width, height));
        endItem();
        return false;
    }

    const string formatText {formatString};
    const ImVec2 contentPosition {position.x + padding.left, position.y + padding.top};
    const ImVec2 labelSize = ImGui::CalcTextSize(label.data(), label.data() + label.size());
    const float  gap = scaled(VALUE_GAP);
    const float  right = contentPosition.x + contentWidth;
    const float  minWidth = a3d::math::min(scaled(SLIDER_MIN_WIDTH), contentWidth);
    const float  sliderX = a3d::math::min(contentPosition.x + labelSize.x + gap, right - minWidth);

    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(width, height));

    if (sliderX - gap > contentPosition.x) {
        const float  labelY = SnapPixel(contentPosition.y + (contentHeight - labelSize.y) * 0.5f);
        const ImVec4 clip {contentPosition.x, contentPosition.y, sliderX - gap + _shadowOffset,
                           contentPosition.y + contentHeight + ImGui::GetStyle().ItemSpacing.y};
        DrawShadowedText({SnapPixel(contentPosition.x), labelY}, label, _shadowOffset, 0.0f, &clip);
    }

    ImGui::SetCursorScreenPos(ImVec2(sliderX, contentPosition.y));
    ImGui::SetNextItemWidth(right - sliderX);
    ImGui::PushID(label.data(), label.data() + label.size());

    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, scaled(SLIDER_GRAB_WIDTH));

    ImGui::PushStyleColor(ImGuiCol_FrameBg, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, CONTROL_BACKGROUND_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, CONTROL_BACKGROUND_COLOR);

    ImGui::PushStyleColor(ImGuiCol_SliderGrab, SLIDER_GRAB_COLOR);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    constexpr auto type = same_as<T, float> ? ImGuiDataType_Float : ImGuiDataType_S32;
    const bool changed = ImGui::SliderScalar("##slider", type, &value, &minimum, &maximum,
                                             formatText.c_str(), ImGuiSliderFlags_AlwaysClamp);

    const ImVec2 sliderMin = ImGui::GetItemRectMin();
    const ImVec2 sliderMax = ImGui::GetItemRectMax();

    char valueBuffer[64];
    std::snprintf(valueBuffer, sizeof(valueBuffer), formatText.c_str(), value);

    const ImVec2 valueSize = ImGui::CalcTextSize(valueBuffer);

    const ImVec2 valuePosition {
        SnapPixel(sliderMin.x + ((sliderMax.x - sliderMin.x) - valueSize.x) * 0.5f),
        SnapPixel(sliderMin.y + ((sliderMax.y - sliderMin.y) - valueSize.y) * 0.5f),
    };

    const ImVec4 clip {sliderMin.x, sliderMin.y, sliderMax.x, sliderMax.y + ImGui::GetStyle().ItemSpacing.y};
    DrawShadowedText(valuePosition, valueBuffer, _shadowOffset, 0.0f, &clip);

#ifdef INVERT_SLIDER_TEXT
    ImDrawList*     drawList = ImGui::GetWindowDrawList();
    constexpr float GRAB_PADDING = 2.0f;
    const float     sliderSize = (sliderMax.x - sliderMin.x) - GRAB_PADDING * 2.0f;
    const float     grabSize = a3d::math::min(ImGui::GetStyle().GrabMinSize, sliderSize);
    const float     usableMin = sliderMin.x + GRAB_PADDING + grabSize * 0.5f;
    const float     usableMax = sliderMax.x - GRAB_PADDING - grabSize * 0.5f;
    const double    range = static_cast<double>(maximum) - minimum;
    const double    fraction = (static_cast<double>(value) - minimum) / range;
    const float     t = a3d::math::clamp_01(static_cast<float>(fraction));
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

    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar();
    ImGui::PopID();

    ImGui::EndGroup();

    endItem();

    return changed;
}

namespace {

    // [Private Non-Member Functions]

    float SnapPixel(float value) {

        return a3d::math::floor(value + 0.5f);
    }

    void DrawLabelValue(const ImVec2& origin,
                        const ImVec2& limit,
                        string_view   label,
                        string_view   value,
                        float         gap,
                        float         shadowOffset) {

        if (limit.x <= origin.x) {
            return;
        }

        // Give the value priority in narrow rows. Clip both strings to this item.
        float valueX = limit.x;
        if (!value.empty()) {
            const float width = ImGui::CalcTextSize(value.data(), value.data() + value.size()).x;
            valueX = SnapPixel(limit.x - width);
        }

        const float labelRight = value.empty() ? limit.x : valueX - gap;
        if (!label.empty() && labelRight > origin.x) {
            const ImVec4 clip {origin.x, origin.y, labelRight, limit.y};
            DrawShadowedText({SnapPixel(origin.x), origin.y}, label, shadowOffset, 0.0f, &clip);
        }
        if (!value.empty()) {
            const ImVec4 clip {origin.x, origin.y, limit.x, limit.y};
            DrawShadowedText({valueX, origin.y}, value, shadowOffset, 0.0f, &clip);
        }
    }

    void DrawPlotSamples(span<const float>        samples,
                         const Panel::PlotConfig& config,
                         const ImVec2&            origin,
                         const ImVec2&            limit,
                         float                    thickness,
                         float                    shadowOffset) {

        float minimum = a3d::math::F32_MAX;
        float maximum = -a3d::math::F32_MAX;
        if (!config.minimum || !config.maximum) {
            for (const float value : samples) {
                if (a3d::math::is_finite(value)) {
                    minimum = a3d::math::min(minimum, value);
                    maximum = a3d::math::max(maximum, value);
                }
            }
        }
        minimum = config.minimum.value_or(minimum);
        maximum = config.maximum.value_or(maximum);

        const size_t offset = config.offset % samples.size();
        const float intervals = static_cast<float>(samples.size() - 1);
        const auto index = [&](size_t i) { return (offset + i) % samples.size(); };
        const auto xAt = [&](size_t i) {
            const float t = samples.size() == 1 ? 0.5f : static_cast<float>(i) / intervals;
            return SnapPixel(origin.x + t * (limit.x - origin.x));
        };

        // Subtract in double so even opposite finite float extremes have a finite range.
        const double range = static_cast<double>(maximum) - minimum;
        const auto yAt = [&](float value) {
            if (range <= 0.0) {
                if (config.minimum) {
                    return limit.y;
                }
                if (config.maximum) {
                    return origin.y;
                }
                return (origin.y + limit.y) * 0.5f;
            }
            const double t = (static_cast<double>(value) - minimum) / range;
            return limit.y - static_cast<float>(a3d::math::clamp(t, 0.0, 1.0)) * (limit.y - origin.y);
        };
        const auto line = [&](ImVec2 a, ImVec2 b) {
            DrawShadowedLine(a, b, IM_COL32(255, 255, 255, 255), thickness, shadowOffset);
        };

        optional<ImVec2> previous;
        for (size_t i = 0; i < samples.size();) {
            const float x = xAt(i);
            const float first = samples[index(i)];
            float low = a3d::math::F32_MAX;
            float high = -a3d::math::F32_MAX;

            // Preserve narrow spikes when several samples occupy one pixel column.
            do {
                const float value = samples[index(i++)];
                if (a3d::math::is_finite(value)) {
                    low = a3d::math::min(low, value);
                    high = a3d::math::max(high, value);
                }
            } while (i < samples.size() && xAt(i) == x);

            if (low > high) {
                previous.reset();
                continue;
            }

            const bool connected = previous && a3d::math::is_finite(first);
            if (connected) {
                const ImVec2 point {x, yAt(first)};
                if (config.stepped && previous->y != point.y) {
                    const ImVec2 corner {x, previous->y};
                    line(*previous, corner);
                    line(corner, point);
                }
                else {
                    line(*previous, point);
                }
            }

            const float last = samples[index(i - 1)];
            if (low < high) {
                line({x, yAt(low)}, {x, yAt(high)});
            }
            else if (!connected && (i == samples.size() || !a3d::math::is_finite(last)
                                    || !a3d::math::is_finite(samples[index(i)]))) {
                // A lone sample has no segment on either side.
                line({x - thickness, yAt(low)}, {x + thickness, yAt(low)});
            }

            if (a3d::math::is_finite(last)) {
                previous = ImVec2 {x, yAt(last)};
            }
            else {
                previous.reset();
            }
        }

        // Draw events over the trace, including events at missing samples.
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        float lastMarkerX = -a3d::math::F32_MAX;
        for (size_t i = 0; i < config.markers.size(); ++i) {
            const float marker = config.markers[index(i)];
            if (a3d::math::is_finite(marker) && marker > 0.0f) {
                const float x = xAt(i);
                if (x != lastMarkerX) {
                    drawList->AddLine({x, origin.y}, {x, limit.y}, IM_COL32(255, 0, 0, 192), thickness);
                    lastMarkerX = x;
                }
            }
        }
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

    void DrawShadowedText(const ImVec2& position,
                          string_view   text,
                          float         shadowOffset,
                          float         wrapWidth,
                          const ImVec4* clip) {

        if (text.empty()) {
            return;
        }

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImFont*     font = ImGui::GetFont();
        const float fontSize = ImGui::GetFontSize();

        const char* textBegin = text.data();
        const char* textEnd = textBegin + text.size();

        drawList->AddText(font, fontSize, ImVec2(position.x + shadowOffset, position.y + shadowOffset),
                          IM_COL32(0, 0, 0, 255), textBegin, textEnd, wrapWidth, clip);
        drawList->AddText(font, fontSize, position, IM_COL32(255, 255, 255, 255), textBegin, textEnd,
                          wrapWidth, clip);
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
