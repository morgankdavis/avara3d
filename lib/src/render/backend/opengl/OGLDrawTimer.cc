//
//  OpenGLDrawTimer.cc
//  avara3d
//
//  Created by Morgan Davis on 12/24/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLDrawTimer.h"

#if defined(A3D_GL_WEB)
    #include <emscripten/html5_webgl.h>
#endif

#include "a3d/Assert.h"
#include "a3d/Math.h"
#include "a3d/log/Log.h"
#include "a3d/render/backend/opengl/gl.h"

using namespace std;

namespace a3d {
namespace {

    // [Private Non-Member Prototypes]

    unsigned MinBufferSize(unsigned bufferedFrames);

} // namespace

// [Internal Lifecycle Functions]

OGLDrawTimer::OGLDrawTimer(unsigned bufferedFrames):
    _mode {Mode::Disabled},
    _queryTarget {},
    _bufferSize(MinBufferSize(bufferedFrames)),
    _glQueries(_bufferSize),
    _frameIndices(_bufferSize),
    _oldest {0},
    _pending {0},
    _active {false},
    _initialized {false} {}

OGLDrawTimer::~OGLDrawTimer() {
    // ! requires a current GL context !
    if (_mode != Mode::Disabled && !_glQueries.empty()) {
#if defined(A3D_GL_WEB)
        if (_mode == Mode::WebDisjointTimerQueryExt) {
            glDeleteQueriesEXT(_bufferSize, _glQueries.data());
            return;
        }
#endif
        glDeleteQueries(_bufferSize, _glQueries.data());
    }
}

// [Internal Member Functions]

bool OGLDrawTimer::initialize() {
    if (_initialized) {
        return _mode != Mode::Disabled;
    }

#if defined(A3D_GL_DESKTOP)
    // TODO: check context?
    _mode = Mode::DesktopTimeElapsed;
    _queryTarget = GL_TIME_ELAPSED;
#elif defined(A3D_GL_WEB)
    // check for EXT_disjoint_timer_query_webgl2 extension
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx = emscripten_webgl_get_current_context();
    if (ctx) {
        bool queryAvailable = emscripten_webgl_enable_extension(ctx, "EXT_disjoint_timer_query_webgl2");
        if (queryAvailable) {
            _mode = Mode::WebDisjointTimerQuery;
            _queryTarget = GL_TIME_ELAPSED_EXT;
        }
        else {
            queryAvailable = emscripten_webgl_enable_extension(ctx, "EXT_disjoint_timer_query");
            if (queryAvailable) {
                _mode = Mode::WebDisjointTimerQueryExt;
                _queryTarget = GL_TIME_ELAPSED_EXT;
            }
            else {
                log::w()("WebGL timer query extensions are not available.");
            }
        }
    }
#elif defined(A3D_GL_ES)
    // Native GLES timer-query extension loading is separate from the WebGL path.
    _mode = Mode::Disabled;
#endif

    if (_mode != Mode::Disabled) {
#if defined(A3D_GL_WEB)
        if (_mode == Mode::WebDisjointTimerQueryExt) {
            glGenQueriesEXT(_bufferSize, _glQueries.data());
        }
        else
#endif
            glGenQueries(_bufferSize, _glQueries.data());
    }

    _initialized = true;

    return _mode != Mode::Disabled;
}

void OGLDrawTimer::discardPending() {
    A3D_ASSERT(!_active);
    _pending = 0;
}

optional<OGLDrawTimer::Result> OGLDrawTimer::poll() {
    A3D_ASSERT(_initialized);
    A3D_ASSERT(!_active);

    if (_pending == 0) {
        return nullopt;
    }

    GLuint64 ns = 0;
#if defined(A3D_GL_DESKTOP)
    const auto query = _glQueries[_oldest];
    GLint available = 0;
    glGetQueryObjectiv(query, GL_QUERY_RESULT_AVAILABLE, &available);
    if (!available) {
        return nullopt;
    }

    glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
#elif defined(A3D_GL_WEB)
    GLboolean disjoint = GL_FALSE;
    glGetBooleanv(GL_GPU_DISJOINT_EXT, &disjoint);
    if (disjoint) {
        _pending = 0;
        return nullopt;
    }

    const auto query = _glQueries[_oldest];
    const bool useExt = _mode == Mode::WebDisjointTimerQueryExt;
    GLuint available = 0;
    if (useExt) {
        glGetQueryObjectuivEXT(query, GL_QUERY_RESULT_AVAILABLE_EXT, &available);
    }
    else {
        glGetQueryObjectuiv(query, GL_QUERY_RESULT_AVAILABLE, &available);
    }

    if (!available) {
        return nullopt;
    }

    glGetQueryObjectui64vEXT(query, useExt ? GL_QUERY_RESULT_EXT : GL_QUERY_RESULT, &ns);
#else
    return nullopt;
#endif

    const auto time = chrono::nanoseconds {static_cast<chrono::nanoseconds::rep>(ns)};
    const Result result {_frameIndices[_oldest], time};
    _oldest = (_oldest + 1) % _bufferSize;
    --_pending;
    return result;
}

void OGLDrawTimer::begin(uint64_t frameIndex) {
    A3D_ASSERT(_initialized);
    A3D_ASSERT(!_active);

    // skip timing this frame if the GPU still owns every slot
    if (_mode == Mode::Disabled || _pending == _bufferSize) {
        return;
    }

    const size_t write = (_oldest + _pending) % _bufferSize;
    _frameIndices[write] = frameIndex;

#if defined(A3D_GL_WEB)
    if (_mode == Mode::WebDisjointTimerQueryExt) {
        glBeginQueryEXT(_queryTarget, _glQueries[write]);
    }
    else
#endif
        glBeginQuery(_queryTarget, _glQueries[write]);
    _active = true;
}

void OGLDrawTimer::end() {
    A3D_ASSERT(_initialized);
    if (!_active) {
        return;
    }

#if defined(A3D_GL_WEB)
    if (_mode == Mode::WebDisjointTimerQueryExt) {
        glEndQueryEXT(_queryTarget);
    }
    else
#endif
        glEndQuery(_queryTarget);

    ++_pending;
    _active = false;
}

namespace {

    // [Private Non-Member Functions]

    unsigned MinBufferSize(unsigned bufferedFrames) {
#if defined(A3D_GL_WEB)
        return math::max(unsigned(8), bufferedFrames);
#else
        return math::max(unsigned(2), bufferedFrames);
#endif
    }

} // namespace
} // namespace a3d
