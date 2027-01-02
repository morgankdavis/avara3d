//
//  Section.h
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_UI_SECTION_H
#define AVARA3D_UI_SECTION_H

namespace a3d::ui {

class Panel;

/**
 * @brief Reusable contents for an application Panel or the built-in statistics panel.
 *
 * Draw during an active A3D UI frame. Each section uses that frame's VisualWorld,
 * independently of the built-in panel's visibility and configuration. Counters
 * describe the last completed render. Plots and averages use the shared history.
 * Debug controls edit the live world.
 *
 * The caller owns the heading, expansion state and indentation.
 * @code
 * if (panel.section("physics", {.collapsible = true})) {
 *     panel.indent();
 *     a3d::ui::Section::Physics::Draw(panel);
 *     panel.unindent();
 * }
 * @endcode
 */
namespace Section {

    /** @brief Simulation clock and fixed-step statistics. */
    struct Simulation {
        /** @brief Draws simulation progress, stepping and discarded time. */
        static void Draw(Panel& panel);
    };

    /** @brief Rendering performance. */
    struct Rendering {
        /** @brief Draws render timings, draw calls and pipeline counters. */
        static void Draw(Panel& panel);
    };

    /** @brief Physics performance and inventory. */
    struct Physics {
        /** @brief Draws step time, body, shape and contact counts. */
        static void Draw(Panel& panel);
    };

    /** @brief Time spent in application callbacks. */
    struct Application {
        /** @brief Draws the total and individual callback times. */
        static void Draw(Panel& panel);
    };

    /** @brief Graphics resources and memory. */
    struct GPUResources {
        /** @brief Draws memory use, resource counts and per-frame activity. */
        static void Draw(Panel& panel);
    };

    /** @brief Scene inventory. */
    struct Scene {
        /** @brief Draws node, mesh, light and camera counts. */
        static void Draw(Panel& panel);
    };

    /** @brief Display dimensions and settings. */
    struct Display {
        /** @brief Draws viewport size and scale, framebuffer and render sizes, MSAA and VSync. */
        static void Draw(Panel& panel);
    };

    /** @brief Platform and graphics device information. */
    struct System {
        /** @brief Draws platform, architecture, renderer and GPU information. */
        static void Draw(Panel& panel);
    };

    /** @brief Interactive controls for the active VisualWorld. */
    struct Debug {
        /** @brief Draws default lighting and mesh and physics visualization controls. */
        static void Draw(Panel& panel);
    };

} // namespace Section
} // namespace a3d::ui

#endif // AVARA3D_UI_SECTION_H
