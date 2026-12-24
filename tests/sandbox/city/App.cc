//  App.cc
//  city

#include "App.h"

#include <charconv>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "a3d/Color.h"
#include "a3d/render/context/Window.h"
#include "a3d/scene/Node.h"
#include "a3d/ui/Panel.h"
#include "a3d/util/Bitmask.h"
#include "a3d/visual/camera/PerspectiveCamera.h"
#include "a3d/visual/light/AmbientLight.h"
#include "a3d/visual/light/DirectionalLight.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::city {

namespace {

    constexpr float FOV = PI_OVER_4;
    const Color     SKY {"#CCE5FA"};

} // namespace

// [Public Lifecycle Functions]

App::App(int argc, char* argv[]):
    Application(argc, argv, log::Level::Info) {}

App::~App() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> App::init() {
    for (const auto& arg : args()) {
        if (arg.starts_with("--seed=")) {
            const auto end = arg.data() + arg.size();
            const auto [ptr, error] = from_chars(arg.data() + 7, end, _seed);
            if (error != errc {} || ptr != end) {
                throw invalid_argument("Expected --seed=<unsigned integer>.");
            }
        }
    }

    _window = make_unique<Window>(uvec2 {1280, 720}, false);
    _window->title("city");
    _window->vSyncEnabled(false);
    _window->cursorCaptured(false);

    auto world = make_unique<VisualWorld>(*_window);
    world->background(SKY);
    world->surface(PlaneSurface {});
    world->ground(Ground {.fill = Material::DiffuseMaterial(Color {"#506987"})});

    auto scene = make_unique<Scene>(std::move(world), nullptr, Window::InputContext());
    scene->debugOptions(Scene::DebugOptions::ShowStatsOverlay);
    const auto& root = scene->rootNode();

    auto config = _controller.config();
    config.invertPitch = true;
    config.minPitch = radians(4.0f);
    config.minDistance = 1.0f;
    config.maxDistance = 5000.0f;
    _controller.config(config);
    _camera = Node::CameraNode(make_shared<PerspectiveCamera>(0.1f, 10000.0f, FOV));
    root->addChild(_camera);
    scene->visualWorld()->pointOfView(_camera);
    resetView();

    root->addChild(Node::LightNode(make_shared<AmbientLight>(Color {"#7897BE"})));
    auto sun = Node::LightNode(make_shared<DirectionalLight>(Color {"#FFF3DF"}));
    sun->transform(inverse(look_at({-3, 9, 6}, {0, 0, 0}, {0, 1, 0})));
    root->addChild(sun);

    _city = make_unique<City>(*root, _seed);
    _window->center();
    _window->open();
    return scene;
}

bool App::shouldContinue(const Scene&) {
    return _window->isOpen();
}

void App::inputDidUpdate(Runner&, Scene&, InputContext& inputContext, const InputContext::UpdateInfo&) {
    auto& input = static_cast<DesktopInputContext&>(inputContext);
    if (input.keyPressed(DesktopInputContext::Key::Escape)) {
        _window->close();
    }

    const auto height = _window->viewportLogicalSize().y;
    if (height) {
        const auto result = _controller.update(input, FOV, float(height));
        _window->cursorCaptured(result.pointerDragging);
        if (result.cameraChanged) {
            _autoOrbit = false;
        }
    }
}

void App::frameDidBegin(Runner&, Scene& scene, VisualWorld& world, const VisualWorld::RenderInfo& info) {
    const double dt = info.simulationTime - _lastTime;
    _lastTime = info.simulationTime;
    if (_autoOrbit) {
        auto view = _controller.view();
        view.yaw = math::mod(view.yaw + float(dt) * radians(4.0f), TWO_PI);
        _controller.view(view);
    }

    drawPanel(scene);
    _controller.apply(*_camera);

    // Keep the depth gradient visible from downtown to the widest overview.
    if (_fog) {
        const float distance = math::max(30.0f, _controller.view().distance);
        world.fog(Fog {.color = SKY,
                       .startDistance = 0.68f * distance,
                       .endDistance = 1.55f * distance,
                       .transitionExponent = 1.4f});
    }
    else {
        world.fog(nullopt);
    }
}

// [Private Member Functions]

void App::resetView() {
    _autoOrbit = false;
    const ext::TurntableCameraController::View view {.target = vec3 {0, 1.8f, 0},
                                                     .yaw = radians(32.0f),
                                                     .pitch = radians(26.0f),
                                                     .distance = 34.0f};
    _controller.view(view);
    _controller.apply(*_camera);
}

void App::frameCity() {
    const auto pixels = _window->framebufferSize();
    if (!pixels.x || !pixels.y) {
        return;
    }

    // Fit individual blocks to avoid framing the empty corners of the city.
    _controller.apply(*_camera);
    const auto  rotation = transpose(mat3(_camera->transform()));
    const float tanY = math::tan(FOV * 0.5f);
    const float tanX = tanY * float(pixels.x) / float(pixels.y);
    auto        view = _controller.view();
    view.target = vec3 {0, 0, 0};
    view.distance = 0;
    for (const auto& bounds : _city->blockBounds()) {
        for (float x : {bounds.min.x, bounds.max.x}) {
            for (float y : {bounds.min.y, bounds.max.y}) {
                for (float z : {bounds.min.z, bounds.max.z}) {
                    const auto p = rotation * vec3 {x, y, z};
                    const auto fit = math::max(math::abs(p.x) / tanX, math::abs(p.y) / tanY);
                    view.distance = math::max(view.distance, p.z + fit * 1.1f);
                }
            }
        }
    }
    _controller.view(view);
}

void App::drawPanel(Scene& scene) {
    ui::Panel panel("city", {.width = 228.0f, .margin = 12.0f});
    panel.section("city", {}, {.top = 0.0f, .bottom = 6.0f});
    panel.value("seed", to_string(_seed));
    panel.value("buildings", to_string(_city->buildingCount()));
    panel.segmentedRow(City::SIZES.size());
    for (const auto count : City::SIZES) {
        const bool selected = count == _city->buildingCount();
        if (panel.option(to_string(count / 1024) + "K", selected) && !selected) {
            _city->show(count, _city->mode());
            frameCity();
        }
    }

    panel.section("meshes");
    panel.segmentedRow(2);
    if (panel.option("Unique", _city->mode() == City::Mode::Unique)) {
        _city->show(_city->buildingCount(), City::Mode::Unique);
    }
    if (panel.option("Shared", _city->mode() == City::Mode::Shared)) {
        _city->show(_city->buildingCount(), City::Mode::Shared);
    }
    panel.value("active", to_string(_city->activeMeshCount()), {.top = 6.0f});
    panel.value("retained", to_string(_city->retainedMeshCount()));
    if (panel.button("Purge unused")) {
        _city->purgeUnused();
    }

    panel.section("view");
    panel.row(2);
    if (panel.button("Reset View")) {
        resetView();
    }
    if (panel.button("Frame City")) {
        frameCity();
    }
    panel.toggle("auto orbit", _autoOrbit, {.top = 6.0f});
    panel.toggle("fog", _fog);
    constexpr auto stats = Scene::DebugOptions::ShowStatsOverlay;
    const auto     options = scene.debugOptions();
    bool           enabled = util::bitmask::contains(options, stats);
    if (panel.toggle("stats", enabled)) {
        scene.debugOptions(enabled ? util::bitmask::add(options, stats)
                                   : util::bitmask::remove(options, stats));
    }
}

} // namespace sandbox::city
