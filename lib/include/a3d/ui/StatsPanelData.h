//
//  StatsPanelData.h
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_UI_STATSPANELDATA_H
#define AVARA3D_UI_STATSPANELDATA_H

#include <bitset>
#include <vector>

#include "a3d/profile/FrameStatsHistory.h"

namespace a3d {

class VisualWorld;

namespace ui {

    class Panel;

    // One cache per UI context. Panels share the data but own their headings and expansion state.
    class StatsPanelData {

    public:
        // [Internal Types]

        enum Plot { Frame, Simulation, Rendering, Physics, Application, GPUResources, PlotCount };

        struct PlotSamples {
            std::vector<float> frameTime;
            std::vector<float> steps;
            std::vector<float> discardMarkers;
            std::vector<float> physicsStepTime;
            std::vector<float> applicationTime;

            // NaN leaves a gap for skipped frames or pending GPU queries.
            std::vector<float> renderTime;
            std::vector<float> prepTime;
            std::vector<float> submitTime;
            std::vector<float> gpuDrawTime;
            std::vector<float> presentTime;
            std::vector<float> gpuMemoryMiB;
        };

        // [Internal Lifecycle Functions]

        StatsPanelData();

        // [Internal Static Member Functions]

        static StatsPanelData& Current();

        // [Internal Member Functions]

        void beginFrame(VisualWorld* world, const FrameStatsHistory& history, bool gpuTimingAvailable);
        void endFrame();

        VisualWorld&                       world() const;
        bool                               gpuTimingAvailable() const;
        const FrameStats&                  stats() const;
        const FrameStatsHistory::Averages& averages();
        const PlotSamples&                 plots(Plot plot);

        void drawContents(Panel& panel);

    private:
        // [Private Types]

        using PlotMask = std::bitset<PlotCount>;

        // [Private Member Functions]

        void collectPlots(PlotMask mask);

        // [Private Member Variables]

        VisualWorld*             _world;
        const FrameStatsHistory* _history;
        bool                     _gpuTimingAvailable;

        FrameStatsHistory::Averages        _averages;
        FrameStatsHistory::SteadyTimePoint _nextAverageUpdate;
        bool                               _usedAverages;

        PlotSamples _plots;
        PlotMask    _previous;
        PlotMask    _requested;
        bool        _refreshPlots;
    };

} // namespace ui
} // namespace a3d

#endif // AVARA3D_UI_STATSPANELDATA_H
