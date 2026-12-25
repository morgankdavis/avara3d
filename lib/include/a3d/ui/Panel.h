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
#include <optional>
#include <string>
#include <string_view>

namespace a3d::ui {

/**
 * @brief Transient immediate-mode overlay panel for application controls and status.
 *
 * Construct a Panel during Application::frameDidBegin(), emit its contents,
 * and allow it to be destroyed before returning from the callback. The id
 * must remain stable between frames so interactive items retain stable
 * identities.
 *
 * Items are arranged in a vertical stack by default. row() arranges the
 * specified number of subsequent items horizontally with equal widths.
 */
class Panel {

public:
    // [Public Types]

    /** @brief Viewport corner to which the matching panel corner is anchored. */
    enum class Anchor {
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight
    };

    /**
     * @brief Placement, local scale and interaction for one panel.
     *
     * Dimensions are in logical UI units. The panel's scale applies to these
     * dimensions, fonts and controls independently of framebuffer pixel density.
     *
     * Height follows the contents up to the available viewport height, leaving
     * room for both margins. Set maxHeight to impose a smaller limit. The minimum
     * displayed height is four pixels. Overflow adds a vertical scrollbar inside
     * the panel width. Interactive panels accept mouse wheel and scrollbar input.
     * Scroll position is retained per panel id.
     */
    struct Options {
        float                width {260.0f}; ///< Panel width before scaling.
        float                margin {12.0f}; ///< Inset from both edges at the anchor.
        Anchor               anchor {Anchor::TopRight}; ///< Fixed viewport corner.
        float                scale {1.0f}; ///< Positive multiplier for this panel only.
        bool                 interactive {true}; ///< Set to false to let input pass through the panel.
        std::optional<float> maxHeight {}; ///< Optional positive height limit before scaling.

        /** @brief Returns the same defaults as value-initializing Options. */
        static Options Default() {
            return {};
        }
    };

    /** @brief Per-item padding in logical UI units. */
    struct Padding {
        float          top {0.0f}; ///< Padding above the item contents.
        float          bottom {0.0f}; ///< Padding below the item contents.
        float          left {0.0f}; ///< Padding to the left of the item contents.
        float          right {0.0f}; ///< Padding to the right of the item contents.

        /** @brief Returns zero padding on all sides. */
        static Padding Default() {
            return {0.0f, 0.0f, 0.0f, 0.0f};
        }
    };

    /** @brief Appearance and expansion behavior of a section heading. */
    struct SectionConfig {
        bool line {true}; ///< Draw a separator line beneath the heading.
        bool uppercase {false}; ///< Capitalize the heading, leaving the summary unchanged.
        bool collapsible {false}; ///< Allow the user to toggle the section by clicking its heading.
        bool initiallyExpanded {true}; ///< Initial state when Panel manages expansion.
        bool showSummaryWhenExpanded {false}; ///< Also show the summary while the section is open.

        /** @brief Returns the default section-heading configuration. */
        static SectionConfig Default() {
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
     *         margin is negative, or width, scale or a supplied maxHeight is non-positive.
     * @throws std::logic_error if no active UI context or default A3D UI font is available.
     */
    explicit Panel(std::string_view id, const Options& options = Options::Default());

    Panel(const Panel&)            = delete;
    Panel& operator=(const Panel&) = delete;

    Panel(Panel&&)            = delete;
    Panel& operator=(Panel&&) = delete;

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
                 Padding          padding = {12.0f, 4.0f, 0.0f, 0.0f});

    // Deduce the summary so section(text, {}, padding) still selects the original overload.
    /**
     * @brief Adds a right-aligned summary that may change every frame.
     *
     * Collapsible headings hide the summary while expanded unless
     * SectionConfig::showSummaryWhenExpanded is set. Plain headings always show it.
     */
    template <std::convertible_to<std::string_view> Summary>
    bool section(std::string_view text,
                 const Summary&   summary,
                 SectionConfig    config  = SectionConfig::Default(),
                 Padding          padding = {12.0f, 4.0f, 0.0f, 0.0f}) {
        return drawSection(text, summary, nullptr, config, padding);
    }

    /**
     * @brief Draws a collapsible heading using the caller's expansion state.
     *
     * Clicking toggles @p expanded. The return value is the updated state.
     * Pass an empty summary to omit it. The collapsible and initiallyExpanded
     * settings are ignored for this overload.
     */
    bool section(std::string_view text,
                 std::string_view summary,
                 bool&            expanded,
                 SectionConfig    config  = SectionConfig::Default(),
                 Padding          padding = {12.0f, 4.0f, 0.0f, 0.0f});

    /** @brief Draws body text, wrapping it to the available item width. */
    void text(std::string_view text, Padding padding = Padding::Default());

    /** @brief Draws a left-aligned label and right-aligned textual value. */
    void value(std::string_view label, std::string_view value, Padding padding = Padding::Default());

    /**
     * @brief Inserts vertical space of @p height logical UI units.
     *
     * @throws std::invalid_argument if @p height is negative.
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
    void indent(float width = 12.0f);

    /**
     * @brief Restore the left edge in effect before the most recent indent().
     *
     * @throws std::logic_error if no indent is active or a row is incomplete.
     */
    void unindent();

    /**
     * @brief Arranges the next @p itemCount items horizontally with equal widths.
     *
     * @throws std::invalid_argument if @p itemCount is zero.
     * @throws std::logic_error if the previous row is incomplete.
     */
    void row(unsigned itemCount);

    /**
     * @brief Arranges the next @p itemCount items as a contiguous horizontal segmented row.
     *
     * @throws std::invalid_argument if @p itemCount is zero.
     * @throws std::logic_error if the previous row is incomplete.
     */
    void segmentedRow(unsigned itemCount);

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
     * @brief Draws a floating-point slider and reports whether @p value changed.
     *
     * @throws std::invalid_argument if @p label is empty or the range is not increasing.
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
     * @throws std::invalid_argument if @p label is empty or @p minimum is not less than @p maximum.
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
    // [Private Member Functions]

    float       scaled(float units) const;
    float       availableWidth() const;
    void        popIndent();
    float       beginItem(Padding& padding) const;
    float       beginItem() const;
    void        endItem();
    bool        drawSection(std::string_view text,
                            std::string_view summary,
                            bool*            expanded,
                            SectionConfig    config,
                            Padding          padding);
    bool        drawButton(std::string_view label,
                           bool             selected,
                           Padding          padding,
                           float            heightAdjustment = 0.0f,
                           float            textYOffset      = 0.0f);

    // [Private Member Variables]

    std::string _windowName;
    float       _scale;
    float       _shadowOffset;
    float       _scrollbarGap;
    bool        _interactive;
    unsigned    _indentDepth;
    unsigned    _rowItemsRemaining;
    unsigned    _rowItemCount;
    float       _rowItemWidth;
    float       _rowSpacing;
    bool        _segmentedRow;
    bool        _visible;
    bool        _hovered;
};

} // namespace a3d::ui

#endif // AVARA3D_UI_PANEL_H
