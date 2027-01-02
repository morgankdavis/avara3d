//
//  Panel.cc
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/Panel.h"

#include "PanelDrawing.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "a3d/Assert.h"
#include "a3d/Math.h"
#include "a3d/util/String.h"

using namespace std;

namespace a3d::ui {

using panel::DrawLabelValue;
using panel::SnapPixel;
using panel::VALUE_GAP;

namespace {

    // [Private Constants]

    constexpr float PANEL_FONT_SIZE {15.0f};
    constexpr float SHADOW_OFFSET {1.0f};
    constexpr float BORDER_WIDTH {0.5f};
    constexpr bool  RIGHT_ALIGN_SECTION_ARROWS {true};
    constexpr float SECTION_ARROW_RADIUS {4.0f};
    constexpr float TOGGLE_BOX_SIZE {16.0f};
    constexpr float TOGGLE_LABEL_GAP {8.0f};
    constexpr float RADIO_DIAMETER {11.0f};
    constexpr float RADIO_LABEL_GAP {4.0f};
    constexpr float TAB_PADDING_X {4.0f};
    constexpr float TAB_PADDING_Y {2.0f};
    constexpr float SLIDER_MIN_WIDTH {48.0f};
    constexpr float SLIDER_GRAB_WIDTH {8.0f};
    constexpr float SCROLLBAR_GRAB_WIDTH {4.0f};
    constexpr float SCROLLBAR_GAP {6.0f};
    constexpr float ROW_SPACING {1.0f}; // vertical spacing between items before scaling
    constexpr bool  ROUNDED_CORNERS {false}; // use rounded corners for panel controls and scrollbars
    constexpr float SCROLLBAR_PADDING_X {0.0f}; // track padding on the left and right of the grab
    constexpr float SCROLLBAR_PADDING_Y {0.0f}; // track padding above and below the grab

    // hovered: mouse over the control
    // active: mouse button held down
    // selected: the currently selected segment

    constexpr ImVec4 HOVER_COLOR {0.3f, 0.3f, 0.3f, 0.5f};
    constexpr ImVec4 ACTIVE_COLOR {0.5, 0.5f, 0.5f, 0.5f};
    constexpr ImVec4 SELECTED_COLOR {0.0f, 0.0f, 0.0f, 0.0f};

    // shared colors
    constexpr ImU32  TEXT_COLOR {IM_COL32_WHITE};
    constexpr ImU32  SHADOW_COLOR {IM_COL32_BLACK};
    constexpr ImVec4 TRANSPARENT_COLOR {0.0f, 0.0f, 0.0f, 0.0f};
    constexpr ImVec4 CONTROL_BACKGROUND_COLOR {0.03f, 0.03f, 0.03f, 0.34f};
    constexpr ImVec4 SLIDER_GRAB_COLOR {0.65f, 0.65f, 0.65f, 0.9f};
    constexpr ImU32  BORDER_COLOR {IM_COL32(255, 255, 255, 128)};
    constexpr ImVec4 BORDER_SHADOW_COLOR = TRANSPARENT_COLOR;

    // buttons and unselected segments
    constexpr ImVec4 BUTTON_HOVERED_COLOR {HOVER_COLOR};
    constexpr ImVec4 BUTTON_ACTIVE_COLOR {ACTIVE_COLOR};
    constexpr ImVec4 SUB_OPTION_HOVERED_COLOR {0.24f, 0.24f, 0.24f, 0.47f};
    constexpr ImVec4 SUB_OPTION_ACTIVE_COLOR {0.34f, 0.34f, 0.34f, 0.49f};

    // selected options outside a segmented row
    constexpr ImVec4 SELECTED_OPTION_COLOR {0.24f, 0.24f, 0.24f, 0.47f};
    constexpr ImVec4 SELECTED_OPTION_HOVERED_COLOR {HOVER_COLOR};
    constexpr ImVec4 SELECTED_OPTION_ACTIVE_COLOR {ACTIVE_COLOR};

    // sliders and selected segments
    constexpr ImVec4 SLIDER_TRACK_HOVERED_COLOR = {HOVER_COLOR};
    constexpr ImVec4 SLIDER_TRACK_ACTIVE_COLOR = SLIDER_TRACK_HOVERED_COLOR;
    constexpr ImVec4 SLIDER_GRAB_ACTIVE_COLOR {1.0f, 1.0f, 1.0f, 1.0f};
    constexpr ImVec4 SELECTED_SEGMENT_COLOR = {0.65f, 0.65f, 0.65f, 0.5f};
#ifdef INVERT_SLIDER_TEXT
    constexpr ImU32 INVERTED_SLIDER_TEXT_COLOR {IM_COL32_BLACK};
#endif

    // scrollbars
    constexpr ImVec4 SCROLLBAR_GRAB_COLOR = SLIDER_GRAB_COLOR;
    constexpr ImVec4 SCROLLBAR_GRAB_HOVERED_COLOR {0.85f, 0.85f, 0.85f, 1.0f};
    constexpr ImVec4 SCROLLBAR_GRAB_ACTIVE_COLOR {1.0f, 1.0f, 1.0f, 1.0f};

    // toggles
    constexpr ImVec4 TOGGLE_BOX_HOVERED_COLOR = HOVER_COLOR;
    constexpr ImVec4 TOGGLE_BOX_ACTIVE_COLOR = ACTIVE_COLOR;
    constexpr ImVec4 TOGGLE_BORDER_COLOR {1.0f, 1.0f, 1.0f, 0.88f}; // radio indicators
    constexpr ImVec4 CHECK_MARK_COLOR {1.0f, 1.0f, 1.0f, 1.0f};

    // section headers
    constexpr ImVec4 SECTION_HOVERED_COLOR {0.094f, 0.094f, 0.094f, 0.690f};
    constexpr ImVec4 SECTION_ACTIVE_COLOR {0.188f, 0.188f, 0.188f, 0.878f};
    constexpr ImVec4 SECTION_ARROW_COLOR {1.0f, 1.0f, 1.0f, 1.0f};

    // [Private Non-Member Prototypes]

    bool RowVisible(float top, float height, float shadowOffset);
    bool ChoiceButton(const char*   id,
                      string_view   label,
                      const ImVec2& origin,
                      const ImVec2& limit,
                      ImDrawFlags   corners = ImDrawFlags_RoundCornersAll);
    void DrawSectionArrow(const ImVec2& center, float radius, bool expanded, float shadowOffset);
    void DrawShadowedText(const ImVec2&    position,
                          std::string_view text,
                          float            shadowOffset,
                          float            wrapWidth = 0.0f,
                          const ImVec4*    clip = nullptr);

} // namespace

// [Private Constants]

const float Panel::SECTION_INDENT {12.0f};

// [Private Types]

struct Panel::RadioItem {
    string  label; // A temporary label must survive until the end of the row.
    ImGuiID id;
    ImVec2  labelSize;
    ImRect  bounds;
    float   column;
    float   diameter;
    bool    selected;
    bool    padded;
    bool    submitted {};
    bool    pressed {};
    bool    hovered {};
    bool    active {};

    void submit() {
        // Dummy() handles layout separately. Register the hit box without advancing the cursor.
        submitted = true;
        if (!ImGui::ItemAdd(bounds, id, nullptr, ImGuiItemFlags_NoNav)) {
            return;
        }
        pressed = ImGui::ButtonBehavior(bounds, id, nullptr, nullptr);
        hovered = ImGui::IsItemHovered();
        active = ImGui::IsItemActive();
        if (active) {
            // Only one item can be active. Save its bounds relative to its column
            // so a release can be handled by the corresponding radio() call.
            auto* storage = ImGui::GetStateStorage();
            storage->SetFloat(ImGui::GetID("##radio-offset"), bounds.Min.x - column);
            storage->SetFloat(ImGui::GetID("##radio-width"), bounds.GetWidth());
        }
    }
};

// [Public Lifecycle Functions]

Panel::Panel(string_view id, const Options& options):
    _windowName {},
    _scale {options.scale},
    _shadowOffset {},
    _scrollbarInset {},
    _styleVarCount {},
    _styleColorCount {},
    _interactive {options.interactive},
    _scrollbarVisible {},
    _scrollbarHovered {},
    _indentDepth {0},
    _rowItemsRemaining {0},
    _rowItemCount {0},
    _rowWidth {},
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
        inset(options.padding.top),
        inset(options.padding.bottom),
        inset(options.padding.left),
        inset(options.padding.right),
    };

    ImGuiIO& io = ImGui::GetIO();

    // Keep the anchored edge on screen even when the vertical insets cannot both fit.
    constexpr float MIN_HEIGHT {4.0f}; // ImGui's minimum for auto-sized windows.
    const float     viewportHeight = a3d::math::max(MIN_HEIGHT, io.DisplaySize.y);
    const float     topInset = a3d::math::min(padding.top, viewportHeight - MIN_HEIGHT);
    const float     bottomInset = a3d::math::min(padding.bottom, viewportHeight - MIN_HEIGHT);
    float           heightLimit = a3d::math::max(MIN_HEIGHT, viewportHeight - topInset - bottomInset);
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

    pushStyle();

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
                             | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollbar;

    if (!_interactive) {
        flags |= ImGuiWindowFlags_NoInputs;
        ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
        ImGui::BeginDisabled();
    }

    // ImGui otherwise subtracts its own safe area from the auto-fit height.
    // Use only the requested viewport padding for this panel.
    auto&       safeArea = ImGui::GetStyle().DisplaySafeAreaPadding;
    const float savedY = safeArea.y;
    safeArea.y = 0.0f;
    _visible = ImGui::Begin(_windowName.c_str(), nullptr, flags);
    safeArea.y = savedY;

    _hovered = _interactive && ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);

    beginScrollbar();

    if (!_interactive) {
        // Keep active clicks and drags from carrying over to read-only controls.
        ImGui::PushID("##read-only");
    }
}

Panel::~Panel() {

    if (_tabs) {
        finishTabs();
    }

    A3D_ASSERT_MSG(_rowItemsRemaining == 0 || std::uncaught_exceptions() != 0,
                   "Panel destroyed with an incomplete row.");

    while (_indentDepth != 0) {
        popIndent();
    }

    if (!_interactive) {
        ImGui::PopID();
    }

    endScrollbar();
    ImGui::End();

    if (!_interactive) {
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
    }

    ImGui::PopStyleColor(_styleColorCount);
    ImGui::PopStyleVar(_styleVarCount);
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
    const float textHeight =
        text.empty() ? ImGui::GetTextLineHeight()
                     : ImGui::CalcTextSize(text.data(), text.data() + text.size(), false, contentWidth).y;
    const float height = padding.top + textHeight + padding.bottom;

    ImGui::Dummy(ImVec2(width, height));
    if (RowVisible(contentPosition.y, textHeight, _shadowOffset)) {
        DrawShadowedText(ImVec2(SnapPixel(contentPosition.x), SnapPixel(contentPosition.y)), text,
                         _shadowOffset, contentWidth);
    }

    endItem();
}

void Panel::value(string_view label, string_view value, Padding padding) {
    drawValue(label, value, padding, false);
}

void Panel::wrappedValue(string_view label, string_view value, Padding padding) {
    drawValue(label, value, padding, true);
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

    if (_indentDepth == 0 || (_tabs && _indentDepth == _tabs->indentDepth)) {
        throw logic_error("Cannot unindent a Panel without a matching indent.");
    }

    popIndent();
}

void Panel::row(unsigned itemCount, float inset) {
    beginRow(itemCount, false, inset);
}

void Panel::segmentedRow(unsigned itemCount, float inset) {
    beginRow(itemCount, true, inset);
}

void Panel::beginTabs(unsigned tabCount, float inset) {

    if (_tabs) {
        throw logic_error("Cannot nest Panel tab groups.");
    }

    const float origin = ImGui::GetCursorScreenPos().x;
    beginRow(tabCount, true, inset);

    auto& tabs = _tabs.emplace(Tabs {.indentDepth = _indentDepth});
    if (!_visible) {
        return;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  width = SnapPixel(_rowItemWidth * static_cast<float>(tabCount));
    const float  pad = a3d::math::min(SnapPixel(scaled(TAB_PADDING_X)), (width - 1.0f) * 0.5f);
    tabs.left = position.x;
    tabs.right = position.x + width;
    tabs.top = position.y;
    tabs.bodyTop = position.y + ImGui::GetFrameHeight() + 2.0f * SnapPixel(scaled(TAB_PADDING_Y));
    tabs.inset = position.x - origin + pad;

    // The final height and active header are known only after the controls have been submitted.
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->ChannelsSplit(2);
    drawList->ChannelsSetCurrent(1);
}

bool Panel::tab(string_view label, bool selected) {

    if (!_tabs || !_tabs->headers) {
        throw logic_error("Panel tab() requires an unfinished tab header row.");
    }
    if (label.empty()) {
        throw invalid_argument("Panel tab label cannot be empty.");
    }

    auto& tabs = *_tabs;
    bool  pressed = false;
    if (_visible) {
        const auto edge = [&](unsigned i) {
            return tabs.left + SnapPixel(static_cast<float>(i) * _rowItemWidth);
        };
        const unsigned index = _rowItemCount - _rowItemsRemaining;
        const float    left = edge(index);
        const float    right = edge(index + 1);
        const ImVec2   origin {left, tabs.top};
        const ImVec2   limit {right, tabs.bodyTop};
        pressed = ChoiceButton("##tab", label, origin, limit, ImDrawFlags_RoundCornersTop);

        // A click on a later tab supersedes the selection passed for an earlier one this frame.
        if (pressed || (selected && tabs.selectedLeft == tabs.selectedRight)) {
            tabs.selectedLeft = left;
            tabs.selectedRight = right;
        }

        // Wait for the last header so a click can move the selection in this frame.
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (_rowItemsRemaining == 1 && RowVisible(tabs.top, tabs.bodyTop - tabs.top, 0.0f)) {
            const ImU32 color = ImGui::GetColorU32(ImGuiCol_Border, 0.5f);
            const float thickness = ImGui::GetStyle().FrameBorderSize;
            const auto  divider = [&](float x) {
                drawList->AddLine({x, tabs.top + 0.5f}, {x, tabs.bodyTop - 0.5f}, color, thickness);
            };

            // finishTabs() supplies the selected outline and the bottom edge of every inactive tab.
            for (unsigned i = 0; i < _rowItemCount; ++i) {
                const float x0 = edge(i);
                const float x1 = edge(i + 1);
                if (x0 == tabs.selectedLeft && x1 == tabs.selectedRight) {
                    continue;
                }
                // AddLine offsets both endpoints by half a pixel. Stop at the adjacent border.
                drawList->AddLine({x0 - 0.5f, tabs.top}, {x1 - 0.5f, tabs.top}, color, thickness);
                if (i == 0 || x0 != tabs.selectedRight) {
                    divider(x0);
                }
                if (i + 1 == _rowItemCount) {
                    divider(x1 - 1.0f);
                }
            }
        }

        if (ImGui::IsItemVisible()) {
            const ImVec2 size = ImGui::CalcTextSize(label.data(), label.data() + label.size());
            const ImVec2 text {SnapPixel((left + right - size.x) * 0.5f),
                               SnapPixel((origin.y + limit.y - size.y) * 0.5f)};
            drawList->PushClipRect(origin, limit, true);
            DrawShadowedText(text, label, _shadowOffset);
            drawList->PopClipRect();
        }
    }

    endItem();
    if (_rowItemsRemaining == 0) {
        tabs.headers = false;
        if (_visible) {
            if (tabs.inset > 0.0f) {
                ImGui::Indent(tabs.inset);
            }
            ImGui::Dummy({0.0f, SnapPixel(scaled(TAB_PADDING_Y))});
        }
    }
    return pressed;
}

void Panel::endTabs() {

    if (!_tabs) {
        throw logic_error("Cannot end Panel tabs without a matching beginTabs().");
    }
    if (_rowItemsRemaining != 0 || _indentDepth != _tabs->indentDepth) {
        throw logic_error("Complete the Panel tab headers, rows and indents before ending tabs.");
    }
    finishTabs();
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

bool Panel::radio(string_view label, bool selected, Padding padding) {

    if (label.empty()) {
        throw invalid_argument("Panel radio label cannot be empty.");
    }

    const float width = beginItem(padding);
    if (!_visible) {
        endItem();
        return false;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  contentWidth = a3d::math::max(1.0f, width - padding.left - padding.right);
    const float  height = ImGui::GetFrameHeight();
    const ImVec2 size = ImGui::CalcTextSize(label.data(), label.data() + label.size());
    const float  diameter = a3d::math::min(SnapPixel(scaled(RADIO_DIAMETER)),
                                          a3d::math::min(height, contentWidth));

    // Use the usual column bounds unless the completed row consists entirely of radios.
    const float  spacing = _rowItemCount > 1 ? a3d::math::floor(_rowSpacing) : 0.0f;
    const float  span = contentWidth + (_rowItemsRemaining > 1 ? spacing : 0.0f);
    const float  inset = a3d::math::clamp(span - diameter - size.x - 1.0f, 0.0f, spacing);
    const ImVec2 origin {position.x + padding.left + inset, position.y + padding.top};
    const ImVec2 limit {position.x + padding.left + span, origin.y + height};
    ImGui::PushID(label.data(), label.data() + label.size());
    const auto id = ImGui::GetID("##radio");
    ImGui::PopID();

    RadioItem item {string {label}, id, size, {origin, limit}, position.x, diameter, selected,
                    padding.left != 0.0f || padding.right != 0.0f};
    ImGui::Dummy({width, padding.top + height + padding.bottom});
    if (_rowItemsRemaining == 0) {
        item.submit();
        drawRadio(item, selected);
        return item.pressed;
    }

    // On release the caller needs the answer before the remaining labels are known.
    if (ImGui::GetActiveID() == id && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        const auto* storage = ImGui::GetStateStorage();
        const float offset = storage->GetFloat(ImGui::GetID("##radio-offset"), origin.x - position.x);
        const float extent = storage->GetFloat(ImGui::GetID("##radio-width"), span - inset);
        item.bounds.Min.x = position.x + offset;
        item.bounds.Max.x = item.bounds.Min.x + extent;
        item.submit();
    }
    const bool pressed = item.pressed;
    if (_rowItemsRemaining == _rowItemCount) {
        _radios.reserve(_rowItemCount);
    }
    _radios.push_back(std::move(item));
    endItem();
    return pressed;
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
    const bool rowHovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    ImGui::PopID();

    ImGui::EndGroup();

    if (pressed) {
        value = !value;
    }
    if (!RowVisible(contentPosition.y, contentHeight, _shadowOffset)) {
        endItem();
        return pressed;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();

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

    const float rounding = ImGui::GetStyle().FrameRounding;
    const float borderSize = ImGui::GetStyle().FrameBorderSize;
    drawList->AddRect(ImVec2(boxMin.x + _shadowOffset, boxMin.y + _shadowOffset),
                      ImVec2(boxMax.x + _shadowOffset, boxMax.y + _shadowOffset),
                      ImGui::GetColorU32(SHADOW_COLOR), rounding, 0, borderSize);

    const bool  hovered = rowHovered && ImGui::IsMouseHoveringRect(boxMin, boxMax);
    const ImU32 boxFill = active    ? ImGui::GetColorU32(TOGGLE_BOX_ACTIVE_COLOR)
                          : hovered ? ImGui::GetColorU32(TOGGLE_BOX_HOVERED_COLOR)
                                    : ImGui::GetColorU32(CONTROL_BACKGROUND_COLOR);

    drawList->AddRectFilled(boxMin, boxMax, boxFill, rounding);
    drawList->AddRect(boxMin, boxMax, ImGui::GetColorU32(ImGuiCol_Border), rounding, 0, borderSize);

    if (value) {
        const float pad = boxSize * 0.22f;

        const ImVec2 p1 {boxMin.x + pad, boxMin.y + boxSize * 0.54f};
        const ImVec2 p2 {boxMin.x + boxSize * 0.43f, boxMax.y - pad};
        const ImVec2 p3 {boxMax.x - pad, boxMin.y + pad};

        drawList->AddLine(ImVec2(p1.x + _shadowOffset, p1.y + _shadowOffset),
                          ImVec2(p2.x + _shadowOffset, p2.y + _shadowOffset), SHADOW_COLOR, scaled(3.0f));
        drawList->AddLine(ImVec2(p2.x + _shadowOffset, p2.y + _shadowOffset),
                          ImVec2(p3.x + _shadowOffset, p3.y + _shadowOffset), SHADOW_COLOR, scaled(3.0f));

        drawList->AddLine(p1, p2, ImGui::GetColorU32(CHECK_MARK_COLOR), scaled(2.0f));
        drawList->AddLine(p2, p3, ImGui::GetColorU32(CHECK_MARK_COLOR), scaled(2.0f));
    }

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
    const float inset = _tabs ? _tabs->inset : 0.0f;
    return a3d::math::max(1.0f, ImGui::GetContentRegionAvail().x - _scrollbarInset - inset);
}

void Panel::pushStyle() {

    const auto pushVar = [this](ImGuiStyleVar key, auto value) {
        ImGui::PushStyleVar(key, value);
        ++_styleVarCount;
    };
    const auto pushColor = [this](ImGuiCol key, const auto& value) {
        ImGui::PushStyleColor(key, value);
        ++_styleColorCount;
    };

    const float rounding = ROUNDED_CORNERS ? scaled(2.0f) : 0.0f;
    pushVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    pushVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    pushVar(ImGuiStyleVar_WindowRounding, 0.0f);

    // ImGui truncates cursor positions toward zero. keep vertical advances integral
    // so rows above the viewport take up the same space when scrolled
    pushVar(ImGuiStyleVar_ItemSpacing, ImVec2(scaled(6.0f), SnapPixel(scaled(ROW_SPACING))));
    pushVar(ImGuiStyleVar_FramePadding, ImVec2(scaled(8.0f), SnapPixel(scaled(1.0f))));
    pushVar(ImGuiStyleVar_FrameBorderSize, scaled(BORDER_WIDTH));
    pushVar(ImGuiStyleVar_FrameRounding, rounding);

    pushVar(ImGuiStyleVar_ScrollbarPadding, 0.0f);
    pushVar(ImGuiStyleVar_ScrollbarRounding, rounding);
    pushVar(ImGuiStyleVar_GrabMinSize, scaled(16.0f));
    if constexpr (!ROUNDED_CORNERS) {
        pushVar(ImGuiStyleVar_GrabRounding, 0.0f);
    }

    pushColor(ImGuiCol_Text, TEXT_COLOR);
    pushColor(ImGuiCol_Button, CONTROL_BACKGROUND_COLOR);
    pushColor(ImGuiCol_ButtonHovered, BUTTON_HOVERED_COLOR);
    pushColor(ImGuiCol_ButtonActive, BUTTON_ACTIVE_COLOR);
    pushColor(ImGuiCol_Border, BORDER_COLOR);
    pushColor(ImGuiCol_BorderShadow, BORDER_SHADOW_COLOR);
    pushColor(ImGuiCol_ScrollbarBg, TRANSPARENT_COLOR);
    pushColor(ImGuiCol_ScrollbarGrab, SCROLLBAR_GRAB_COLOR);
    pushColor(ImGuiCol_ScrollbarGrabHovered, SCROLLBAR_GRAB_HOVERED_COLOR);
    pushColor(ImGuiCol_ScrollbarGrabActive, SCROLLBAR_GRAB_ACTIVE_COLOR);
}

void Panel::beginScrollbar() {

    const float maxScroll = ImGui::GetScrollMaxY();
    if (!_visible || !_interactive || maxScroll <= 0.0f) {
        return;
    }

    const ImGuiID id = ImGui::GetWindowScrollbarID(ImGui::GetCurrentWindowRead(), ImGuiAxis_Y);
    const bool    dragging = ImGui::GetActiveID() == id;
    if (!dragging && !ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        return;
    }

    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const auto   padding = [this](float units, float extent) {
        return a3d::math::clamp(SnapPixel(scaled(units)), 0.0f, a3d::math::floor((extent - 1.0f) * 0.5f));
    };
    const float  padX = padding(SCROLLBAR_PADDING_X, size.x);
    const float  padY = padding(SCROLLBAR_PADDING_Y, size.y);
    const float  grabWidth = a3d::math::max(1.0f, SnapPixel(scaled(SCROLLBAR_GRAB_WIDTH)));
    const float  width = a3d::math::min(size.x, grabWidth + 2.0f * padX);
    const ImVec2 limit {origin.x + size.x, origin.y + size.y};
    const ImVec2 track {limit.x - width, origin.y};
    const ImRect inner {track.x + padX, track.y + padY, limit.x - padX, limit.y - padY};

    _scrollbarVisible = true;
    ImDrawList* drawList = ImGui::GetWindowDrawList();

    auto& style = ImGui::GetStyle();
    drawList->AddRectFilled(track, limit, ImGui::GetColorU32(CONTROL_BACKGROUND_COLOR),
                            style.ScrollbarRounding);

    // keep ImGui's drag and paging behavior, including the padding in the hit area
    const ImVec2 savedPadding = style.TouchExtraPadding;
    style.TouchExtraPadding = {padX, padY};
    const auto current = static_cast<ImS64>(ImGui::GetScrollY());
    ImS64      scroll = current;
    ImGui::ScrollbarEx(inner, id, ImGuiAxis_Y, &scroll, static_cast<ImS64>(size.y),
                       static_cast<ImS64>(size.y + maxScroll));
    style.TouchExtraPadding = savedPadding;
    if (scroll != current) {
        ImGui::SetScrollY(static_cast<float>(scroll));
    }

    _scrollbarInset = width + SnapPixel(scaled(SCROLLBAR_GAP));
    ImGui::PushClipRect(origin, {origin.x + availableWidth(), limit.y}, true);
}

void Panel::endScrollbar() {

    if (!_scrollbarVisible) {
        return;
    }

    ImGui::PopClipRect();
}

void Panel::popIndent() {
    ImGui::Unindent();
    ImGui::PopStyleVar();
    --_indentDepth;
}

void Panel::beginRow(unsigned itemCount, bool segmented, float inset) {

    if (itemCount == 0) {
        throw invalid_argument("Panel row item count must be greater than zero.");
    }

    const float amount = scaled(inset);
    if (inset < 0.0f || !a3d::math::is_finite(amount)) {
        throw invalid_argument("Panel row inset must be finite and non-negative.");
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
        const float count = static_cast<float>(itemCount);
        float width = availableWidth() - spacing;
        if (amount > 0.0f) {
            // leave at least one pixel per item and move only this row's starting position
            const float limit = a3d::math::floor(a3d::math::max(0.0f, width - count) * 0.5f);
            const float offset = a3d::math::min(SnapPixel(amount), limit);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
            width -= 2.0f * offset;
        }
        _rowWidth = width + spacing;
        _rowItemWidth = a3d::math::max(1.0f, width / count);
    }
}

void Panel::finishTabs() {

    const Tabs tabs = *_tabs;
    _tabs.reset();
    if (!_visible) {
        return;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    if (tabs.headers) {
        // The panel is unwinding before the last header. Balance the draw list and any row inset.
        ImGui::Dummy({0.0f, 0.0f});
        drawList->ChannelsMerge();
        return;
    }

    if (tabs.inset > 0.0f) {
        ImGui::Unindent(tabs.inset);
    }
    ImGui::Dummy({0.0f, SnapPixel(scaled(TAB_PADDING_Y))});
    const float bottom = ImGui::GetItemRectMax().y;

    drawList->ChannelsSetCurrent(0);
    const auto& style = ImGui::GetStyle();
    const bool  selected = tabs.selectedRight > tabs.selectedLeft;
    const float tabLeft = selected ? tabs.selectedLeft : tabs.left;
    const float tabRight = selected ? tabs.selectedRight : tabs.right;
    const float top = selected ? tabs.top : tabs.bodyTop;

    // Follow one contour for both fill and border so the translucent shapes never overlap.
    // A zero-radius arc contributes just the corner point.
    const auto trace = [&](float inset) {
        const float left = tabs.left + inset;
        const float right = tabs.right - inset;
        const float seam = tabs.bodyTop + inset;
        const float x0 = tabLeft + inset;
        const float x1 = tabRight - inset;
        const float y0 = top + inset;
        const float y1 = bottom - inset;
        const float span = a3d::math::min(x1 - x0, y1 - seam);
        const float r = a3d::math::clamp(span * 0.5f - 1.0f, 0.0f, style.FrameRounding);

        if (x0 > left) {
            drawList->PathArcToFast({left + r, seam + r}, r, 6, 9);
            drawList->PathArcToFast({x0 - r, seam - r}, r, 3, 0);
        }
        drawList->PathArcToFast({x0 + r, y0 + r}, r, 6, 9);
        drawList->PathArcToFast({x1 - r, y0 + r}, r, 9, 12);
        if (x1 < right) {
            drawList->PathArcToFast({x1 + r, seam - r}, r, 6, 3);
            drawList->PathArcToFast({right - r, seam + r}, r, 9, 12);
        }
        drawList->PathArcToFast({right - r, y1 - r}, r, 0, 3);
        drawList->PathArcToFast({left + r, y1 - r}, r, 3, 6);
    };
    // Only the stroke needs antialiasing. Insetting the fill's triangles can leave a seam at the join.
    const ImDrawListFlags flags = drawList->Flags;
    drawList->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    trace(0.0f);
    drawList->PathFillConcave(ImGui::GetColorU32(ImGuiCol_Button));
    drawList->Flags = flags;

    trace(0.5f);
    drawList->PathStroke(IM_COL32(255, 255, 255, 128), ImDrawFlags_Closed, scaled(0.5f));
    drawList->ChannelsMerge();
}

float Panel::beginItem(Padding& padding) const {
    padding = {SnapPixel(scaled(padding.top)), SnapPixel(scaled(padding.bottom)), scaled(padding.left),
               scaled(padding.right)};
    return beginItem();
}

float Panel::beginItem() const {

    if (_tabs && _tabs->headers) {
        throw logic_error("Complete the Panel tab headers before adding content.");
    }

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

    if (!_radios.empty()) {
        finishRadios();
    }

    _rowItemCount = 0;
    _rowWidth = 0.0f;
    _rowItemWidth = 0.0f;
    _rowSpacing = 0.0f;
    _segmentedRow = false;
}

void Panel::finishRadios() {

    if (!_segmentedRow && _radios.size() == _rowItemCount) {
        layoutRadios();
    }

    const RadioItem* selected = nullptr;
    for (auto& item : _radios) {
        if (!item.submitted && item.bounds.GetWidth() > 0.0f) {
            item.submit();
        }
        // A click replaces the previous selection on the same frame.
        if (item.pressed || (item.selected && !selected)) {
            selected = &item;
        }
    }
    for (const auto& item : _radios) {
        drawRadio(item, &item == selected);
    }
    _radios.clear();
}

void Panel::layoutRadios() {

    const float diameter = a3d::math::min(SnapPixel(scaled(RADIO_DIAMETER)), ImGui::GetFrameHeight());
    const float prefix = diameter + SnapPixel(scaled(RADIO_LABEL_GAP));
    float       total = 0.0f;
    for (const auto& item : _radios) {
        if (item.padded) {
            return;
        }
        total += prefix + item.labelSize.x;
    }

    // Count the tab body's existing padding toward the two outer gaps.
    const float left = _radios.front().column;
    const float width = SnapPixel(_rowWidth);
    const float inset = _tabs && _indentDepth == _tabs->indentDepth
                            ? a3d::math::min(SnapPixel(scaled(TAB_PADDING_X)), left - _tabs->left)
                            : 0.0f;
    const float extra = a3d::math::max(0.0f, width - total);
    float       gap = (extra + 2.0f * inset) / static_cast<float>(_rowItemCount + 1);
    float       offset = gap - inset;
    if (offset < 0.0f && _rowItemCount > 1) {
        offset = 0.0f;
        gap = extra / static_cast<float>(_rowItemCount - 1);
    }

    // Snap cumulative widths so rounding never accumulates across the row.
    const float fit = total > width ? width / total : 1.0f;
    for (auto& item : _radios) {
        item.bounds.Min.x = left + SnapPixel(offset);
        offset += (prefix + item.labelSize.x) * fit;
        item.bounds.Max.x = left + SnapPixel(offset);
        item.diameter = a3d::math::min(diameter, item.bounds.GetWidth());
        offset += gap;
    }
}

void Panel::drawRadio(const RadioItem& item, bool selected) const {

    const auto& bounds = item.bounds;
    if (bounds.GetWidth() <= 0.0f || !ImGui::IsRectVisible(bounds.Min, bounds.Max)) {
        return;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImU32 fill = ImGui::GetColorU32(CONTROL_BACKGROUND_COLOR);
    if (item.active || item.hovered) {
        const auto color = ImGui::GetColorU32(item.active ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered);
        if (_tabs) {
            fill = color;
        } else {
            drawList->AddRectFilled(bounds.Min, bounds.Max, color, ImGui::GetStyle().FrameRounding);
        }
    }

    const float  diameter = item.diameter;
    const float  gap = a3d::math::min(SnapPixel(scaled(RADIO_LABEL_GAP)),
                                     a3d::math::max(1.0f, bounds.GetWidth() - diameter - item.labelSize.x));
    const float  left = SnapPixel(bounds.Min.x);
    const ImVec2 center {left + diameter * 0.5f, bounds.GetCenter().y};
    const ImVec2 text {SnapPixel(left + diameter + gap), SnapPixel(center.y - item.labelSize.y * 0.5f)};

    drawList->PushClipRect(bounds.Min, bounds.Max, true);
    drawList->AddCircleFilled(center, diameter * 0.5f, fill);
    drawList->AddCircle(center, diameter * 0.5f, ImGui::GetColorU32(TOGGLE_BORDER_COLOR), 0, scaled(1.0f));
    if (selected) {
        drawList->AddCircleFilled(center, diameter * 0.24f, ImGui::GetColorU32(CHECK_MARK_COLOR));
    }
    DrawShadowedText(text, item.label, _shadowOffset);
    drawList->PopClipRect();
}

void Panel::drawValue(string_view label, string_view value, Padding padding, bool wrap) {

    const float width = beginItem(padding);

    if (!_visible) {
        endItem();
        return;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float  gap = scaled(VALUE_GAP);
    if (wrap) {
        const float available = a3d::math::max(1.0f, width - padding.left - padding.right);
        const auto  size = [](string_view text, float wrapWidth = 0.0f) {
            return text.empty() ? ImVec2 {}
                                : ImGui::CalcTextSize(text.data(), text.data() + text.size(), false, wrapWidth);
        };
        const float indent = label.empty() || value.empty() ? 0.0f : a3d::math::min(gap, available - 1.0f);
        if (size(label).x + indent + size(value).x > available) {
            const float labelHeight = size(label, available).y;
            const float valueWidth = available - indent;
            const float spacing = label.empty() || value.empty() ? 0.0f : ImGui::GetStyle().ItemSpacing.y;
            const float height = labelHeight + spacing + size(value, valueWidth).y;
            ImGui::Dummy({width, padding.top + height + padding.bottom});
            const ImVec2 origin {position.x + padding.left, position.y + padding.top};
            if (RowVisible(origin.y, height, _shadowOffset)) {
                DrawShadowedText(origin, label, _shadowOffset, available);
                const ImVec2 below {origin.x + indent, origin.y + labelHeight + spacing};
                DrawShadowedText(below, value, _shadowOffset, valueWidth);
            }
            endItem();
            return;
        }
    }

    const float height = ImGui::GetTextLineHeight();
    ImGui::Dummy(ImVec2(width, padding.top + height + padding.bottom));

    if (ImGui::IsItemVisible()) {
        // descenders and their shadows can extend below the font's nominal height
        const ImVec2 origin {position.x + padding.left, position.y + padding.top};
        const float  bottom = origin.y + height + ImGui::GetStyle().ItemSpacing.y + _shadowOffset;
        const ImVec2 limit {position.x + width - padding.right, bottom};
        DrawLabelValue(origin, limit, label, value, gap, _shadowOffset);
    }

    endItem();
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
    const float  textHeight = sectionText.find('\n') == string::npos
                                  ? ImGui::GetTextLineHeight()
                                  : ImGui::CalcTextSize(sectionText.c_str()).y;
    const float  height = padding.top + textHeight + padding.bottom;
    const ImVec2 limit {origin.x + contentWidth, origin.y + textHeight};

    bool hovered = false;
    bool active = false;
    if (expanded) {
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(width, height));
        ImGui::SetCursorScreenPos(origin);
        ImGui::PushID(text.data(), text.data() + text.size());
        const bool pressed = ImGui::InvisibleButton("##section", ImVec2(contentWidth, textHeight));
        hovered = ImGui::IsItemHovered();
        active = ImGui::IsItemActive();
        ImGui::PopID();
        ImGui::EndGroup();

        if (pressed) {
            *expanded = !*expanded;
        }
    }
    else {
        ImGui::Dummy(ImVec2(width, height));
    }

    if (!RowVisible(origin.y, textHeight, _shadowOffset)) {
        endItem();
        return !expanded || *expanded;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    float       labelX = origin.x;
    float       labelRight = limit.x;

    if (expanded) {
        if (hovered || active) {
            const ImU32 fill =
                active ? ImGui::GetColorU32(SECTION_ACTIVE_COLOR) : ImGui::GetColorU32(SECTION_HOVERED_COLOR);
            drawList->AddRectFilled(origin, limit, fill, ImGui::GetStyle().FrameRounding);
        }

        const float radius = scaled(SECTION_ARROW_RADIUS);
        float       arrowX = origin.x + radius;
        if constexpr (RIGHT_ALIGN_SECTION_ARROWS) {
            arrowX = limit.x - radius - _shadowOffset;
            labelRight = arrowX - radius - scaled(4.0f);
        }
        else {
            // leave room for the arrow even with a small content indent
            labelX += a3d::math::max(SnapPixel(scaled(SECTION_INDENT)), 2.0f * radius + scaled(2.0f));
        }

        if (contentWidth >= 2.0f * radius + _shadowOffset) {
            DrawSectionArrow({arrowX, origin.y + textHeight * 0.5f}, radius, *expanded, _shadowOffset);
        }
    }

    const float textY = SnapPixel(origin.y);
    if (!summary.empty() && (!expanded || !*expanded || config.showSummaryWhenExpanded)) {
        const string value {summary};
        const float  valueX = labelRight - ImGui::CalcTextSize(value.c_str()).x;
        if (valueX > labelX + scaled(VALUE_GAP)) {
            DrawShadowedText(ImVec2(SnapPixel(valueX), textY), value, _shadowOffset);
            labelRight = valueX - scaled(VALUE_GAP);
        }
    }

    const bool bold = config.bold.value_or(expanded != nullptr);
    ImFont* titleFont = bold ? static_cast<ImFont*>(ImGui::GetIO().Fonts->UserData) : nullptr;
    if (titleFont) {
        ImGui::PushFont(titleFont, 0.0f);
    }

    const ImVec2 labelPosition {SnapPixel(labelX), textY};
    if (labelX + ImGui::CalcTextSize(sectionText.c_str()).x <= labelRight) {
        DrawShadowedText(labelPosition, sectionText, _shadowOffset);
    }
    else if (labelX < labelRight) {
        drawList->PushClipRect(origin, ImVec2(labelRight, limit.y + _shadowOffset), true);
        DrawShadowedText(labelPosition, sectionText, _shadowOffset);
        drawList->PopClipRect();
    }

    if (titleFont) {
        ImGui::PopFont();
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
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, SUB_OPTION_HOVERED_COLOR);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, SUB_OPTION_ACTIVE_COLOR);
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
    const bool  visible = RowVisible(contentPosition.y, contentHeight, _shadowOffset);

    if (visible && !segmented) {
        drawList->AddRect(ImVec2(contentPosition.x + _shadowOffset, contentPosition.y + _shadowOffset),
                          ImVec2(contentPosition.x + contentWidth + _shadowOffset,
                                 contentPosition.y + contentHeight + _shadowOffset),
                          SHADOW_COLOR, rounding, 0, borderSize);
    }
    else if (visible && segmentIndex == 0) {
        const float  groupWidth = contentWidth + static_cast<float>(_rowItemCount - 1) * _rowItemWidth;
        const ImVec2 groupMaximum {
            contentPosition.x + groupWidth,
            contentPosition.y + contentHeight,
        };

        drawList->AddRect(ImVec2(contentPosition.x + _shadowOffset, contentPosition.y + _shadowOffset),
                          ImVec2(groupMaximum.x + _shadowOffset, groupMaximum.y + _shadowOffset), SHADOW_COLOR,
                          rounding, ImDrawFlags_RoundCornersAll, borderSize);
    }

    bool pressed;

    if (!segmented) {
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, SELECTED_OPTION_COLOR);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, SELECTED_OPTION_HOVERED_COLOR);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, SELECTED_OPTION_ACTIVE_COLOR);
        }

        pressed = ImGui::Button(buttonLabel.c_str(), ImVec2(contentWidth, contentHeight));

        if (selected) {
            ImGui::PopStyleColor(3);
        }
    }
    else {
        ImGui::PushID(buttonLabel.c_str());
        pressed = ImGui::InvisibleButton("##segment", ImVec2(contentWidth, contentHeight));
        ImGui::PopID();
    }

    if (segmented && visible) {
        const bool   hovered = ImGui::IsItemHovered();
        const bool   active = ImGui::IsItemActive();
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

        const ImU32 fillColor =
            selected ? ImGui::GetColorU32(SELECTED_SEGMENT_COLOR) : ImGui::GetColorU32(fillColorIndex);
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

template<typename T>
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

    const bool visible = RowVisible(contentPosition.y, contentHeight, _shadowOffset);
    if (visible && sliderX - gap > contentPosition.x) {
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
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, SLIDER_TRACK_HOVERED_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, SLIDER_TRACK_ACTIVE_COLOR);

    ImGui::PushStyleColor(ImGuiCol_SliderGrab, SLIDER_GRAB_COLOR);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, SLIDER_GRAB_ACTIVE_COLOR);

    ImGui::PushStyleColor(ImGuiCol_Text, TRANSPARENT_COLOR);

    constexpr auto type = same_as<T, float> ? ImGuiDataType_Float : ImGuiDataType_S32;
    const bool changed = ImGui::SliderScalar("##slider", type, &value, &minimum, &maximum, formatText.c_str(),
                                             ImGuiSliderFlags_AlwaysClamp);

    if (visible) {
        const ImVec2 sliderMin = ImGui::GetItemRectMin();
        const ImVec2 sliderMax = ImGui::GetItemRectMax();

        char valueBuffer[64];
        std::snprintf(valueBuffer, sizeof(valueBuffer), formatText.c_str(), value);

        const ImVec2 valueSize = ImGui::CalcTextSize(valueBuffer);

        const ImVec2 valuePosition {
            SnapPixel(sliderMin.x + ((sliderMax.x - sliderMin.x) - valueSize.x) * 0.5f),
            SnapPixel(sliderMin.y + ((sliderMax.y - sliderMin.y) - valueSize.y) * 0.5f),
        };

        const ImVec4 clip {sliderMin.x, sliderMin.y, sliderMax.x,
                           sliderMax.y + ImGui::GetStyle().ItemSpacing.y};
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

        drawList->AddText(valuePosition, INVERTED_SLIDER_TEXT_COLOR, valueBuffer);

        drawList->PopClipRect();
#endif
    }

    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar();
    ImGui::PopID();

    ImGui::EndGroup();

    endItem();

    return changed;
}

namespace {

    // [Private Non-Member Functions]

    bool RowVisible(float top, float height, float shadowOffset) {
        // a segment can draw an outline across the entire row
        // allow for borders, antialiasing and shadows at the scroll edges
        const float left = ImGui::GetWindowPos().x;
        const float edge = ImGui::GetStyle().FrameBorderSize + 1.0f;
        return ImGui::IsRectVisible({left, top - edge},
                                    {left + ImGui::GetWindowWidth(), top + height + edge + shadowOffset});
    }

    bool ChoiceButton(const char*   id,
                      string_view   label,
                      const ImVec2& origin,
                      const ImVec2& limit,
                      ImDrawFlags   corners) {

        ImGui::SetCursorScreenPos(origin);
        ImGui::PushID(label.data(), label.data() + label.size());
        const bool pressed = ImGui::InvisibleButton(id, {limit.x - origin.x, limit.y - origin.y});
        ImGui::PopID();

        if (ImGui::IsItemVisible() && (ImGui::IsItemActive() || ImGui::IsItemHovered())) {
            const auto color = ImGui::IsItemActive() ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered;
            ImGui::GetWindowDrawList()->AddRectFilled(origin, limit, ImGui::GetColorU32(color),
                                                      ImGui::GetStyle().FrameRounding, corners);
        }
        return pressed;
    }

    void DrawSectionArrow(const ImVec2& center, float radius, bool expanded, float shadowOffset) {

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const auto  triangle = [&](float offset, ImU32 color) {
            const float x = SnapPixel(center.x) + offset;
            const float y = SnapPixel(center.y) + offset;
            const float half = radius * 0.75f;

            if (expanded) {
                drawList->AddTriangleFilled({x - radius, y - half}, {x + radius, y - half}, {x, y + half},
                                            color);
            }
            // else { // pointing right
            //     drawList->AddTriangleFilled({x - half, y - radius}, {x + half, y}, {x - half, y + radius},
            //                                 color);
            // }
            else { // pointing left
                drawList->AddTriangleFilled({x + half, y - radius}, {x + half, y + radius}, {x - half, y},
                                            color);
            }
        };

        triangle(shadowOffset, SHADOW_COLOR);
        triangle(0.0f, ImGui::GetColorU32(SECTION_ARROW_COLOR));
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
                          SHADOW_COLOR, textBegin, textEnd, wrapWidth, clip);
        drawList->AddText(font, fontSize, position, TEXT_COLOR, textBegin, textEnd, wrapWidth, clip);
    }

} // namespace

namespace panel {

    void DrawLabelValue(const ImVec2& origin,
                        const ImVec2& limit,
                        string_view   label,
                        string_view   value,
                        float         gap,
                        float         shadowOffset) {

        if (limit.x <= origin.x) {
            return;
        }

        // give the value priority in narrow rows. clip both strings to this item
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

} // namespace panel
} // namespace a3d::ui
