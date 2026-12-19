//
//  OGLRenderer.cc
//  avara3d
//
//  Created by Morgan Davis on 4/24/18.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLRenderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

#include "a3d/render/backend/opengl/gl.h" // must be before imgui_impl_opengl3.h

#include <imgui/backends/imgui_impl_opengl3.h>

#ifdef A3D_GL_WEB
    #include <emscripten/html5_webgl.h>
#endif

#include "a3d/Assert.h"
#include "a3d/Buffer.h"
#include "a3d/Color.h"
#include "a3d/CubeImage.h"
#include "a3d/log/Log.h"
#include "a3d/Image.h"
#include "a3d/Math.h"
#include "a3d/mesh/MeshElement.h"
#include "a3d/mesh/VertexAccess.h"
#include "a3d/mesh/VertexLayoutDesc.h"
#include "a3d/profile/FrameStats.h"
#include "a3d/profile/FrameStatsHistory.h"
#include "a3d/profile/Profile.h"
#include "a3d/profile/Profiler.h"
#include "a3d/render/RenderEnvironment.h"
#include "a3d/render/RenderPacket.h"
#include "a3d/render/backend/opengl/OGLResourceCache.h"
#include "a3d/render/backend/opengl/GLSLProgram.h"
#include "a3d/render/context/RenderContext.h"
#include "a3d/scene/Node.h"
#include "a3d/scene/Scene.h"
#include "a3d/util/Enum.h"
#include "a3d/util/Flow.h"
#include "a3d/visual/light/AmbientLight.h"
#include "a3d/visual/light/DirectionalLight.h"
#include "a3d/visual/light/PointLight.h"
#include "a3d/visual/light/SpotLight.h"
#include "a3d/visual/material/Material.h"
#include "a3d/visual/material/Texture.h"
#include "a3d/visual/material/TextureBinding.h"

#define A3D_GL_CHECK()                                                                                         \
    do {                                                                                                       \
        GLenum err;                                                                                            \
        while ((err = glGetError()) != GL_NO_ERROR) {                                                          \
            log::e()("GL error 0x{:X}", err);                                                                  \
        }                                                                                                      \
    } while (0);

using namespace a3d::math;
using namespace std;

namespace a3d {
namespace {

    // [Private Constants]

    constexpr std::size_t MAX_AMBIENT_LIGHTS {16};
    constexpr std::size_t MAX_DIRECTIONAL_LIGHTS {16};
    constexpr std::size_t MAX_POINT_LIGHTS {128};
    constexpr std::size_t MAX_SPOT_LIGHTS {64};

    const GLuint ENV_BINDING_POINT {0};

    constexpr bool ENABLE_GPU_TIMING {true};
    // ring buffer size for GL timing queries
    const unsigned DRAW_TIMER_BUFFER_SIZE {4};

    constexpr gl::uint_t IMGUI_VERTEX_BUFFER_ALLOCATION_ID {1};
    constexpr gl::uint_t IMGUI_INDEX_BUFFER_ALLOCATION_ID {2};
    constexpr gl::uint_t IMGUI_TEXTURE_ALLOCATION_ID {3};

    // [Private Types]

    enum class MaterialContentsType : unsigned {
        None = 0,
        Color = 1,
        Texture = 2
    };

    static_assert(sizeof(vec4) == 16);
    static_assert(sizeof(vec3) == 12);

    struct AmbientLightGLSLStruct {
        vec4 color;
    };

    static_assert(sizeof(AmbientLightGLSLStruct) == 16);

    struct DirectionalLightGLSLStruct {
        vec4 color;
        vec3 direction_eye;
        f32  intensity;
    };

    static_assert(sizeof(DirectionalLightGLSLStruct) == 32);

    struct PointLightGLSLStruct {
        vec4 color;
        vec3 position_eye;
        f32  intensity;
        f32  constantAttenuation;
        f32  linearAttenuation;
        f32  quadraticAttenuation;
        f32  _pad_0_;
    };

    static_assert(sizeof(PointLightGLSLStruct) == 48);

    struct SpotLightGLSLStruct {
        vec4     color;
        vec3     position_eye;
        f32      intensity;
        vec3     direction_eye;
        f32      _pad_0_;
        f32      innerAngleCos;
        f32      outerAngleCos;
        uint32_t featheringMode;
        f32      constantAttenuation;
        f32      linearAttenuation;
        f32      quadraticAttenuation;
        f32      _pad_1_;
        f32      _pad_2_;
    };

    static_assert(sizeof(SpotLightGLSLStruct) == 80);

    enum class SurfaceType : uint32_t {
        None = 0,
        Plane = 1,
        Sphere = 2
    };

    struct SurfaceGLSLStruct {
        uint32_t type;
        f32      planeHeight;
        f32      _pad_0_;
        f32      _pad_1_;
        vec3     sphereCenter;
        f32      sphereRadius;
    };

    static_assert(sizeof(SurfaceGLSLStruct) == 32);

    struct FogGLSLStruct {
        vec4     color;
        f32      startDistance;
        f32      endDistance;
        f32      transitionExponent;
        uint32_t enabled;
    };

    static_assert(sizeof(FogGLSLStruct) == 32);

    struct AtmosphereHazeGLSLStruct {
        vec4     color;
        f32      density;
        uint32_t enabled;
        f32      _pad_0_;
        f32      _pad_1_;
    };

    static_assert(sizeof(AtmosphereHazeGLSLStruct) == 32);

    struct AtmosphereLimbGlowGLSLStruct {
        vec4     color;
        f32      intensity;
        uint32_t enabled;
        f32      _pad_0_;
        f32      _pad_1_;
    };

    static_assert(sizeof(AtmosphereLimbGlowGLSLStruct) == 32);

    struct AtmosphereGLSLStruct {
        f32                          scaleHeight;
        uint32_t                     enabled;
        f32                          _pad_0_;
        f32                          _pad_1_;
        AtmosphereHazeGLSLStruct     haze;
        AtmosphereLimbGlowGLSLStruct limbGlow;
    };

    static_assert(sizeof(AtmosphereGLSLStruct) == 80);

    struct EnvironmentBlock {
        uint32_t                   defaultLightingEnabled;
        uint32_t                   _pad0_[3];
        uint32_t                   numAmbientLights;
        uint32_t                   _pad1_[3];
        AmbientLightGLSLStruct     ambientLights[MAX_AMBIENT_LIGHTS];
        uint32_t                   numDirectionalLights;
        uint32_t                   _pad2_[3];
        DirectionalLightGLSLStruct directionalLights[MAX_DIRECTIONAL_LIGHTS];
        uint32_t                   numPointLights;
        uint32_t                   _pad3_[3];
        PointLightGLSLStruct       pointLights[MAX_POINT_LIGHTS];
        uint32_t                   numSpotLights;
        uint32_t                   _pad4_[3];
        SpotLightGLSLStruct        spotLights[MAX_SPOT_LIGHTS];
        FogGLSLStruct              fog;
        vec3                       viewPosition_world; // TODO: move this out to a new ViewBlock
        f32                        contrast;
        SurfaceGLSLStruct          surface;
        AtmosphereGLSLStruct       atmosphere;
    };

    static_assert(offsetof(EnvironmentBlock, fog) == 12112);
    static_assert(offsetof(EnvironmentBlock, viewPosition_world) == 12144);
    static_assert(offsetof(EnvironmentBlock, contrast) == 12156);
    static_assert(offsetof(EnvironmentBlock, surface) == 12160);
    static_assert(offsetof(EnvironmentBlock, atmosphere) == 12192);
    static_assert(sizeof(EnvironmentBlock) == 12272);

    // [Private Non-Member Prototypes]

    void LogGLInfo();

    void UploadDrawUniforms(const DrawItem& item, GLSLProgram& program);

    void UploadEnvironmentUniforms(GLuint                   glEnvironmentUBO,
                                   const RenderEnvironment& environment,
                                   const math::mat4&        view,
                                   float                    contrast);

    void ApplyBlendFunction(Material::BlendFunction func);

    GLenum GLDepthFuncFromDepthFunc(DepthFunc func);

} // namespace

#ifdef A3D_GL_WEB
// WebGL's default framebuffer stores shader output as-is. An sRGB attachment gives
// the scene the same linear blending and shadow precision as desktop OpenGL.
struct OGLRenderer::WebSceneTarget {

    using Namespace = OGLMemoryTracker::ObjectNamespace;

    OGLMemoryTracker& memory;
    GLSLProgram       presentProgram {"present"};
    GLsizei           width {};
    GLsizei           height {};
    GLsizei           samples {};
    GLuint            framebuffer {};
    GLuint            colorTexture {};
    GLuint            msaaFramebuffer {};
    GLuint            msaaColor {};
    GLuint            depthStencil {};

    WebSceneTarget(OGLMemoryTracker& tracker, RenderContext::Antialiasing aa): memory {tracker} {
        GLint maxSamples = 0;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        samples = std::min(static_cast<GLsizei>(aa), maxSamples);
    }

    WebSceneTarget(const WebSceneTarget&)            = delete;
    WebSceneTarget& operator=(const WebSceneTarget&) = delete;

    ~WebSceneTarget() {
        release();
    }

    void release() {
        if (!framebuffer) {
            return;
        }
        memory.removeAllocation({Namespace::Texture, colorTexture});
        memory.removeAllocation({Namespace::Renderbuffer, depthStencil});
        memory.removeAllocation({Namespace::Renderbuffer, msaaColor});
        glDeleteTextures(1, &colorTexture);
        glDeleteRenderbuffers(1, &depthStencil);
        glDeleteRenderbuffers(1, &msaaColor);
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteFramebuffers(1, &msaaFramebuffer);
        colorTexture = depthStencil = msaaColor = framebuffer = msaaFramebuffer = 0;
    }

    bool allocate() {
        const uint64_t bytes = static_cast<uint64_t>(width) * height * 4;
        const auto track = [&](Namespace type, GLuint id, GLint count) {
            memory.setAllocation({type, id}, OGLMemoryTracker::Source::A3D,
                                 OGLMemoryTracker::Category::RenderTarget, bytes * std::max(1, count));
        };

        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glGenTextures(1, &colorTexture);
        glBindTexture(GL_TEXTURE_2D, colorTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        track(Namespace::Texture, colorTexture, 1);

        const auto attach = [&](GLuint& id, GLenum format, GLenum attachment) {
            glGenRenderbuffers(1, &id);
            glBindRenderbuffer(GL_RENDERBUFFER, id);
            if (samples > 0) {
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, width, height);
            }
            else {
                glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
            }
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, id);
            GLint actualSamples = 0;
            glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &actualSamples);
            track(Namespace::Renderbuffer, id, actualSamples);
        };

        if (samples > 0) {
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                return false;
            }
            glGenFramebuffers(1, &msaaFramebuffer);
            glBindFramebuffer(GL_FRAMEBUFFER, msaaFramebuffer);
            attach(msaaColor, GL_SRGB8_ALPHA8, GL_COLOR_ATTACHMENT0);
        }
        attach(depthStencil, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL_ATTACHMENT);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }

    void bind(GLsizei w, GLsizei h) {
        if (w == width && h == height) {
            glBindFramebuffer(GL_FRAMEBUFFER, msaaFramebuffer ? msaaFramebuffer : framebuffer);
            return;
        }

        release();
        width = w;
        height = h;
        if (!width || !height) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return;
        }
        // allocate() leaves the scene framebuffer bound.
        if (allocate()) {
            return;
        }
        if (samples > 0) {
            log::w()("WebGL scene framebuffer incomplete with MSAA. Retrying without MSAA.");
            release();
            samples = 0;
            if (allocate()) {
                return;
            }
        }
        release();
        width = height = 0;
        throw runtime_error("Couldn't create the WebGL sRGB scene framebuffer.");
    }

    void present(GLuint canvas, GLuint vao) {
        if (!framebuffer) {
            return;
        }
        glDisable(GL_SCISSOR_TEST);
        if (msaaFramebuffer) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFramebuffer);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
            glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, canvas);
        glViewport(0, 0, width, height);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        presentProgram.use();
        presentProgram.bindTexture("sceneColor", GL_TEXTURE_2D, GL_TEXTURE0, colorTexture, 0, 0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
};
#endif

// [Private Static Members]

bool OGLRenderer::InitGL(GLGetProcAddress getProcAddress) {
    static bool initialized = false;
    if (initialized) {
        return true;
    }

#ifdef A3D_GL_DESKTOP
    if (!getProcAddress) {
        // log error, return false
        log::e()("getProcAddress is null.");
        return false;
    }

    int status = gladLoadGLLoader((GLADloadproc) getProcAddress);
    if (status == 0) {
        // log "Failed to initialize GLAD"
        log::e()("gladLoadGLLoader");
        return false;
    }
#elif A3D_GL_WEB
    (void) getProcAddress; // shut up!
#else
    #error "No OpenGL function loader defined for this platform."
#endif

    initialized = true;

    LogGLInfo();

    return true;
}

// [Internal Lifecycle Functions]

OGLRenderer::OGLRenderer():
    Renderer {},
    _isInitialized {false},
    _glCapabilities {},
    _capabilities {},
    _glEnvironmentUBO {0},
    _skyboxProgram {nullptr},
    _groundProgram {nullptr},
    _defaultProgram {nullptr},
    _wireframeProgram {nullptr},
    _linesProgram {nullptr},
    _skyboxGeometry {},
    _resourceCache {_memoryTracker},
    _state {},
    _boundElement {},
    _fullscreenTriangleVao {},
    _debugLines {_memoryTracker},
    _imguiContext {},
    _statsOverlay {},
    _drawTimer {DRAW_TIMER_BUFFER_SIZE} {}

OGLRenderer::~OGLRenderer() {
    log::d()("Destroying OpenGLRenderer {:p}", static_cast<void*>(this));

    if (_fullscreenTriangleVao != 0) {
        glDeleteVertexArrays(1, &_fullscreenTriangleVao);
    }

    if (_glEnvironmentUBO != 0) {
        _memoryTracker.removeAllocation({
            OGLMemoryTracker::ObjectNamespace::Buffer,
            _glEnvironmentUBO,
        });

        glDeleteBuffers(1, &_glEnvironmentUBO);
    }

    _debugLines.destroy();

    _imguiContext.shutdown();
    _memoryTracker.clearSource(OGLMemoryTracker::Source::ImGui);
}

// [Renderer Internal Member Functions]

bool OGLRenderer::initialize(const RenderContext& context) {
    log::i();

#ifdef A3D_GL_DESKTOP
    _glCapabilities.polygonMode = true;
#elif defined(A3D_GL_WEB)
    _webSceneTarget = make_unique<WebSceneTarget>(_memoryTracker, context.antialiasing());
    const auto webGLContext = emscripten_webgl_get_current_context();
    log::i()("WebGL context handle: {}", webGLContext);
    if (webGLContext) {
        char*      extensions = emscripten_webgl_get_supported_extensions();
        const bool advertised = extensions && std::strstr(extensions, "WEBGL_polygon_mode");
        log::i()("WEBGL_polygon_mode advertised: {}", advertised ? "yes" : "no");
        _glCapabilities.polygonMode = emscripten_webgl_enable_WEBGL_polygon_mode(webGLContext);
        log::i()("WEBGL_polygon_mode enabled: {}", _glCapabilities.polygonMode ? "yes" : "no");
        std::free(extensions);
    }
    else {
        _glCapabilities.polygonMode = false;
        log::w()("No current Emscripten WebGL context.");
    }
#elif defined(A3D_GL_ES)
    _glCapabilities.polygonMode = false;
#endif
    _capabilities.wireframeRendering = _glCapabilities.polygonMode;

    _skyboxProgram = make_unique<GLSLProgram>("skybox");
    _groundProgram = make_unique<GLSLProgram>("ground");
    _defaultProgram = make_unique<GLSLProgram>("default");
    if (_capabilities.wireframeRendering) {
        _wireframeProgram = make_unique<GLSLProgram>("wireframe");
    }
    _linesProgram = make_unique<GLSLProgram>("lines");

    glGenVertexArrays(1, &_fullscreenTriangleVao);

    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &maxSize);
    A3D_ASSERT(sizeof(EnvironmentBlock) <= (size_t) maxSize);

    glGenBuffers(1, &_glEnvironmentUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, _glEnvironmentUBO);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(EnvironmentBlock), nullptr, GL_DYNAMIC_DRAW);

    _memoryTracker.setAllocation(
        {
            OGLMemoryTracker::ObjectNamespace::Buffer,
            _glEnvironmentUBO,
        },
        OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::UniformBuffer, sizeof(EnvironmentBlock));

    glBindBufferBase(GL_UNIFORM_BUFFER, ENV_BINDING_POINT, _glEnvironmentUBO);

    _skyboxGeometry.emplace(1.0f, 1.0f, 1.0f);

    // TODO: do something better
    auto bindBlock = [&](GLuint program, const char* blockName) {
        GLuint idx = glGetUniformBlockIndex(program, blockName);
        if (idx == GL_INVALID_INDEX) {
            return; // program doesn't have the block
        }
        glUniformBlockBinding(program, idx, ENV_BINDING_POINT);
    };
    bindBlock(_skyboxProgram->glID(), "EnvironmentBlock");
    bindBlock(_defaultProgram->glID(), "EnvironmentBlock");
    bindBlock(_groundProgram->glID(), "EnvironmentBlock");
    if (_wireframeProgram) {
        bindBlock(_wireframeProgram->glID(), "EnvironmentBlock");
    }

    _glCapabilities.drawTimer = ENABLE_GPU_TIMING && _drawTimer.initialize();
    _capabilities.gpuTiming = _glCapabilities.drawTimer;

    _imguiContext.startup(context);
    _statsOverlay.initialize(_imguiContext);

    _isInitialized = true;

    return true;
}

bool OGLRenderer::isInitialized() const {
    return _isInitialized;
}

const Renderer::Capabilities& OGLRenderer::capabilities() const {
    return _capabilities;
}

void OGLRenderer::beginFrame(const Scene&               scene,
                             const RenderContext&       context,
                             const Scene::DebugOptions& debugOptions,
                             FrameStats&                stats,
                             Profiler&                  profiler) {

    _resourceCache.releaseExpiredTextures();

    if (_glCapabilities.drawTimer) {
        _drawTimer.begin();
    }

    _state = {};
    _state.pipelineId = INVALID_PIPELINE_ID;
    _state.program = 0;
    _state.material = nullptr;

    _boundElement = {};

    const auto fbSize = context.framebufferSize();
    glViewport(0, 0, static_cast<GLsizei>(fbSize.x), static_cast<GLsizei>(fbSize.y));

    _imguiContext.beginFrame(context);
}

void OGLRenderer::endFrame(const Scene&               scene,
                           const RenderContext&       context,
                           const Scene::DebugOptions& debugOptions,
                           FrameStats&                stats,
                           Profiler&                  profiler,
                           const FrameStatsHistory&   statsHistory) {

    // give the overlay the latest completed memory snapshot
    stats.renderMemory = _memoryTracker.stats();

    _statsOverlay.draw(context, scene, stats, statsHistory, debugOptions, _capabilities.gpuTiming);

    // ImGui's WebGL backend doesn't manage WEBGL_polygon_mode state.
    // Restore normal polygon rasterization before presenting the scene and drawing ImGui.
#ifdef A3D_GL_WEB
    if (_glCapabilities.polygonMode) {
        glPolygonModeWEBGL(GL_FRONT_AND_BACK, GL_FILL_WEBGL);
        glDisable(GL_POLYGON_OFFSET_LINE_WEBGL);
    }
    _webSceneTarget->present(context.defaultFramebuffer(), _fullscreenTriangleVao);
    _state = {};
#elif defined(A3D_GL_DESKTOP)
    // ImGui supplies display-encoded colors, including the stats overlay.
    glDisable(GL_FRAMEBUFFER_SRGB);
#endif
    _imguiContext.endFrame();
    syncImguiMemoryStats();
    // publish the final memory state for this completed frame
    stats.renderMemory = _memoryTracker.stats();

    A3D_GL_CHECK();

    if (_glCapabilities.drawTimer) {
        profiler.add(Profiler::Tag::RenderGpu, _drawTimer.end());
    }
}

void OGLRenderer::clear(const ClearCommand& cmd, const RenderContext& context) {

    const auto fbSize = context.framebufferSize();
#ifdef A3D_GL_WEB
    _webSceneTarget->bind(static_cast<GLsizei>(fbSize.x), static_cast<GLsizei>(fbSize.y));
#else
    // GLFW uses framebuffer 0. QOpenGLWidget supplies its own non-zero framebuffer.
    glBindFramebuffer(GL_FRAMEBUFFER, context.defaultFramebuffer());
#endif
#ifdef A3D_GL_DESKTOP
    // Scene shaders and clear colors are linear. OpenGL encodes writes to sRGB attachments.
    glEnable(GL_FRAMEBUFFER_SRGB);
#endif
    glViewport(0, 0, (GLsizei) fbSize.x, (GLsizei) fbSize.y);

    // glClear obeys the scissor test. establish the requested clear region
    // explicitly instead of depending on GL state left by the previous frame.
    if (cmd.scissor) {
        glEnable(GL_SCISSOR_TEST);

        const auto& scissor = *cmd.scissor;
        glScissor(scissor.x, scissor.y, scissor.width, scissor.height);
    }
    else {
        glDisable(GL_SCISSOR_TEST);
    }

    // glClear obeys write masks. force writes so state left behind by the
    // previous frame cannot prevent one of the requested buffers from clearing.
    if (cmd.forceWriteMasks) {
        if (cmd.clearColor) {
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        }
        if (cmd.clearDepth) {
            glDepthMask(GL_TRUE);
        }
        if (cmd.clearStencil) {
            glStencilMask(0xFFFFFFFF);
        }
    }

    GLbitfield mask = 0;

    if (cmd.clearColor) {
        glClearColor(cmd.color.x, cmd.color.y, cmd.color.z, cmd.color.w);
        mask |= GL_COLOR_BUFFER_BIT;
    }

    if (cmd.clearDepth) {
#ifdef A3D_GL_DESKTOP
        glClearDepth(cmd.depth);
#else
        glClearDepthf(cmd.depth);
#endif
        mask |= GL_DEPTH_BUFFER_BIT;
    }

    if (cmd.clearStencil) {
        glClearStencil(cmd.stencil);
        mask |= GL_STENCIL_BUFFER_BIT;
    }

    if (mask) {
        glClear(mask);
    }

    // scissoring is not part of the normal scene pipeline state. leave it
    // disabled after a partial clear.
    if (cmd.scissor) {
        glDisable(GL_SCISSOR_TEST);
    }

    // clear() may have changed state represented by the cached pipeline,
    // most notably the depth write mask. force the first draw of the frame
    // to reapply its complete pipeline state.
    _state.pipelineId = INVALID_PIPELINE_ID;
    _state.program = 0;
    _state.material = nullptr;
}

void OGLRenderer::renderPacket(RenderPacket& packet, const FrameParams& frame) {

    prof::profile(*frame.profiler, Profiler::Tag::RenderPrep, [&] {
        resolvePacket(packet, frame);
    });

    prof::profile(*frame.profiler, Profiler::Tag::RenderSubmit, [&] {
        UploadEnvironmentUniforms(_glEnvironmentUBO, packet.environment, frame.view, frame.contrast);
        drawPacket(packet, frame);
    });
}

Image OGLRenderer::snapshot(const RenderContext& context) const {

    constexpr unsigned bytesPerPixel = 4;
    const auto [width, height] = context.framebufferSize();
    Buffer pixels {static_cast<std::size_t>(width) * height * bytesPerPixel};

    // TODO: SEGV under Plasma Wayland
    // info/solution? https://projects.blender.org/blender/blender/issues/98462#issuecomment-127388
    glReadPixels(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGBA, GL_UNSIGNED_BYTE,
                 pixels.data());

    // glReadPixels returns the stored bytes, even after disabling sRGB writes for ImGui.
    auto encoding = Image::Encoding::Linear;
#ifdef A3D_GL_DESKTOP
    GLint readFramebuffer = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    const GLenum attachment = readFramebuffer == 0 ? GL_BACK_LEFT : GL_COLOR_ATTACHMENT0;
    GLint        colorEncoding = GL_LINEAR;
    glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, attachment,
                                          GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING, &colorEncoding);
    if (colorEncoding == GL_SRGB) {
        encoding = Image::Encoding::SRGB;
    }
#elif defined(A3D_GL_WEB)
    // The presentation shader has already encoded the canvas.
    encoding = Image::Encoding::SRGB;
#endif
    return Image {std::move(pixels), width, height, bytesPerPixel, true, false, encoding};
}

// [Renderer Protected Member Functions]

void OGLRenderer::drawBackground(const BackgroundPass& backgroundPass,
                                 const math::mat4&     view,
                                 const math::mat4&     proj) {

    const auto& contents = backgroundPass.contents;
    if (std::holds_alternative<std::monostate>(contents)) {
        return;
    }

    bindPipeline(backgroundPass.pipelineId);

    if (const auto* color = get_if<Color>(&contents)) {

        _skyboxProgram->setUniform("backgroundUsesCubemap", false);
        _skyboxProgram->setUniform("backgroundColor", color->rgba());
    }
    else if (const auto* binding = std::get_if<TextureBinding>(&contents)) {
        const auto& texture = binding->texture();
        if (!std::holds_alternative<std::shared_ptr<const CubeImage>>(texture)) {
            log::e()("Skybox requires a CubeImage.");
            return;
        }

        const auto pair = _resourceCache.resolveTextureBinding(*binding);

        if (!pair.texture || !pair.sampler) {
            log::e()("Failed to resolve the skybox texture or sampler.");
            return;
        }

        _skyboxProgram->setUniform("backgroundUsesCubemap", true);
        _skyboxProgram->bindTexture("cubeSampler", GL_TEXTURE_CUBE_MAP, GL_TEXTURE0, pair.texture, pair.sampler,
                                    0);
    }
    else {

        // background validation should make this unreachable.
        return;
    }

    const mat3 sampleRotation = mat3_cast(inverse(backgroundPass.orientation));

    _skyboxProgram->setUniform("backgroundSampleRotation", sampleRotation);

    bindMeshElement(*_skyboxGeometry);

    // keep the background centered on the viewer.
    applyMVP(mat4(1.0f), mat4(mat3(view)), proj);

    drawElements();
}

void OGLRenderer::drawGround(const GroundPass& groundPass, const mat4& view, const mat4& proj) {

    if (!groundPass.ground) {
        return;
    }

    if (groundPass.pipelineId == INVALID_PIPELINE_ID) {
        return;
    }

    const auto& ground = *groundPass.ground;

    bindPipeline(groundPass.pipelineId);

    const mat4 viewProj = proj * view;

    _groundProgram->setUniform("viewMat", view);
    _groundProgram->setUniform("viewProjMat", viewProj);
    _groundProgram->setUniform("inverseViewProjMat", inverse(viewProj));

    if (const auto* procedural = get_if<Ground::Procedural>(&ground.fill)) {

        _groundProgram->setUniform("groundFillType", 0u);

        const auto& grid = get<Ground::Procedural::Grid>(procedural->content);

        _groundProgram->setUniform("groundColor", grid.color.rgb());

        const bool minorGridEnabled = grid.minor.has_value();
        _groundProgram->setUniform("minorGridEnabled", minorGridEnabled);
        if (minorGridEnabled) {
            const auto& component = *grid.minor;
            _groundProgram->setUniform("minorGridColor", component.color.rgba());
            _groundProgram->setUniform("minorGridSpacing", component.spacing);
            _groundProgram->setUniform("minorGridLineWidthPixels", component.lineWidthPixels);
            _groundProgram->setUniform("minorGridReliefStrength", component.reliefStrength);
        }

        const bool majorGridEnabled = grid.major.has_value();
        _groundProgram->setUniform("majorGridEnabled", majorGridEnabled);
        if (majorGridEnabled) {
            const auto& component = *grid.major;
            _groundProgram->setUniform("majorGridColor", component.color.rgba());
            _groundProgram->setUniform("majorGridSpacing", component.spacing);
            _groundProgram->setUniform("majorGridLineWidthPixels", component.lineWidthPixels);
            _groundProgram->setUniform("majorGridReliefStrength", component.reliefStrength);
        }

        _groundProgram->setUniform("groundSpecularIntensity", grid.specularIntensity);
        _groundProgram->setUniform("groundSpecularExponent", grid.specularExponent);
    }
    else {

        _groundProgram->setUniform("groundFillType", 1u);

        bindMaterial(get<Material>(ground.fill));
    }

    const bool radialFadeEnabled = ground.radialFade.has_value();
    _groundProgram->setUniform("radialFadeEnabled", radialFadeEnabled);
    if (radialFadeEnabled) {
        const auto& fade = *ground.radialFade;
        _groundProgram->setUniform("radialFadeColor", fade.color.rgba());
        _groundProgram->setUniform("radialFadeCenter", fade.center);
        _groundProgram->setUniform("radialFadeStartDistance", fade.startDistance);
        _groundProgram->setUniform("radialFadeEndDistance", fade.endDistance);
    }

    const bool horizonHazeEnabled = ground.horizonHaze.has_value();
    _groundProgram->setUniform("horizonHazeEnabled", horizonHazeEnabled);
    if (horizonHazeEnabled) {
        const auto& haze = *ground.horizonHaze;
        _groundProgram->setUniform("horizonHazeColor", haze.color.rgba());
        _groundProgram->setUniform("horizonHazeAngularWidth", haze.angularWidth);
    }

    glBindVertexArray(_fullscreenTriangleVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void OGLRenderer::bindPipeline(PipelineId pipelineId) {
    if (_state.pipelineId == pipelineId) {
        return;
    }

    const OGLPipeline& pipeline = _resourceCache.pipeline(pipelineId);
    if (_state.program != pipeline.program) {
        glUseProgram(pipeline.program);
        _state.program = pipeline.program;
    }
    // Material bindings also depend on the vertex layout.
    _state.material = nullptr;

    if (pipeline.desc.doubleSided) {
        glDisable(GL_CULL_FACE);
    }
    else {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
    }

    if (pipeline.desc.depthTest) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GLDepthFuncFromDepthFunc(pipeline.desc.depthFunc));
    }
    else {
        glDisable(GL_DEPTH_TEST);
    }

    glDepthMask(pipeline.desc.depthWrite ? GL_TRUE : GL_FALSE);

    ApplyBlendFunction(pipeline.desc.blendFunction);

#ifdef A3D_GL_DESKTOP

    switch (pipeline.desc.fillMode) {
        case Material::FillMode::Fill:
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            break;

        case Material::FillMode::Lines:
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            break;

        case Material::FillMode::Points:
            glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
            break;
    }

    const bool lineSmooth =
        (pipeline.desc.passKind == PassKind::Lines) || (pipeline.desc.passKind == PassKind::Wireframe);

    if (lineSmooth) {
        glEnable(GL_LINE_SMOOTH);
        glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    }
    else {
        glDisable(GL_LINE_SMOOTH);
    }

    if (pipeline.desc.polygonOffset) {
        glEnable(GL_POLYGON_OFFSET_LINE);
        glPolygonOffset(.01f, 0.0f); // ! check !
    }
    else {
        glDisable(GL_POLYGON_OFFSET_LINE);
    }

#elif defined(A3D_GL_WEB)

    if (_glCapabilities.polygonMode) {
        switch (pipeline.desc.fillMode) {
            case Material::FillMode::Fill:
                glPolygonModeWEBGL(GL_FRONT_AND_BACK, GL_FILL_WEBGL);
                break;

            case Material::FillMode::Lines:
                glPolygonModeWEBGL(GL_FRONT_AND_BACK, GL_LINE_WEBGL);
                break;

            case Material::FillMode::Points:
                // WEBGL_polygon_mode does not support point polygon mode.
                // Explicitly restore fill mode so a previous Lines pipeline
                // does not leave polygon mode stuck on GL_LINE_WEBGL.
                glPolygonModeWEBGL(GL_FRONT_AND_BACK, GL_FILL_WEBGL);
                break;
        }

        if (pipeline.desc.polygonOffset) {
            glEnable(GL_POLYGON_OFFSET_LINE_WEBGL);
            glPolygonOffset(.01f, 0.0f); // ! check !
        }
        else {
            glDisable(GL_POLYGON_OFFSET_LINE_WEBGL);
        }
    }

#endif

    _state.pipelineId = pipelineId;
}

void OGLRenderer::bindMaterial(const Material& material) {
    if (_state.material == &material) {
        return;
    }

    const auto& desc = _resourceCache.pipeline(_state.pipelineId).desc;
    const auto  kind = desc.shaderKind;
    if (kind != ShaderKind::Default && kind != ShaderKind::Ground) {
        return;
    }

    auto&      program = programForShaderKind(kind);
    const auto gpu = _resourceCache.resolveMaterial(material);

    program.setUniform("specularExponent", gpu.specularExponent);
    program.setUniform("locksAmbientWithDiffuse", material.locksAmbientWithDiffuse());
    if (kind == ShaderKind::Default) {
        program.setUniform("alphaMode", static_cast<unsigned>(material.alphaMode()));
        program.setUniform("alphaCutoff", material.alphaCutoff());
    }

    using UVMapping = TextureBinding::UVMapping;
    const auto uvChannelFor = [&](const std::optional<UVMapping>& mapping) -> std::optional<unsigned> {
        if (kind == ShaderKind::Ground) {
            // Ground generates coordinates from world-space XZ.
            if (mapping && mapping->channel != 0) {
                return std::nullopt;
            }
            return 0u;
        }

        if (!mapping || mapping->channel > 1) {
            return std::nullopt;
        }

        const auto& layout = GetVertexLayoutDesc(desc.vertexLayoutKey);
        const auto  semantic = mapping->channel == 0 ? VertexSemantic::TexCoord0 : VertexSemantic::TexCoord1;
        if (!VertexAccess::FindAttrib(layout, semantic)) {
            return std::nullopt;
        }

        return mapping->channel;
    };

    using Type = Material::PropertyType;

    const auto sendProperty = [&](Type type, const Material::Property& property, const char* contentsName,
                                  const char* colorName, const char* samplerName, const char* channelName,
                                  const char* transformName) {
        auto contents = MaterialContentsType::None;

        if (const auto* color = std::get_if<Color>(&property)) {
            contents = MaterialContentsType::Color;
            program.setUniform(colorName, color->rgba());
        }
        else if (const auto* binding = std::get_if<TextureBinding>(&property)) {
            const auto  unit = static_cast<unsigned>(type);
            const auto& pair = gpu.bindings[unit];
            const auto& texture = binding->texture();

            const auto& mapping = binding->uvMapping();
            const auto  channel = uvChannelFor(mapping);
            if (channel && pair.texture && pair.sampler
                && std::holds_alternative<std::shared_ptr<const Image>>(texture)) {
                contents = MaterialContentsType::Texture;
                if (type == Type::Diffuse) {
                    program.setUniform(colorName, material.diffuseTextureFactor().rgba());
                }
                else if (type == Type::Specular) {
                    program.setUniform(colorName, material.specularTextureFactor().rgba());
                }
                program.setUniform(channelName, *channel);
                program.setUniform(transformName, mapping ? mapping->transform : mat3 {1.0f});
                program.bindTexture(samplerName, GL_TEXTURE_2D, GL_TEXTURE0 + unit, pair.texture, pair.sampler,
                                    unit);
            }
            else {
                contents = MaterialContentsType::Color;
                program.setUniform(colorName, Color::Magenta().rgba());
            }
        }

        program.setUniform(contentsName, static_cast<unsigned>(contents));
    };

    sendProperty(Type::Ambient, material.ambient(), "ambientContentsType", "colors.ambient", "ambientSampler",
                 "ambientUVChannel", "ambientUVTransform");
    sendProperty(Type::Diffuse, material.diffuse(), "diffuseContentsType", "colors.diffuse", "diffuseSampler",
                 "diffuseUVChannel", "diffuseUVTransform");
    sendProperty(Type::Specular, material.specular(), "specularContentsType", "colors.specular",
                 "specularSampler", "specularUVChannel", "specularUVTransform");
    sendProperty(Type::Emission, material.emission(), "emissionContentsType", "colors.emission",
                 "emissionSampler", "emissionUVChannel", "emissionUVTransform");

    _state.material = &material;
}

void OGLRenderer::bindMeshElement(const MeshElement& element) {
    const OGLPipeline& pipe = _resourceCache.pipeline(_state.pipelineId);

    const VertexLayout elemLayout = element.vertexLayout();
    const VertexLayout pipeLayout = pipe.desc.vertexLayoutKey;

    if (elemLayout != pipeLayout) {
        throw logic_error(std::format("VertexLayout mismatch for pipeline {}: element={}, pipeline={}",
                                      _state.pipelineId, static_cast<uint32_t>(elemLayout),
                                      static_cast<uint32_t>(pipeLayout)));
    }

    auto*       e = const_cast<MeshElement*>(&element);
    const auto& res = _resourceCache.ensureMeshElement(*e);

    glBindVertexArray((GLuint) res.vao);

    _boundElement.vao = (GLuint) res.vao;
    _boundElement.indexCount = (GLsizei) res.indexCount;
    _boundElement.indexType = (GLenum) res.indexType; // <-- USE CACHED TYPE
    _boundElement.vertexCount = (GLsizei) res.vertexCount; // <-- for drawArrays fallback
}

void OGLRenderer::applyMVP(const mat4& model, const mat4& view, const mat4& proj) {

    if (_state.pipelineId == INVALID_PIPELINE_ID) {
        return;
    }

    const auto& pipeline = _resourceCache.pipeline(_state.pipelineId);
    auto&       program = programForShaderKind(pipeline.desc.shaderKind);

    program.setUniform("modelMat", model);
    program.setUniform("viewMat", view);
    program.setUniform("projMat", proj);
}

void OGLRenderer::drawElements() {
    if (_boundElement.vao == 0) {
        return;
    }

    glBindVertexArray(_boundElement.vao);

    if (_boundElement.indexCount > 0) {
        glDrawElements(GL_TRIANGLES, _boundElement.indexCount, _boundElement.indexType, (void*) 0);
    }
    else if (_boundElement.vertexCount > 0) {
        // non-indexed fallback
        glDrawArrays(GL_TRIANGLES, 0, _boundElement.vertexCount);
    }
}

void OGLRenderer::drawLines(const LinesPass&     pass,
                            const RenderContext& context,
                            const mat4&          view,
                            const mat4&          proj) {
    if (pass.pipelineId == INVALID_PIPELINE_ID) {
        return;
    }
    if (pass.lines.empty()) {
        return;
    }

    // debug lines follow a different path:
    // - they upload on-the-fly (not baked into a MeshElement)
    // - they use their own VAO/VBO (_debugLines)
    // - they render GL_LINES topology, not GL_TRIANGLES
    // see drawDebugLines() for why this pattern is separate.
    // see drawDebugLines() for why this pattern is separate.

    bindPipeline(pass.pipelineId);
    _debugLines.upload(pass.lines);
    drawDebugLines(pass.model, view, proj);
}

// [Protected Member Functions]

void OGLRenderer::resolvePacket(RenderPacket& packet, const FrameParams& frame) {
    // "resolve / prepare / compile / bake"

    auto resolvePipeline = [&](PipelineId& pipelineId, const PipelineDesc& desc) -> PipelineId {
        if (pipelineId == INVALID_PIPELINE_ID) {
            auto& program = programForShaderKind(desc.shaderKind);
            pipelineId = _resourceCache.ensurePipeline(desc, program.glID());
        }

        return pipelineId;
    };

    // background
    if (!std::holds_alternative<std::monostate>(packet.backgroundPass.contents)) {
        resolvePipeline(packet.backgroundPass.pipelineId, packet.backgroundPass.desc);
    }

    // ground
    if (packet.groundPass.ground) {
        resolvePipeline(packet.groundPass.pipelineId, packet.groundPass.desc);
    }
    else {
        packet.groundPass.pipelineId = INVALID_PIPELINE_ID;
    }

    const auto resolveItems = [&](vector<DrawItem>& items) {
        for (auto& di : items) {
            resolvePipeline(di.pipelineId, di.desc);
        }
    };

    resolveItems(packet.opaquePassItems);
    resolveItems(packet.maskPassItems);
    resolveItems(packet.transparentPassItems);
    resolveItems(packet.wireframePassItems);

    // lines
    if (!packet.linesPass.lines.empty()) {
        resolvePipeline(packet.linesPass.pipelineId, packet.linesPass.desc);
    }
    else {
        packet.linesPass.pipelineId = INVALID_PIPELINE_ID;
    }
}

void OGLRenderer::drawPacket(const RenderPacket& packet, const FrameParams& frame) {
    // "render / execute / submit / draw"

    clear(Renderer::ClearCommand {}, frame.context);

    if (!std::holds_alternative<std::monostate>(packet.backgroundPass.contents)) {
        drawBackground(packet.backgroundPass, frame.view, frame.proj);
    }

    if (packet.groundPass.ground) {
        drawGround(packet.groundPass, frame.view, frame.proj);
    }

    const auto drawItems = [&](const vector<DrawItem>& items) {
        for (const auto& di : items) {
            if (di.pipelineId == INVALID_PIPELINE_ID || !di.element) {
                continue;
            }

            bindPipeline(di.pipelineId);
            if (di.material) {
                bindMaterial(*di.material);
            }

            if (di.desc.shaderKind == ShaderKind::Default) {
                UploadDrawUniforms(di, *_defaultProgram);
                const mat3 normalMat = transpose(inverse(mat3(frame.view * di.model)));
                _defaultProgram->setUniform("normalMat", normalMat);
            }

            bindMeshElement(*di.element);
            applyMVP(di.model, frame.view, frame.proj);
            drawElements();
        }
    };

    drawItems(packet.opaquePassItems);
    drawItems(packet.maskPassItems);
    drawItems(packet.transparentPassItems);

    for (const auto& di : packet.wireframePassItems) {
        if (di.pipelineId == INVALID_PIPELINE_ID) {
            continue;
        }
        if (!di.element) {
            continue;
        }

        bindPipeline(di.pipelineId);

        UploadDrawUniforms(di, *_wireframeProgram);

        // no bindMaterial (wire shader typically ignores it)
        bindMeshElement(*di.element);
        applyMVP(di.model, frame.view, frame.proj);
        drawElements();
    }

    drawLines(packet.linesPass, frame.context, frame.view, frame.proj);
}

// [Private Member Functions]

GLSLProgram& OGLRenderer::programForShaderKind(ShaderKind kind) const {
    switch (kind) {
        case ShaderKind::Skybox:
            return *_skyboxProgram;
        case ShaderKind::Ground:
            return *_groundProgram;
        case ShaderKind::Default:
            return *_defaultProgram;
        case ShaderKind::Wireframe:
            return *_wireframeProgram;
        case ShaderKind::Lines:
            return *_linesProgram;
    }
    throw runtime_error(std::format("Unsupported shader kind: {}", (uint32_t) kind));
}

void OGLRenderer::drawDebugLines(const math::mat4& model, const math::mat4& view, const math::mat4& proj) {
    // helper for debug line geometry which uses a separate VAO/VBO (_debugLines)
    // and doesn't follow the normal mesh binding pipeline.
    applyMVP(model, view, proj);

    glBindVertexArray(_debugLines.vao);
    glDrawArrays(GL_LINES, 0, _debugLines.vertexCount);
    glBindVertexArray(0);
}

void OGLRenderer::syncImguiMemoryStats() {

    const auto stats = ImGui_ImplOpenGL3_GetMemoryStats();

    _memoryTracker.setAllocation(
        {
            OGLMemoryTracker::ObjectNamespace::Synthetic,
            IMGUI_VERTEX_BUFFER_ALLOCATION_ID,
        },
        OGLMemoryTracker::Source::ImGui, OGLMemoryTracker::Category::VertexBuffer, stats.VertexBufferBytes);

    _memoryTracker.setAllocation(
        {
            OGLMemoryTracker::ObjectNamespace::Synthetic,
            IMGUI_INDEX_BUFFER_ALLOCATION_ID,
        },
        OGLMemoryTracker::Source::ImGui, OGLMemoryTracker::Category::IndexBuffer, stats.IndexBufferBytes);

    _memoryTracker.setAllocation(
        {
            OGLMemoryTracker::ObjectNamespace::Synthetic,
            IMGUI_TEXTURE_ALLOCATION_ID,
        },
        OGLMemoryTracker::Source::ImGui, OGLMemoryTracker::Category::Texture, stats.TextureBytes);
}

namespace {

    // [Private Non-Member Functions]

    void LogGLInfo() {
        const GLubyte* vendor = glGetString(GL_VENDOR);
        const GLubyte* renderer = glGetString(GL_RENDERER);
        const GLubyte* version = glGetString(GL_VERSION);

        log::i()("GL_VENDOR: {}", reinterpret_cast<const char*>(vendor));
        log::i()("GL_RENDERER: {}", reinterpret_cast<const char*>(renderer));
        log::i()("GL_VERSION: {}", reinterpret_cast<const char*>(version));
    }

    void UploadDrawUniforms(const DrawItem& item, GLSLProgram& program) {

        program.setUniform("tint", item.tint);
    }

    void UploadEnvironmentUniforms(GLuint                   glEnvironmentUBO,
                                   const RenderEnvironment& environment,
                                   const mat4&              view,
                                   float                    contrast) {
        // block

        EnvironmentBlock environmentStruct {};

        environmentStruct.viewPosition_world = translation(inverse(view));
        environmentStruct.contrast = contrast;

        // surface

        SurfaceGLSLStruct surfaceStruct {};

        if (const auto& surface = environment.surface) {

            if (const auto* plane = get_if<PlaneSurface>(&*surface)) {

                surfaceStruct.type = static_cast<uint32_t>(SurfaceType::Plane);
                surfaceStruct.planeHeight = plane->height;
            }
            else if (const auto* sphere = get_if<SphereSurface>(&*surface)) {

                surfaceStruct.type = static_cast<uint32_t>(SurfaceType::Sphere);
                surfaceStruct.sphereCenter = sphere->center;
                surfaceStruct.sphereRadius = sphere->radius;
            }
        }

        memcpy(&environmentStruct.surface, &surfaceStruct, sizeof(surfaceStruct));

        // lights

        const mat3 viewRotation = mat3(view);

        if (environment.defaultLightingEnabled) {
            environmentStruct.defaultLightingEnabled = 1u;
        }
        else {
            environmentStruct.defaultLightingEnabled = 0u;

            vector<AmbientLightGLSLStruct>     ambientStructs;
            vector<DirectionalLightGLSLStruct> directionalStructs;
            vector<PointLightGLSLStruct>       pointStructs;
            vector<SpotLightGLSLStruct>        spotStructs;

            ambientStructs.reserve(MAX_AMBIENT_LIGHTS);
            directionalStructs.reserve(MAX_DIRECTIONAL_LIGHTS);
            pointStructs.reserve(MAX_POINT_LIGHTS);
            spotStructs.reserve(MAX_SPOT_LIGHTS);

            for (const auto* node : environment.lightNodes) {
                auto light = node->light().get();
                auto color = light->color();

                // light_cutoff:
                // if an attenuated light, first make sure it's not past its cutoff distance.
                // this is either a hard-coded distance or calcualted based on a minimum attenuation.
                //
                // for min attenuation:
                // https://gamedev.stackexchange.com/a/56934
                // cuts light off at distance 'd'
                // when attenuation drops below 'a'.
                // d = sqrt(1.0 / (Kq * a))
                //
                // UPDATE: distance from what? the camera?  that doesn't make sense.
                // the fragment?  sure, but probably slow.
                // the vertex?  sure, but maybe messy?

                if (auto ambientLight = dynamic_cast<AmbientLight*>(light)) {
                    if (ambientStructs.size() < MAX_AMBIENT_LIGHTS) {
                        AmbientLightGLSLStruct lightStruct {};
                        lightStruct.color = ambientLight->color().rgba();
                        ambientStructs.push_back(lightStruct);
                    }
                }
                else if (auto directionalLight = dynamic_cast<DirectionalLight*>(light)) {
                    if (directionalStructs.size() < MAX_DIRECTIONAL_LIGHTS) {
                        DirectionalLightGLSLStruct lightStruct {};
                        lightStruct.color = directionalLight->color().rgba();
                        lightStruct.intensity = directionalLight->intensity();
                        lightStruct.direction_eye = normalize(viewRotation * node->worldForward());
                        directionalStructs.push_back(lightStruct);
                    }
                }
                else if (auto pointLight = dynamic_cast<PointLight*>(light)) {
                    if (pointStructs.size() < MAX_POINT_LIGHTS) {
                        PointLightGLSLStruct lightStruct {};
                        lightStruct.color = pointLight->color().rgba();
                        lightStruct.intensity = pointLight->intensity();
                        lightStruct.position_eye = vec3(view * vec4 {node->worldPosition(), 1.0f});
                        lightStruct.constantAttenuation = pointLight->attenuation().constant;
                        lightStruct.linearAttenuation = pointLight->attenuation().linear;
                        lightStruct.quadraticAttenuation = pointLight->attenuation().quadratic;
                        pointStructs.push_back(lightStruct);
                    }
                }
                else if (auto spotLight = dynamic_cast<SpotLight*>(light)) {
                    if (spotStructs.size() < MAX_SPOT_LIGHTS) {
                        SpotLightGLSLStruct lightStruct {};
                        lightStruct.color = spotLight->color().rgba();
                        lightStruct.intensity = spotLight->intensity();
                        lightStruct.position_eye = vec3(view * vec4 {node->worldPosition(), 1.0f});
                        lightStruct.direction_eye = normalize(viewRotation * node->worldForward());
                        lightStruct.innerAngleCos = spotLight->innerAngleCos();
                        lightStruct.outerAngleCos = spotLight->outerAngleCos();
                        lightStruct.featheringMode = util::enums::to_underlying(spotLight->featheringMode());
                        lightStruct.constantAttenuation = spotLight->attenuation().constant;
                        lightStruct.linearAttenuation = spotLight->attenuation().linear;
                        lightStruct.quadraticAttenuation = spotLight->attenuation().quadratic;
                        spotStructs.push_back(lightStruct);
                    }
                }
            }

            environmentStruct.numAmbientLights = ambientStructs.size();
            memcpy(&environmentStruct.ambientLights, ambientStructs.data(),
                   sizeof(AmbientLightGLSLStruct) * ambientStructs.size());

            environmentStruct.numDirectionalLights = directionalStructs.size();
            memcpy(&environmentStruct.directionalLights, directionalStructs.data(),
                   sizeof(DirectionalLightGLSLStruct) * directionalStructs.size());

            environmentStruct.numPointLights = pointStructs.size();
            memcpy(&environmentStruct.pointLights, pointStructs.data(),
                   sizeof(PointLightGLSLStruct) * pointStructs.size());

            environmentStruct.numSpotLights = spotStructs.size();
            memcpy(&environmentStruct.spotLights, spotStructs.data(),
                   sizeof(SpotLightGLSLStruct) * spotStructs.size());
        }

        // fog

        FogGLSLStruct fogStruct {};

        if (const auto& fog = environment.fog) {
            fogStruct.color = fog->color.rgba();
            fogStruct.startDistance = fog->startDistance;
            fogStruct.endDistance = fog->endDistance;
            fogStruct.transitionExponent = fog->transitionExponent;
            fogStruct.enabled = 1u;
        }

        memcpy(&environmentStruct.fog, &fogStruct, sizeof(fogStruct));

        // atmosphere

        AtmosphereGLSLStruct atmosphereStruct {};

        if (const auto& atmosphere = environment.atmosphere) {

            atmosphereStruct.enabled = 1u;
            atmosphereStruct.scaleHeight = atmosphere->scaleHeight;

            if (atmosphere->haze) {

                atmosphereStruct.haze.color = atmosphere->haze->color.rgba();
                atmosphereStruct.haze.density = atmosphere->haze->density;
                atmosphereStruct.haze.enabled = 1u;
            }

            if (atmosphere->limbGlow) {

                atmosphereStruct.limbGlow.color = atmosphere->limbGlow->color.rgba();
                atmosphereStruct.limbGlow.intensity = atmosphere->limbGlow->intensity;
                atmosphereStruct.limbGlow.enabled = 1u;
            }
        }

        memcpy(&environmentStruct.atmosphere, &atmosphereStruct, sizeof(atmosphereStruct));

        // send 'em

        //	glBindBuffer(GL_UNIFORM_BUFFER, glEnvironmentUBO);
        //	glBufferData(GL_UNIFORM_BUFFER, sizeof(EnvironmentBlock), nullptr, GL_DYNAMIC_DRAW); // orphan
        //	glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(EnvironmentBlock), &environmentStruct);

        //	glBindBuffer(GL_UNIFORM_BUFFER, glEnvironmentUBO);
        //	void* dst = glMapBufferRange(GL_UNIFORM_BUFFER, 0, sizeof(EnvironmentBlock),
        //								 GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
        //	memcpy(dst, &environmentStruct, sizeof(EnvironmentBlock));
        //	glUnmapBuffer(GL_UNIFORM_BUFFER);

        glBindBuffer(GL_UNIFORM_BUFFER, glEnvironmentUBO);

#ifdef A3D_GL_WEB
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(EnvironmentBlock), &environmentStruct);
#else
        void* dst = glMapBufferRange(GL_UNIFORM_BUFFER, 0, sizeof(EnvironmentBlock),
                                     GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);

        if (dst) {
            memcpy(dst, &environmentStruct, sizeof(EnvironmentBlock));
            glUnmapBuffer(GL_UNIFORM_BUFFER);
        }
#endif
    }

    void ApplyBlendFunction(Material::BlendFunction func) {
        if (func == Material::BlendFunction::Disabled) {
            glDisable(GL_BLEND);
            return;
        }

        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);

        switch (func) {
            case Material::BlendFunction::Alpha:
                // out = src*a + dst*(1-a)
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;

            case Material::BlendFunction::PremultipliedAlpha:
                // src already multiplied by alpha: out = src + dst*(1-a)
                glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;

            case Material::BlendFunction::Additive:
                // common additive: out = src*a + dst
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE);
                break;

            default:
                break;
        }
    }

    GLenum GLDepthFuncFromDepthFunc(DepthFunc func) {
        switch (func) {
            case DepthFunc::Less:
                return GL_LESS;
            case DepthFunc::Lequal:
                return GL_LEQUAL;
            case DepthFunc::Equal:
                return GL_EQUAL;
            case DepthFunc::Greater:
                return GL_GREATER;
            case DepthFunc::Gequal:
                return GL_GEQUAL;
            case DepthFunc::Notequal:
                return GL_NOTEQUAL;
            case DepthFunc::Always:
                return GL_ALWAYS;
            case DepthFunc::Never:
                return GL_NEVER;
        }
        return GL_LESS;
    }

} // namespace
} // namespace a3d
