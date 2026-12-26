//
//  OpenGLDrawTimer.h
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_PROFILING_OPENGLDRAWTIMER_H
#define AVARA3D_PROFILING_OPENGLDRAWTIMER_H

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "a3d/render/backend/opengl/GLTypes.h"

namespace a3d {

class OGLDrawTimer {

public:
    // [Internal Types]

    struct Result {
        std::uint64_t            frameIndex;
        std::chrono::nanoseconds time;
    };

    // [Internal Lifecycle Functions]

    explicit OGLDrawTimer(unsigned bufferedFrames);

    OGLDrawTimer(const OGLDrawTimer&)            = delete;
    OGLDrawTimer& operator=(const OGLDrawTimer&) = delete;

    OGLDrawTimer(OGLDrawTimer&& other)            = delete;
    OGLDrawTimer& operator=(OGLDrawTimer&& other) = delete;

    ~OGLDrawTimer();

    // [Internal Member Functions]

    bool                  initialize();
    void                  discardPending();
    std::optional<Result> poll();
    void                  begin(std::uint64_t frameIndex);
    void                  end();

private:
    // [Private Types]

    enum class Mode {
        Disabled,
        DesktopTimeElapsed,
        WebDisjointTimerQuery,
        WebDisjointTimerQueryExt
    };

    // [Private Member Variables]

    Mode                       _mode;
    gl::enum_t                 _queryTarget;
    unsigned                   _bufferSize;
    std::vector<unsigned>      _glQueries;
    std::vector<std::uint64_t> _frameIndices;
    std::size_t                _oldest {0};
    std::size_t                _pending {0};
    bool                       _active      = false;
    bool                       _initialized = false;
};

} // namespace a3d

#endif // AVARA3D_PROFILING_OPENGLDRAWTIMER_H
