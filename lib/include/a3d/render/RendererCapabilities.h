//
//  RendererCapabilities.h
//  avara3d
//
//  Created by Morgan Davis on 12/28/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_RENDERERCAPABILITIES_H
#define AVARA3D_RENDER_RENDERERCAPABILITIES_H

namespace a3d {

/** @brief Features available through the renderer attached to a VisualWorld. */
struct RendererCapabilities {
    /** Whether the renderer can draw mesh wireframes. */
    bool wireframeRendering {false};

    /** Whether GPU draw timing is available. Individual frames may still have no result. */
    bool gpuTiming {false};
};

} // namespace a3d

#endif // AVARA3D_RENDER_RENDERERCAPABILITIES_H
