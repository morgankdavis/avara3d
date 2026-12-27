//
//  Panel.h
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_UI_PANEL_H
#define AVARA3D_UI_PANEL_H

#include <concepts>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace a3d::ui {

/**
 * @brief transient immediate-mode panel for application controls and status
 *
 * Construct a Panel during Application::frameDidBegin(), emit its contents,
 * and allow it to be destroyed before returning from the callback. The id
 * must remain stable between frames so interactive items retain stable
 * identities.
 *
 * Items are arranged in a vertical stack by default. row() arranges the
 * specified number of subsequent items horizontally with equal widths.
 * Finish each row before starting another row or changing indentation.
 * Give interactive controls of the same kind distinct labels within a panel.
 * Rows, sections, tabs and indentation do not create separate identity scopes.
 *
 * @note when migrating from margin, use .padding = {.top = 12.0f, .right = 12.0f}
 * for the previous top-right inset. use designated SectionConfig fields now that
 * the line option has been removed
 *
 * @code
 * a3d::ui::Panel panel("stats", {.anchor = a3d::ui::Panel::Anchor::TopLeft, .scale = 0.75f});
 * if (panel.section("physics", "12 bodies", {.collapsible = true})) {
 *     panel.indent();
 *     panel.value("bodies", "12");
 *     panel.unindent();
 * }
 * @endcode
 */
class Panel {

public:
    // [Public Constants]

    static constexpr float SECTION_INDENT {12.0f}; ///< collapsible title inset and default indent width
    static constexpr bool  BOLD_SECTION_TITLES {true}; ///< use Bold for collapsible titles when available

    // [Public Types]

    /** @brief Viewport corner to which the matching panel corner is anchored. */
    enum class Anchor {
        TopLeft,     ///< Grow down from the upper left.
        TopRight,    ///< Grow down from the upper right.
        BottomLeft,  ///< Grow up from the lower left.
        BottomRight  ///< Grow up from the lower right.
    };

    /** @brief Viewport or item padding in logical UI units. */
    struct Padding {
        float          top {0.0f}; ///< Space at the top.
        float          bottom {0.0f}; ///< Space at the bottom.
        float          left {0.0f}; ///< Space on the left.
        float          right {0.0f}; ///< Space on the right.

        /** @brief Returns zero padding on all sides. */
        static Padding Default() {
            return {};
        }
    };

    /**
     * @brief Placement, local scale and interaction for one panel.
     *
     * Dimensions are in logical UI units. The panel's scale applies to these
     * dimensions, fonts and controls independently of framebuffer pixel density.
     *
     * Padding offsets the panel from the two viewport edges at its anchor.
     * Top anchors grow down to the bottom padding. Bottom anchors grow up to
     * the top padding. Only the anchored side affects horizontal placement.
     *
     * Height follows the contents up to the available space or maxHeight.
     * If space is tight, the anchored edge takes priority, leaving at least
     * four pixels for the panel. interactive panels show a scrollbar on hover
     * when content overflows and keep it visible during a drag. each panel id
     * retains its own scroll position
     */
    struct Options {
        float                width {240.0f}; ///< Panel width before scaling.
        Padding              padding {}; ///< Insets from the viewport edges. Defaults to zero on all sides.
        Anchor               anchor {Anchor::TopRight}; ///< Fixed viewport corner.
        float                scale {1.0f}; ///< Positive multiplier for this panel only.
        bool                 interactive {true}; ///< Set to false to let input pass through the panel.
        std::optional<float> maxHeight {}; ///< Optional positive height limit before scaling.

        /** @brief Returns the same defaults as value-initializing Options. */
        static Options       Default() {
            return {};
        }
    };

    /** @brief One label and its corresponding value in a radioRow(). */
    template<typename T>
    struct RadioOption {
        std::string_view label;
        T                value;
    };

    /** @brief Appearance and expansion behavior of a section heading. */
    struct SectionConfig {
        bool uppercase {false}; ///< Capitalize the heading, leaving the summary unchanged.
        bool collapsible {false}; ///< Allow the user to toggle the section by clicking its heading.
        bool expanded {true}; ///< Initial state when Panel manages expansion.
        bool showSummaryWhenExpanded {false}; ///< Also show the summary while the section is open.
        std::optional<bool> bold {}; ///< when bold titles are enabled, default to bold only for collapsible headings

        /** @brief Returns the default section-heading configuration. */
        static SectionConfig Default() {
            return {};
        }
    };

    /**
     * @brief Presentation and sample order for a single plot.
     *
     * Omitted bounds follow the finite samples. A constant series with both
     * bounds omitted is centered. Values outside the range are clamped.
     * Labels, values and markers are borrowed for the duration of plot().
     */
    struct PlotConfig {
        std::string_view label {}; ///< Left-aligned label above the graph.
        std::string_view value {}; ///< Right-aligned value above the graph, formatted by the caller.
        float            height {34.0f}; ///< Graph height in logical UI units, excluding caption and padding.
        std::optional<float>   minimum {}; ///< Lower bound of the vertical axis.
        std::optional<float>   maximum {}; ///< Upper bound of the vertical axis.
        std::size_t            offset {0}; ///< Index of the leftmost sample, modulo the sample count.
        std::span<const float> markers {}; ///< Positive finite entries mark events in sample storage order.
        bool                   stepped {false}; ///< Hold each value until the next sample.

        /** @brief Returns the default plot configuration. */
        static PlotConfig      Default() {
            return {};
        }
    };

    // [Public Lifecycle Functions]

    /**
     * @brief Begins an immediate-mode panel for the current frame.
     *
     * @p id is used to preserve UI identity between frames and should remain stable.
     * Panel must be created while an A3D UI frame is active, normally from
     * Application::frameDidBegin().
     *
     * @throws std::invalid_argument if @p id is empty, a dimension is non-finite,
     *         any viewport padding is negative, or width, scale or a supplied maxHeight is non-positive.
     * @throws std::logic_error if no active UI context or default A3D UI font is available.
     */
    explicit Panel(std::string_view id, const Options& options = Options::Default());

    Panel(const Panel&)            = delete;
    Panel& operator=(const Panel&) = delete;

    Panel(Panel&&)            = delete;
    Panel& operator=(Panel&&) = delete;

    /** @brief Ends the panel and restores the previous UI style and font. */
    ~Panel();

    // [Public Member Functions]

    /**
     * @brief Draws a heading and returns whether the caller should emit its contents.
     *
     * Plain headings always return true. For a collapsible heading, keep @p text
     * stable and unique within the panel. Panel remembers expansion across frames.
     * Use indent() and unindent() separately to inset the contents if desired.
     *
     * @throws std::invalid_argument if a collapsible heading is empty.
     */
    bool section(std::string_view text,
                 SectionConfig    config  = SectionConfig::Default(),
                 Padding          padding = {4.0f, 2.0f, 0.0f, 0.0f});

    // Deduce the summary so section(text, {}, padding) still selects the original overload.
    /**
     * @brief Adds a right-aligned summary that may change every frame.
     *
     * Collapsible headings hide the summary while expanded unless
     * SectionConfig::showSummaryWhenExpanded is set. Plain headings always show it.
     * Returns whether to emit the contents, just like section() without a summary.
     *
     * @throws std::invalid_argument if a collapsible heading is empty.
     */
    template<std::convertible_to<std::string_view> Summary>
    bool section(std::string_view text,
                 const Summary&   summary,
                 SectionConfig    config  = SectionConfig::Default(),
                 Padding          padding = {4.0f, 2.0f, 0.0f, 0.0f}) {
        return drawSection(text, summary, nullptr, config, padding);
    }

    /**
     * @brief Draws a collapsible heading using the caller's expansion state.
     *
     * Clicking toggles @p expanded. The return value is the updated state.
     * Pass an empty summary to omit it. The collapsible and initiallyExpanded
     * settings are ignored for this overload.
     *
     * @throws std::invalid_argument if the heading is empty.
     */
    bool section(std::string_view text,
                 std::string_view summary,
                 bool&            expanded,
                 SectionConfig    config  = SectionConfig::Default(),
                 Padding          padding = {4.0f, 2.0f, 0.0f, 0.0f});

    /** @brief Draws body text, wrapping it to the available item width. */
    void text(std::string_view text, Padding padding = Padding::Default());

    /**
     * @brief Draws a left-aligned label and a right-aligned value on one line.
     *
     * Either string may be empty. As with plot captions, the label is clipped
     * first when the two strings would overlap.
     */
    void value(std::string_view label, std::string_view value, Padding padding = Padding::Default());

    /**
     * @brief draws a value like value(), wrapping it below the label when the pair would overlap
     */
    void wrappedValue(std::string_view label, std::string_view value, Padding padding = Padding::Default());

    /**
     * @brief Draws equally spaced samples from left to right.
     *
     * The caller owns the history. For a full circular buffer, set offset to the
     * oldest entry. Markers wrap with the samples. Each pixel column shows the
     * range of its finite samples. Columns with no finite samples leave gaps.
     * The label and value share a line above the graph. Omitting both leaves
     * no space for a caption. An empty span still draws the frame and caption,
     * so the caller can supply a value such as "unavailable".
     *
     * @throws std::invalid_argument for a non-positive height, non-finite height or
     *         bounds, non-increasing fixed range, or a non-empty marker span whose
     *         length differs from the sample count.
     */
    void plot(std::span<const float> samples,
              PlotConfig             config  = PlotConfig::Default(),
              Padding                padding = {0.0f, 4.0f, 0.0f, 0.0f});

    /**
     * @brief Inserts vertical space of @p height logical UI units.
     *
     * @throws std::invalid_argument if @p height is negative or non-finite.
     */
    void spacer(float height);

    /**
     * @brief Inset subsequent items from the left by @p width logical UI units.
     *
     * Indents nest and scale with the panel. The right edge stays fixed, so
     * rows and wrapped text use the remaining width. Unclosed levels end
     * with the panel.
     *
     * @throws std::invalid_argument if the width is negative or non-finite.
     * @throws std::logic_error if a row is incomplete.
     */
    void indent(float width = SECTION_INDENT);

    /**
     * @brief Restore the left edge in effect before the most recent indent().
     *
     * @throws std::logic_error if no indent is active in the current scope or a row is incomplete.
     */
    void unindent();

    /**
     * @brief Arranges the next @p itemCount items horizontally with equal widths.
     *
     * @p inset reserves equal space on the left and right of this row in logical UI units
     *
     * @throws std::invalid_argument if @p itemCount is zero or @p inset is negative or non-finite
     * @throws std::logic_error if the previous row is incomplete.
     */
    void row(unsigned itemCount, float inset = 0.0f);

    /**
     * @brief Arranges the next @p itemCount items side by side without gaps.
     *
     * Use button(), option() or subOption() for segments with a shared outline.
     *
     * @p inset reserves equal space on the left and right of the entire row in logical UI units
     *
     * @throws std::invalid_argument if @p itemCount is zero or @p inset is negative or non-finite
     * @throws std::logic_error if the previous row is incomplete.
     */
    void segmentedRow(unsigned itemCount, float inset = 0.0f);

    /**
     * @brief Begins a row of equal-width tabs attached to a shared content frame.
     *
     * Call tab() exactly @p tabCount times, then emit the selected tab's contents
     * using ordinary panel controls. Finish the frame with endTabs(). The optional
     * @p inset applies to both sides of the entire group in logical UI units.
     *
     * @code
     * panel.beginTabs(2);
     * if (panel.tab("Drop", action == Action::Drop)) {
     *     action = Action::Drop;
     * }
     * if (panel.tab("Throw", action == Action::Throw)) {
     *     action = Action::Throw;
     * }
     * if (action == Action::Drop) {
     *     drawDropOptions(panel);
     * }
     * else {
     *     drawThrowOptions(panel);
     * }
     * panel.endTabs();
     * @endcode
     *
     * @throws std::invalid_argument if @p tabCount is zero or @p inset is negative or non-finite.
     * @throws std::logic_error if a row is incomplete or another tab group is open.
     */
    void beginTabs(unsigned tabCount, float inset = 0.0f);

    /**
     * @brief Draws one tab header and reports activation once.
     *
     * The caller owns the selection. Pass true for the current tab and update
     * the selection on activation before drawing the contents of the group.
     *
     * @throws std::invalid_argument if @p label is empty.
     * @throws std::logic_error if no more tab headers are expected.
     */
    bool tab(std::string_view label, bool selected);

    /**
     * @brief Closes the frame around the selected tab's contents.
     *
     * @throws std::logic_error if no group is open, headers or a row are incomplete,
     *         or an indent inside the group has not been closed.
     */
    void endTabs();

    /**
     * @brief Draws a button and reports activation once.
     *
     * @throws std::invalid_argument if @p label is empty.
     */
    bool button(std::string_view label, Padding padding = {2.0f, 0.0f, 0.0f, 0.0f});

    /**
     * @brief Draws a selectable option button and reports activation once.
     *
     * @p selected controls the persistent selected appearance for this frame and
     * is not retained by Panel.
     *
     * @throws std::invalid_argument if @p label is empty.
     */
    bool option(std::string_view label, bool selected, Padding padding = {2.0f, 0.0f, 0.0f, 0.0f});

    /**
     * @brief Draws a visually subordinate selectable option button and reports activation once.
     *
     * @p selected controls the persistent selected appearance for this frame and
     * is not retained by Panel.
     *
     * @throws std::invalid_argument if @p label is empty.
     */
    bool subOption(std::string_view label, bool selected, Padding padding = {2.0f, 0.0f, 0.0f, 0.0f});

    /**
     * @brief Draws a radio button and reports activation of its indicator or label once.
     *
     * The caller supplies @p selected and manages the choice for the group.
     * Use row() for equal-width columns or radioRow() for equal spacing around the choices.
     *
     * @throws std::invalid_argument if @p label is empty.
     */
    bool radio(std::string_view label, bool selected, Padding padding = Padding::Default());

    /**
     * @brief Draws a radio group with equal gaps between choices and at both ends.
     *
     * Each indicator and label stays together. The group fills one panel item after
     * applying @p padding. A single choice is centered. When space is tight, the
     * tab frame keeps its minimum padding and labels are clipped as needed.
     * Supply distinct labels and values.
     * Returns true when the selected value changes.
     *
     * @code
     * panel.radioRow(tool, {{"Move", Tool::Move}, {"Rotate", Tool::Rotate}, {"Scale", Tool::Scale}});
     * @endcode
     *
     * @throws std::invalid_argument if any label is empty.
     */
    template<typename T, std::size_t N>
    bool radioRow(T& value, const RadioOption<T> (&options)[N], Padding padding = Padding::Default()) {
        RadioItem items[N];
        for (std::size_t i = 0; i < N; ++i) {
            items[i] = {options[i].label, options[i].value == value};
        }
        if (const auto changed = drawRadioRow(items, padding)) {
            value = options[*changed].value;
            return true;
        }
        return false;
    }

    /**
     * @brief Draws a floating-point slider and reports whether @p value changed.
     *
     * Use a printf-style @p format for one floating-point value, e.g. @c "%.1fx".
     *
     * The bounds must lie between `-FLT_MAX / 2` and `FLT_MAX / 2`.
     * Long labels are clipped to leave room for the slider.
     *
     * @throws std::invalid_argument if @p label is empty, the bounds exceed
     *         this range, or @p minimum is not less than @p maximum.
     */
    bool slider(std::string_view label,
                float&           value,
                float            minimum,
                float            maximum,
                std::string_view format  = "%.2f",
                Padding          padding = {2.0f, 0.0f, 0.0f, 0.0f});

    /**
     * @brief Draws an integer slider and reports whether @p value changed.
     *
     * Use a printf-style @p format for one signed integer value, e.g. @c "1/%ds".
     *
     * The bounds must lie between `INT_MIN / 2` and `INT_MAX / 2`.
     * Long labels are clipped to leave room for the slider.
     *
     * @throws std::invalid_argument if @p label is empty, the bounds exceed
     *         this range, or @p minimum is not less than @p maximum.
     */
    bool slider(std::string_view label,
                int&             value,
                int              minimum,
                int              maximum,
                std::string_view format  = "%d",
                Padding          padding = {2.0f, 0.0f, 0.0f, 0.0f});

    /**
     * @brief Draws a boolean toggle and reports whether @p value changed.
     *
     * @throws std::invalid_argument if @p label is empty.
     */
    bool toggle(std::string_view label, bool& value, Padding padding = Padding::Default());

    /** @brief Returns whether the pointer hovers the panel. Always false for a non-interactive panel. */
    bool hovered() const;

private:
    // [Private Types]

    struct Tabs {
        unsigned indentDepth {};
        bool     headers {true};
        float    inset {};
        float    left {};
        float    right {};
        float    top {};
        float    bodyTop {};
        float    selectedLeft {};
        float    selectedRight {};
    };

    struct RadioItem {
        std::string_view label;
        bool             selected;
        float            labelWidth {};
        float            labelHeight {};
        float            diameter {};

        void measure(float indicatorDiameter);
    };

    struct RadioMark {
        float x;
        float y;
        float radius;

        void draw() const;
    };

    // [Private Member Functions]

    float scaled(float units) const;
    float availableWidth() const;
    void  pushStyle();
    void  beginScrollbar();
    void  endScrollbar();
    void  popIndent();
    void  beginRow(unsigned itemCount, bool segmented, float inset);
    void  finishTabs();
    float beginItem(Padding& padding) const;
    float beginItem() const;
    void  endItem();
    void  drawValue(std::string_view label, std::string_view value, Padding padding, bool wrap);
    bool  drawSection(std::string_view text,
                      std::string_view summary,
                      bool*            expanded,
                      SectionConfig    config,
                      Padding          padding);
    bool  drawButton(std::string_view label, bool selected, Padding padding, bool subordinate = false);
    bool  drawRadio(const RadioItem& item, float x, float y, float width, std::optional<RadioMark>* mark) const;
    std::optional<std::size_t> drawRadioRow(std::span<RadioItem> items, Padding padding);

    template<typename T>
    bool        drawSlider(std::string_view label,
                           T&               value,
                           T                minimum,
                           T                maximum,
                           std::string_view format,
                           Padding          padding);

    // [Private Member Variables]

    std::string _windowName;
    float       _scale;
    float       _shadowOffset;
    float       _scrollbarInset {};
    int         _styleVarCount {};
    int         _styleColorCount {};
    bool        _interactive;
    bool        _scrollbarVisible {};
    bool        _scrollbarHovered {};
    unsigned    _indentDepth;
    unsigned    _rowItemsRemaining;
    unsigned    _rowItemCount;
    float       _rowItemWidth;
    float       _rowSpacing;
    bool        _segmentedRow;
    bool        _visible;
    bool        _hovered;

    std::optional<Tabs>      _tabs;
    std::optional<RadioMark> _rowRadio;
};

} // namespace a3d::ui

#endif // AVARA3D_UI_PANEL_H
