//
//  StatsPanel.h
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H
#define AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H

#include "a3d/scene/Scene.h"

struct ImFont;

namespace a3d {

struct FrameStats;

class FrameStatsHistory;
class ImguiContext;
class RenderContext;

class StatsPanel {

public:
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
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_STATSPANEL_H
