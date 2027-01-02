//
//  StatsPanel.h
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_VISUAL_STATSPANEL_H
#define AVARA3D_VISUAL_STATSPANEL_H

#include <vector>

namespace a3d {

/**
 * @brief Configuration types for the built-in runtime statistics panel.
 *
 * Configure the panel with VisualWorld::statsPanelConfig() and show or hide it
 * independently with VisualWorld::statsPanelVisible(). All sections are
 * included and collapsed by default.
 *
 * @code
 * using Kind = a3d::StatsPanel::Section::Kind;
 * world.statsPanelConfig({
 *     .scale = 0.85f,
 *     .sections = {{Kind::Rendering, true}, {Kind::GPUResources, true}, {Kind::Scene}, {Kind::Debug}}
 * });
 * world.statsPanelVisible(true);
 * @endcode
 */
struct StatsPanel {

    // [Public Types]

    /** @brief One collapsible section of the statistics panel. */
    struct Section {

        /** @brief Content available below the frame rate and frame-time plot. */
        enum class Kind {
            Simulation,   ///< Simulation clock, steps and discarded time.
            Rendering,    ///< Rendering times, draw calls and pipeline changes.
            Physics,      ///< Physics step time, bodies, shapes and contacts.
            Application,  ///< Application callback times.
            GPUResources, ///< Graphics memory and GPU resource counts.
            Scene,        ///< Scene graph, meshes, lights and cameras.
            Display,      ///< Viewport, framebuffer, render size, MSAA and VSync.
            System,       ///< Platform, architecture and graphics device.
            Debug         ///< Interactive lighting and debug visualization controls.
        };

        Kind kind {Kind::Simulation};   ///< Content to display.
        bool expanded {false}; ///< Whether to open this section when first added.
    };

    /** @brief Appearance and contents of the built-in statistics panel. */
    struct Config {

        // [Public Member Functions]

        /**
         * @brief Returns the configured section of the requested kind.
         * @throws std::out_of_range if the section is absent.
         */
        Section&       section(Section::Kind kind);

        /**
         * @brief Returns the configured section of the requested kind for reading.
         * @throws std::out_of_range if the section is absent.
         */
        const Section& section(Section::Kind kind) const;

        // [Public Member Variables]

        /** Positive, finite scale applied to the entire panel, including the logo and build information. */
        float                scale {1.0f};

        /**
         * Sections in display order. Each kind may appear at most once.
         * Omitted kinds are hidden. An empty list leaves the header, frame rate
         * and frame-time plot visible when the panel is shown.
         */
        std::vector<Section> sections {
            {Section::Kind::Simulation},  {Section::Kind::Rendering},    {Section::Kind::Physics},
            {Section::Kind::Application}, {Section::Kind::GPUResources}, {Section::Kind::Scene},
            {Section::Kind::Display},     {Section::Kind::System},       {Section::Kind::Debug},
        };
    };
};

} // namespace a3d

#endif // AVARA3D_VISUAL_STATSPANEL_H
