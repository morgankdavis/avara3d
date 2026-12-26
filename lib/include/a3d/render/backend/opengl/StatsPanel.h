//
//  StatsPanel.h
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H
#define AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H

#include <vector>

#include "a3d/profile/FrameStatsHistory.h"
#include "a3d/scene/Scene.h"

struct ImFont;

namespace a3d {

class ImguiContext;
class RenderContext;

class StatsPanel {

public:
    // [Internal Types]

    struct Sections {
        bool simulation {true};
        bool rendering {true};
        bool physics {false};
        bool application {false};
        bool gpuResources {false};
        bool scene {false};
        bool system {false};
    };

    struct PlotSamples {

        void collect(const FrameStatsHistory& history, const Sections& sections, bool gpuTimingAvailable);

        // one entry per completed update for each open section, oldest first. times are in milliseconds
        std::vector<float> frameTime;
        std::vector<float> steps;
        std::vector<float> discardMarkers;
        std::vector<float> physicsStepTime;
        std::vector<float> applicationTime;

        // NaN leaves a gap for skipped frames or pending GPU queries
        std::vector<float> renderTime;
        std::vector<float> prepTime;
        std::vector<float> submitTime;
        std::vector<float> gpuDrawTime; // empty if GPU timing is unavailable
        std::vector<float> panelTime;
        std::vector<float> presentTime;
        std::vector<float> gpuMemoryMiB;
    };

    // [Internal Lifecycle Functions]

    StatsPanel();

    StatsPanel(const StatsPanel&)            = delete;
    StatsPanel& operator=(const StatsPanel&) = delete;

    StatsPanel(StatsPanel&&)            = delete;
    StatsPanel& operator=(StatsPanel&&) = delete;

    ~StatsPanel();

    // [Internal Member Functions]

    void initialize(ImguiContext& context);

    void draw(const RenderContext&     context,
              const Scene&             scene,
              FrameStats&              stats,
              const FrameStatsHistory& statsHistory,
              Scene::DebugOptions      debugOptions,
              bool                     gpuTimingAvailable);

private:
    // [Private Member Variables]

    ImFont* _titleImFont;
    ImFont* _bodyImFont;

    FrameStatsHistory::Averages        _averages {};
    FrameStatsHistory::SteadyTimePoint _nextAverageUpdate {};

    Sections    _sections;
    PlotSamples _plots;
    bool        _refreshPlots {true};
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H
