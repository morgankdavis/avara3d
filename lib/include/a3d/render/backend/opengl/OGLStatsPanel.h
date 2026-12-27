//
//  OGLStatsPanel.h
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLSTATSPANEL_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLSTATSPANEL_H

struct ImFont;

namespace a3d {

class ImguiContext;

class OGLStatsPanel {

public:
    // [Internal Lifecycle Functions]

    OGLStatsPanel();

    OGLStatsPanel(const OGLStatsPanel&)            = delete;
    OGLStatsPanel& operator=(const OGLStatsPanel&) = delete;

    OGLStatsPanel(OGLStatsPanel&&)            = delete;
    OGLStatsPanel& operator=(OGLStatsPanel&&) = delete;

    ~OGLStatsPanel();

    // [Internal Member Functions]

    void initialize(ImguiContext& context);

    void draw();

private:
    // [Private Member Variables]

    ImFont* _titleImFont;
    ImFont* _bodyImFont;
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLSTATSPANEL_H
