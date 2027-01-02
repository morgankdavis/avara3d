//
//  Window.cc
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/context/Window.h"

#include <cfloat>
#include <iostream>
#include <stdexcept>

#include "a3d/render/backend/opengl/gl.h" // <- MUST be before GLFW
#include <GLFW/glfw3.h>
#ifdef A3D_WEB
    #include <GLFW/emscripten_glfw3.h>
    #include <emscripten/html5.h>
#endif
#include <imgui/backends/imgui_impl_glfw.h>

#include "a3d/log/Log.h"
#include "a3d/input/GLFWInputContext.h"
#include "a3d/physics/PhysicsWorld.h"
#include "a3d/render/backend/opengl/OGLRenderer.h"
#include "a3d/scene/Scene.h"
#include "a3d/util/Filesystem.h"
#include "a3d/visual/VisualWorld.h"

#if defined(A3D_GL_DESKTOP) + defined(A3D_GL_ES) + defined(A3D_GL_WEB) != 1
    #error Exactly one of A3D_GL_DESKTOP, A3D_GL_ES, or A3D_GL_WEB must be defined.
#endif

using namespace a3d::math;
using namespace std;

namespace a3d {
namespace {

    // [Private Constants]

#if defined(A3D_WEB)
    constexpr const char* WEB_CANVAS_SELECTOR = "#canvas";
    constexpr const char* WEB_CANVAS_CONTAINER_SELECTOR = "#a3d-canvas-container";
#endif

    // [Private Non-Member Prototypes]

    bool InitGLFW();
    void GLFWWindowCloseCallback(GLFWwindow* glfwWindow);
    void GLFWFramebufferSizeCallback(GLFWwindow* glfwWindow, int width, int height);
    void GLFWErrorCallback(int error, const char* description);
    bool GetGLFWWindowMonitor(GLFWmonitor** monitor, GLFWwindow* window);
    bool GetGLFWMouseMonitor(GLFWmonitor** monitor, GLFWwindow* window);
    bool UsesPixelCoordinates();
    vec2 WindowScale(float xScale, float yScale);
    int  RoundExtent(float extent);
#ifdef A3D_WEB
    bool EnableWebCanvasAutoResize(GLFWwindow* glfwWindow);
    void InstallWebContextMenuHandler();
    void InstallWebGLContextLostHandler();
#endif

} // namespace

// [Public Static Member Functions]

unique_ptr<DesktopInputContext> Window::InputContext() {
    return std::make_unique<GLFWInputContext>();
}

// [Public Lifescycle Functions]

Window::Window(const uvec2& size, bool fullScreen, bool enableHighDPI, Antialiasing antialiasing):
    RenderContext {},
    _glfwWindow {},
    _vSyncEnabled {false},
    _cursorCaptured {false},
    _cursorHidden {false},
    _open {false},
    _hidden {false},
    _highDPIEnabled {enableHighDPI},
    _windowScale {1.0f, 1.0f},
    _canvasAutoResizeEnabled {false},
    _inputContext {} {

    log::d();

    _antialiasing = antialiasing;

    if (InitGLFW()) {

        const string title = util::fs::ExecutableName().value_or("avara3d");

#if defined(A3D_GL_WEB)
        // Emscripten GLFW expects the WebGL version, not the GLES version.
        // WebGL 2 corresponds to GLES 3.0 / GLSL ES 300-style shaders.
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(A3D_GL_ES)
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(A3D_GL_DESKTOP)
        // TODO: move these version numbers
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE); // needed for macOS
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
#else
    #error No A3D OpenGL backend selected.
#endif

#ifdef A3D_GL_WEB
        glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, enableHighDPI ? GLFW_TRUE : GLFW_FALSE);
        // the sRGB scene target handles MSAA. the canvas only receives the resolved image and UI.
        glfwWindowHint(GLFW_SAMPLES, 0);
#else
        glfwWindowHint(GLFW_SAMPLES, static_cast<int>(antialiasing));
#endif

#if defined(A3D_GL_DESKTOP)
        // GLFW scales windowed creation on Windows/X11. full-screen modes are already in pixels.
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, enableHighDPI && !fullScreen ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, enableHighDPI ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    #if defined(A3D_LINUX)
        // check if X or Wayland...?
        // TODO: change these
        glfwWindowHintString(GLFW_WAYLAND_APP_ID, title.c_str());
        glfwWindowHintString(GLFW_X11_CLASS_NAME, title.c_str());
        glfwWindowHintString(GLFW_X11_INSTANCE_NAME, title.c_str());
    #endif
#endif

#if defined(A3D_GL_WEB)
        // setting the window title on web causes Emscripten to replace the page title.
        // note setting the title to nullptr on desktop is not documented as valid.
        const char* titleCStr = nullptr;
#else
        const char* titleCStr = title.c_str();
#endif

        if (fullScreen) {

            GLFWmonitor*       monitor = glfwGetPrimaryMonitor();
            const GLFWvidmode* vmode = glfwGetVideoMode(monitor);

            _glfwWindow =
                unique_ptr<GLFWwindow, DestroyGLFWWindow>(glfwCreateWindow(vmode->width, vmode->height,
                                                                           titleCStr, monitor, nullptr));
        }
        else {

            _glfwWindow =
                unique_ptr<GLFWwindow, DestroyGLFWWindow>(glfwCreateWindow((int) size.x, (int) size.y,
                                                                           titleCStr, nullptr, nullptr));
        }

        if (_glfwWindow) {

            glfwSetWindowUserPointer(_glfwWindow.get(), static_cast<void*>(this));

            if (enableHighDPI && UsesPixelCoordinates()) {
                float xScale, yScale;
                glfwGetWindowContentScale(_glfwWindow.get(), &xScale, &yScale);
                _windowScale = WindowScale(xScale, yScale);

                // GLFW truncates fractional dimensions during creation.
                if (!fullScreen && this->size() != size) {
                    this->size(size);
                }
            }

            glfwMakeContextCurrent(_glfwWindow.get());
            Window::vSyncEnabled(false);

#ifdef A3D_GL_DESKTOP

            if (OGLRenderer::InitGL((GLADloadproc) glfwGetProcAddress)) {
                // GLFW_SRGB_CAPABLE is a hint. Check the actual back buffer once per window.
                GLint encoding = GL_LINEAR;
                glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_BACK_LEFT,
                                                      GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING, &encoding);
                if (encoding == GL_SRGB) {
                    log::i()("GLFW framebuffer encoding: sRGB");
                }
                else {
                    log::w()("GLFW framebuffer is not sRGB capable. Scene colors may appear too dark.");
                }

#elif defined(A3D_GL_WEB)

            if (OGLRenderer::InitGL(nullptr)) {

#else
    #error "No GL init path defined for this platform."
#endif

                RenderContext::renderer()->initialize(*this);
                ImGui_ImplGlfw_InitForOpenGL(_glfwWindow.get(), true);
                registerGLFWCallbacks();
            }
            else {

                // TODO: move
                glfwTerminate();
                ImGui_ImplGlfw_Shutdown();

                throw std::runtime_error("Failed to initialize GLAD.");
            }
        }
        else {

            // TODO: move
            glfwTerminate();
            ImGui_ImplGlfw_Shutdown();

            throw std::runtime_error("Couldn't create GLFW Window.");
        }

#ifdef A3D_WEB
        _canvasAutoResizeEnabled = EnableWebCanvasAutoResize(_glfwWindow.get());
        InstallWebContextMenuHandler();
        InstallWebGLContextLostHandler();
#endif
    }

    else {

        throw std::runtime_error("Couldn't initialize GLFW.");
    }

}

Window::~Window() {
    log::d()("Destroying Window {:p}", static_cast<void*>(this));

    inputContext(nullptr);

    if (_glfwWindow) {
        glfwMakeContextCurrent(_glfwWindow.get());

        close();

        // TODO: must modify to support multiple windows
        unregisterGLFWCallbacks();
        ImGui_ImplGlfw_Shutdown();
        _renderer.reset();
        _glfwWindow.reset();
    }

    glfwSetErrorCallback(nullptr);
    glfwTerminate();
}

// [Public Member Functions]

void Window::open() {
    log::i();

    // #if defined(A3D_WEB)
    // 	log::w()("Window::open() has no effect on web.");
    // 	return;
    // #else
    if (_visualWorld && _visualWorld->scene()) {
        glfwMakeContextCurrent(_glfwWindow.get());

#if defined(A3D_GL_DESKTOP)
        glfwSetWindowCloseCallback(_glfwWindow.get(), GLFWWindowCloseCallback);
#endif
        glfwSetFramebufferSizeCallback(_glfwWindow.get(), GLFWFramebufferSizeCallback);

        glfwShowWindow(_glfwWindow.get());

        if (_highDPIEnabled && UsesPixelCoordinates()) {
            GLFWCursorEnterCallback(_glfwWindow.get(), glfwGetWindowAttrib(_glfwWindow.get(), GLFW_HOVERED));
        }

        cursorCaptured(cursorCaptured()); // needs to be set after windows is made current

        _open = true;
    }
    else {
        throw std::runtime_error("Window has no scene.");
    }
    // #endif //A3D_WEB
}

void Window::close() {

    // #if defined(A3D_WEB)
    // 	log::w()("Window::close() has no effect on web.");
    // 	return;
    // #else
    glfwSetWindowCloseCallback(_glfwWindow.get(), nullptr);
    glfwSetFramebufferSizeCallback(_glfwWindow.get(), nullptr);

    cursorCaptured(false);

    glfwSetWindowShouldClose(_glfwWindow.get(), true);

    _open = false;
    // #endif //A3D_WEB
}

bool Window::isOpen() const {
    // GLFW_VISIBLE is still true after the window is closed... ?
    // return glfwGetWindowAttrib(_glfwWindow.get(), GLFW_VISIBLE) == GLFW_TRUE;
    return _open;
}

string Window::title() const {
    // return glfwGetWindowTitle(_glfwWindow.get());

#if defined(A3D_WEB)
    return "";
#else
    return glfwGetWindowTitle(_glfwWindow.get());
#endif
}

void Window::title(const string& title) {
    glfwSetWindowTitle(_glfwWindow.get(), title.c_str());
}

uvec2 Window::size() const {
    ivec2 size;
    glfwGetWindowSize(_glfwWindow.get(), &size.x, &size.y);
    return uvec2(RoundExtent(size.x / _windowScale.x), RoundExtent(size.y / _windowScale.y));
}

void Window::size(const uvec2& size) {
    if (_canvasAutoResizeEnabled) {
        return;
    }

    // Unlike glfwCreateWindow, glfwSetWindowSize always expects GLFW window coordinates.
    glfwSetWindowSize(_glfwWindow.get(), RoundExtent(size.x * _windowScale.x),
                      RoundExtent(size.y * _windowScale.y));
}

uvec2 Window::position() const {
    ivec2 pos;
    glfwGetWindowPos(_glfwWindow.get(), &pos.x, &pos.y);
    return uvec2(pos.x, pos.y);
}

void Window::position(const uvec2& pos) {
    glfwSetWindowPos(_glfwWindow.get(), (int) pos.x, (int) pos.y);
}

void Window::center() {
#if defined(A3D_GL_DESKTOP)
    // as of GLFW 3.3, there is no "get the monitor this window is on" function.
    // glfwGetWindowMonitor() only applies to full-screen windows.

    GLFWmonitor* monitor = nullptr;
    if (GetGLFWWindowMonitor(&monitor, _glfwWindow.get())) {

        ivec2 screenSize;
        ivec2 screenPos;
        glfwGetMonitorWorkarea(monitor, &screenPos.x, &screenPos.y, &screenSize.x, &screenSize.y);

        // Monitor work areas and window positions share GLFW's native screen coordinates.
        ivec2 winSize;
        glfwGetWindowSize(_glfwWindow.get(), &winSize.x, &winSize.y);

        glfwSetWindowPos(_glfwWindow.get(), screenPos.x + (screenSize.x - winSize.x) / 2,
                         screenPos.y + (screenSize.y - winSize.y) / 2);
    }
    else {
        log::e()("Can't get window monitor.");
    }
#else
    log::w()("Window centering is not supported on this platform.");
#endif
}

bool Window::hidden() const {
    // GLFW_VISIBLE seems yp have a mind of its own..
    // return glfwGetWindowAttrib(_glfwWindow.get(), GLFW_VISIBLE) == GLFW_TRUE;
    return _hidden;
}

void Window::hidden(bool hidden) {

    if (hidden) {
        glfwHideWindow(_glfwWindow.get());
    }
    else {
        glfwShowWindow(_glfwWindow.get());
    }
    _hidden = hidden;
}

bool Window::cursorCaptured() const {
    return _cursorCaptured;
}

void Window::cursorCaptured(bool captured) {

    const bool captureChanged = captured != _cursorCaptured;

    if (captured && captureChanged && ImGui::GetCurrentContext()) {
        auto& io = ImGui::GetIO();

        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
    }

    _cursorCaptured = captured;

    auto window = _glfwWindow.get();

    if (captured) {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
#if defined(A3D_GL_DESKTOP)
        // Raw motion adds device counts to a virtual position. Convert its origin only.
        if (captureChanged && (_windowScale.x != 1.0f || _windowScale.y != 1.0f)
            && glfwGetInputMode(window, GLFW_RAW_MOUSE_MOTION)) {
            double x, y;
            glfwGetCursorPos(window, &x, &y);
            glfwSetCursorPos(window, x / _windowScale.x, y / _windowScale.y);
        }
#endif

        // GLFW_CURSOR_DISABLED is supposed to hide and lock the cursor,
        // but on at least Wayland + KWin it can remain visible
        static const int     w = 16, h = 16;
        static unsigned char pixels[w * h * 4] = {};
        static GLFWimage     img {w, h, pixels};
        static auto          invCursor = glfwCreateCursor(&img, 0, 0);

        glfwSetCursor(window, invCursor);
    }
    else {
        glfwSetInputMode(window, GLFW_CURSOR, _cursorHidden ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
        glfwSetCursor(window, nullptr);
    }

    if (captureChanged && _inputContext) {
        _inputContext->rebaseMouseMotion();
    }
#if !defined(A3D_WEB)
    // the next press can arrive before GLFW reports any motion at the restored cursor position
    if (captureChanged && !captured) {
        refreshCursorPosition();
    }
#endif
}

bool Window::cursorHidden() const {
    return _cursorHidden;
}

void Window::cursorHidden(bool hidden) {

    _cursorHidden = hidden;

    if (_cursorCaptured) {
        return;
    }

    glfwSetInputMode(_glfwWindow.get(), GLFW_CURSOR, hidden ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
}

bool Window::highDPIEnabled() const {
    return _highDPIEnabled;
}

// [RenderContext Public Member Functions]

bool Window::vSyncEnabled() const {
    return _vSyncEnabled;
}

void Window::vSyncEnabled(bool enabled) {
#if defined(A3D_GL_DESKTOP) || defined(A3D_GL_ES)
    glfwSwapInterval(enabled ? 1 : 0);
    _vSyncEnabled = enabled;
#elif defined(A3D_GL_WEB)
    // browser presentation timing is controlled by requestAnimationFrame /
    // the Emscripten main loop, not by glfwSwapInterval()
    if (!enabled) {
        log::w()("Vsync is not supported on web.");
    }
    _vSyncEnabled = true;
#else
    log::w()("Swap interval / vsync is not supported on this platform.");
#endif
}

// [RenderContext Internal Member Functions]

void Window::pollEvents() {
    glfwPollEvents();
}

void Window::beginFrame(const Scene& scene) {

    ImGui_ImplGlfw_NewFrame();

    // imgui's GLFW backend manages the native cursor during NewFrame and may
    // restore GLFW_CURSOR_NORMAL. reassert application-requested hiding after
    // imgui has updated its cursor state
    if (_cursorHidden && !_cursorCaptured) {
        glfwSetInputMode(_glfwWindow.get(), GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    }
}

void Window::endFrame(const Scene& scene) {}

void Window::swapBuffers() {
#if defined(A3D_GL_DESKTOP) || defined(A3D_GL_ES)
    glfwSwapBuffers(_glfwWindow.get());
#endif
}

uvec2 Window::viewportLogicalSize() const {
    return size();
}

math::uvec2 Window::framebufferSize() const {
    ivec2 size;
    glfwGetFramebufferSize(_glfwWindow.get(), &size.x, &size.y);
    return uvec2(size.x, size.y);
}

unsigned Window::defaultFramebuffer() const {
    return 0;
}

// [Internal Member Functions]

void Window::inputContext(DesktopInputContext* inputContext) {

    if (_inputContext == inputContext) {
        return;
    }

    auto previousInputContext = dynamic_cast<GLFWInputContext*>(_inputContext);
    _inputContext = inputContext;

    if (previousInputContext) {
        previousInputContext->detachedFromWindow(*this);
    }
}

GLFWwindow* Window::glfwWindow() const {
    return _glfwWindow.get();
}

// [Private Member Functions]

void Window::refreshCursorPosition() {
    double x, y;
    glfwGetCursorPos(_glfwWindow.get(), &x, &y);
    GLFWCursorPositionCallback(_glfwWindow.get(), x, y);
}

void Window::registerGLFWCallbacks() {

    if (_highDPIEnabled && UsesPixelCoordinates()) {
        glfwSetWindowContentScaleCallback(_glfwWindow.get(), GLFWContentScaleCallback);
        glfwSetCursorEnterCallback(_glfwWindow.get(), GLFWCursorEnterCallback);

        // keep this window as ImGui's mouse source even during drags outside it.
        // otherwise the GLFW backend polls native cursor positions in NewFrame().
        ImGui_ImplGlfw_CursorEnterCallback(_glfwWindow.get(), GLFW_TRUE);
    }

    glfwSetMouseButtonCallback(_glfwWindow.get(), Window::GLFWMouseButtonCallback);
    glfwSetCursorPosCallback(_glfwWindow.get(), Window::GLFWCursorPositionCallback);
    glfwSetScrollCallback(_glfwWindow.get(), Window::GLFWScrollWheelCallback);
    glfwSetKeyCallback(_glfwWindow.get(), Window::GLFWKeyCallback);
    glfwSetWindowFocusCallback(_glfwWindow.get(), Window::GLFWWindowFocusCallback);
}

void Window::unregisterGLFWCallbacks() {

    glfwSetWindowContentScaleCallback(_glfwWindow.get(), nullptr);
    glfwSetCursorEnterCallback(_glfwWindow.get(), nullptr);
    glfwSetMouseButtonCallback(_glfwWindow.get(), nullptr);
    glfwSetCursorPosCallback(_glfwWindow.get(), nullptr);
    glfwSetScrollCallback(_glfwWindow.get(), nullptr);
    glfwSetKeyCallback(_glfwWindow.get(), nullptr);
    glfwSetWindowFocusCallback(_glfwWindow.get(), nullptr);
}

// [Internal Static Member Functions]

void Window::Destroy(GLFWwindow* window) {
    glfwDestroyWindow(window);
}

// [Private Static member Functions]

void Window::GLFWContentScaleCallback(GLFWwindow* glfwWindow, float xScale, float yScale) {
    auto       window = WindowFromGLFWwindow(glfwWindow);
    const auto scale = WindowScale(xScale, yScale);
    if (window->_windowScale == scale) {
        return;
    }

    window->_windowScale = scale;

    if (window->_inputContext) {
        window->_inputContext->rebaseMouseMotion();
    }
    if (!window->cursorCaptured()) {
        GLFWCursorEnterCallback(glfwWindow, glfwGetWindowAttrib(glfwWindow, GLFW_HOVERED));
    }
}

void Window::GLFWCursorEnterCallback(GLFWwindow* glfwWindow, int entered) {
    auto window = WindowFromGLFWwindow(glfwWindow);
    if (window->cursorCaptured()) {
        return;
    }
    if (entered) {
        window->refreshCursorPosition();
    }
    else {
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
}

void Window::GLFWCursorPositionCallback(GLFWwindow* glfwWindow, double xPos, double yPos) {

    auto window = WindowFromGLFWwindow(glfwWindow);

#if defined(A3D_WEB)
    // Browser unlock is asynchronous. Ignore late virtual motion so the restored
    // cursor position becomes the first sample after rebaseMouseMotion().
    if (!window->cursorCaptured() && glfwGetInputMode(glfwWindow, GLFW_CURSOR) == GLFW_CURSOR_DISABLED) {
        return;
    }

    // with automatic resizing, GLFW cursor positions are already in logical window coordinates.
    // a fixed-size canvas can still be scaled independently by CSS.
    if (!window->_canvasAutoResizeEnabled) {
        double cssWidth;
        double cssHeight;
        if (emscripten_get_element_css_size(WEB_CANVAS_SELECTOR, &cssWidth, &cssHeight)
                == EMSCRIPTEN_RESULT_SUCCESS
            && cssWidth > 0.0 && cssHeight > 0.0) {
            const auto logicalSize = window->size();
            xPos *= logicalSize.x / cssWidth;
            yPos *= logicalSize.y / cssHeight;
        }
    }
#elif defined(A3D_GL_DESKTOP)
    if (!window->cursorCaptured() || !glfwGetInputMode(glfwWindow, GLFW_RAW_MOUSE_MOTION)) {
        xPos /= window->_windowScale.x;
        yPos /= window->_windowScale.y;
    }
#endif

    if (auto inputContext = static_cast<GLFWInputContext*>(window->_inputContext)) {
        inputContext->glfwCursorPositionEvent(xPos, yPos);
    }

    if (!window->cursorCaptured()) {
        ImGui_ImplGlfw_CursorPosCallback(glfwWindow, xPos, yPos);
    }
}

void Window::GLFWMouseButtonCallback(GLFWwindow* glfwWindow, int button, int action, int mods) {

    auto window = WindowFromGLFWwindow(glfwWindow);
    auto inputContext = static_cast<GLFWInputContext*>(window->_inputContext);

    if (!window->cursorCaptured()) {
        ImGui_ImplGlfw_MouseButtonCallback(glfwWindow, button, action, mods);
    }

    if (!inputContext) {
        return;
    }

    if (window->cursorCaptured()) {
        inputContext->glfwMouseButtonEvent(button, action, mods);
        return;
    }

    const auto a3dButton = static_cast<DesktopInputContext::MouseButton>(button);

    if (action == GLFW_PRESS) {

        if (!ImGui::GetIO().WantCaptureMouse) {
            inputContext->glfwMouseButtonEvent(button, action, mods);
        }
    }
    else if (action == GLFW_RELEASE) {

        // if A3D saw the press, it must also see the release even if
        // ImGui has captured the mouse in the meantime
        if (inputContext->mouseButtonDown(a3dButton)) {
            inputContext->glfwMouseButtonEvent(button, action, mods);
        }
    }
}

void Window::GLFWScrollWheelCallback(GLFWwindow* glfwWindow, double xOffset, double yOffset) {

    auto window = WindowFromGLFWwindow(glfwWindow);
    auto inputContext = static_cast<GLFWInputContext*>(window->_inputContext);

    if (!window->cursorCaptured()) {
        ImGui_ImplGlfw_ScrollCallback(glfwWindow, xOffset, yOffset);
    }

    if (!inputContext) {
        return;
    }

    if (window->cursorCaptured() || !ImGui::GetIO().WantCaptureMouse) {
        inputContext->glfwScrollEvent(xOffset, yOffset);
    }
}

void Window::GLFWKeyCallback(GLFWwindow* glfwWindow, int key, int scanCode, int action, int mods) {

    auto window = WindowFromGLFWwindow(glfwWindow);
    auto inputContext = static_cast<GLFWInputContext*>(window->_inputContext);

    if (!window->cursorCaptured()) {
        ImGui_ImplGlfw_KeyCallback(glfwWindow, key, scanCode, action, mods);
    }

    if (!inputContext) {
        return;
    }

    if (window->cursorCaptured()) {
        inputContext->glfwKeyEvent(key, scanCode, action, mods);
        return;
    }

    const auto a3dKey = static_cast<DesktopInputContext::Key>(key);

    if (action == GLFW_PRESS) {

        if (!ImGui::GetIO().WantCaptureKeyboard) {
            inputContext->glfwKeyEvent(key, scanCode, action, mods);
        }
    }
    else if (action == GLFW_RELEASE) {

        // if A3D saw the press, it must also see the release even if
        // ImGui has captured the keyboard in the meantime
        if (inputContext->keyDown(a3dKey)) {
            inputContext->glfwKeyEvent(key, scanCode, action, mods);
        }
    }
}

void Window::GLFWWindowFocusCallback(GLFWwindow* glfwWindow, int focused) {

    ImGui_ImplGlfw_WindowFocusCallback(glfwWindow, focused);

    if (focused == GLFW_TRUE) {
        return;
    }

    auto window = WindowFromGLFWwindow(glfwWindow);

    if (window->_inputContext) {
        window->_inputContext->releaseAllInputs();
    }
}

Window* Window::WindowFromGLFWwindow(GLFWwindow* glfwWindow) {
    return (Window*) glfwGetWindowUserPointer(glfwWindow);
}

DesktopInputContext* Window::InputContextFromGLFWWindow(GLFWwindow* glfwWindow) {
    return WindowFromGLFWwindow(glfwWindow)->_inputContext;
}

namespace {

    // [Private Non-Member Functions]

    bool InitGLFW() {

        static bool initialized = false;
        if (!initialized) {
            log::i();

            int glfwMajVers, glfwMinVers, glfwRev;
            glfwGetVersion(&glfwMajVers, &glfwMinVers, &glfwRev);
            log::i()("Starting GLFW version {}.{}.{}...", glfwMajVers, glfwMinVers, glfwRev);

            // TODO: must modify to support multiple windows
            glfwSetErrorCallback(GLFWErrorCallback);

            if (glfwInit()) {
                log::i()("GLFW Initialized.");
            }
            else {
                log::f()("Error initializing GLFW.");
                return false;
            }

            srand(time(nullptr)); // where else can we put this?

            initialized = true;
        }
        return true;
    }

    void GLFWWindowCloseCallback(GLFWwindow* glfwWindow) {
        log::i()("glfwWindow: {:p}", static_cast<void*>(glfwWindow));

        auto window = (Window*) glfwGetWindowUserPointer(glfwWindow);
        window->close();
    }

    void GLFWFramebufferSizeCallback(GLFWwindow* glfwWindow, int width, int height) {
        // 	log::d()("glfwWindow: {:p}, width: {}, height: {}", static_cast<void*>(glfwWindow), width, height);
        //
        // auto window = (GLFWWindow*) glfwGetWindowUserPointer(glfwWindow);
        // window->renderer()->viewportScaleChanged(*window);
    }

    void GLFWErrorCallback(int error, const char* description) {
        log::e()("error: {}, description: {}", error, description);
    }

    bool GetGLFWWindowMonitor(GLFWmonitor** monitor, GLFWwindow* window) {
        // https://github.com/glfw/glfw/issues/1699#issuecomment-723692566

        bool success = false;

        int windowRect[4] = {0};
        glfwGetWindowPos(window, &windowRect[0], &windowRect[1]);
        glfwGetWindowSize(window, &windowRect[2], &windowRect[3]);

        int           monitorsSize = 0;
        GLFWmonitor** monitors = glfwGetMonitors(&monitorsSize);

        GLFWmonitor* closestMonitor = NULL;
        int          maxOverlapArea = 0;

        for (int i = 0; i < monitorsSize; ++i) {

            int monitorPos[2] = {0};
            glfwGetMonitorPos(monitors[i], &monitorPos[0], &monitorPos[1]);

            const GLFWvidmode* monitorVideoMode = glfwGetVideoMode(monitors[i]);

            // https://github.com/glfw/glfw/issues/1699#issuecomment-1892387147
            int monitorRect[4] = {
                monitorPos[0],
                monitorPos[1],
                monitorVideoMode->width,
                monitorVideoMode->height,
            };

            if (!(((windowRect[0] + windowRect[2]) < monitorRect[0])
                  || (windowRect[0] > (monitorRect[0] + monitorRect[2]))
                  || ((windowRect[1] + windowRect[3]) < monitorRect[1])
                  || (windowRect[1] > (monitorRect[1] + monitorRect[3])))) {

                int intersectionRect[4] = {0};

                // x, width
                if (windowRect[0] < monitorRect[0]) {
                    intersectionRect[0] = monitorRect[0];

                    if ((windowRect[0] + windowRect[2]) < (monitorRect[0] + monitorRect[2])) {
                        intersectionRect[2] = (windowRect[0] + windowRect[2]) - intersectionRect[0];
                    }
                    else {
                        intersectionRect[2] = monitorRect[2];
                    }
                }
                else {
                    intersectionRect[0] = windowRect[0];

                    if ((monitorRect[0] + monitorRect[2]) < (windowRect[0] + windowRect[2])) {
                        intersectionRect[2] = (monitorRect[0] + monitorRect[2]) - intersectionRect[0];
                    }
                    else {
                        intersectionRect[2] = windowRect[2];
                    }
                }

                // y, height
                if (windowRect[1] < monitorRect[1]) {
                    intersectionRect[1] = monitorRect[1];

                    if ((windowRect[1] + windowRect[3]) < (monitorRect[1] + monitorRect[3])) {
                        intersectionRect[3] = (windowRect[1] + windowRect[3]) - intersectionRect[1];
                    }
                    else {
                        intersectionRect[3] = monitorRect[3];
                    }
                }
                else {
                    intersectionRect[1] = windowRect[1];

                    if ((monitorRect[1] + monitorRect[3]) < (windowRect[1] + windowRect[3])) {
                        intersectionRect[3] = (monitorRect[1] + monitorRect[3]) - intersectionRect[1];
                    }
                    else {
                        intersectionRect[3] = windowRect[3];
                    }
                }

                // https://github.com/glfw/glfw/issues/1699#issuecomment-1892387147
                //int overlap_area = intersection_rectangle[3] * intersection_rectangle[4];
                int overlapArea = intersectionRect[2] * intersectionRect[3];
                if (overlapArea > maxOverlapArea) {
                    closestMonitor = monitors[i];
                    maxOverlapArea = overlapArea;
                }
            }
        }

        if (closestMonitor) {
            *monitor = closestMonitor;
            success = true;
        }

        // true: monitor contains the monitor the window is most on
        // false: monitor is unmodified
        return success;
    }

    bool GetGLFWMouseMonitor(GLFWmonitor** monitor, GLFWwindow* window) {
        // https://github.com/glfw/glfw/issues/1699#issuecomment-723692566

        bool success = false;

        double cursorPos[2] = {0};
        glfwGetCursorPos(window, &cursorPos[0], &cursorPos[1]);

        int windowPos[2] = {0};
        glfwGetWindowPos(window, &windowPos[0], &windowPos[1]);

        int           monitorsSize = 0;
        GLFWmonitor** monitors = glfwGetMonitors(&monitorsSize);

        // convert cursor position from window coordinates to screen coordinates
        cursorPos[0] += windowPos[0];
        cursorPos[1] += windowPos[1];

        for (int i = 0; ((!success) && (i < monitorsSize)); ++i) {

            int monitorPos[2] = {0};
            glfwGetMonitorPos(monitors[i], &monitorPos[0], &monitorPos[1]);

            const GLFWvidmode* monitorVideoMode = glfwGetVideoMode(monitors[i]);

            if ((cursorPos[0] < monitorPos[0]) || (cursorPos[0] > (monitorPos[0] + monitorVideoMode->width))
                || (cursorPos[1] < monitorPos[1])
                || (cursorPos[1] > (monitorPos[1] + monitorVideoMode->height))) {

                *monitor = monitors[i];
                success = true;
            }
        }

        // true: monitor contains the monitor the mouse is on
        // false: monitor is unmodified
        return success;
    }

    bool UsesPixelCoordinates() {
#if defined(A3D_GL_DESKTOP)
        const int platform = glfwGetPlatform();
        return platform == GLFW_PLATFORM_WIN32 || platform == GLFW_PLATFORM_X11;
#else
        return false;
#endif
    }

    vec2 WindowScale(float xScale, float yScale) {
        return {math::is_finite(xScale) && xScale > 0.0f ? xScale : 1.0f,
                math::is_finite(yScale) && yScale > 0.0f ? yScale : 1.0f};
    }

    int RoundExtent(float extent) {
        // preserve zero for minimized windows and keep non-empty dimensions non-zero.
        return extent > 0.0f ? math::max(1, static_cast<int>(math::round(extent))) : 0;
    }

#ifdef A3D_WEB
    bool EnableWebCanvasAutoResize(GLFWwindow* glfwWindow) {
        // GLFW reports a missing selector as an error. only check for presence here,
        // since an initially hidden container can have zero width and height.
        double width;
        double height;
        if (emscripten_get_element_css_size(WEB_CANVAS_CONTAINER_SELECTOR, &width, &height)
            != EMSCRIPTEN_RESULT_SUCCESS) {
            return false;
        }

        const auto result = emscripten::glfw3::MakeCanvasResizable(glfwWindow, WEB_CANVAS_CONTAINER_SELECTOR);
        if (result != EMSCRIPTEN_RESULT_SUCCESS) {
            log::w()("Could not enable automatic canvas resizing: {}", result);
            return false;
        }

        return true;
    }

    void InstallWebContextMenuHandler() {
        // suppress the browser context menu over the rendering canvas.

        const auto installed = EM_ASM_INT(
            {
                const canvas = document.querySelector(UTF8ToString($0));

                if (!canvas) {
                    return 0;
                }

                canvas.oncontextmenu = event => {
                    event.preventDefault();
                    return false;
                };

                return 1;
            },
            WEB_CANVAS_SELECTOR);

        if (!installed) {
            log::e()("Error setting Emscripten context-menu handler.");
        }
    }

    void InstallWebGLContextLostHandler() {
        const auto result = emscripten_set_webglcontextlost_callback(WEB_CANVAS_SELECTOR, nullptr, false,
                                                                     [](int, const void*, void*) -> EM_BOOL {
                                                                         log::e()("WebGL context lost.");
                                                                         return EM_FALSE;
                                                                     });

        if (result != EMSCRIPTEN_RESULT_SUCCESS) {
            log::e()("Error registering WebGL context-lost callback: {}", result);
        }
    }
#endif

} // namespace
} // namespace a3d
