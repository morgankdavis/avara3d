//
//  App.cc
//  ballpit
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "App.h"

#include <array>
#include <string>
#include <utility>

#include "a3d/Color.h"
#include "a3d/physics/PhysicsBody.h"
#include "a3d/physics/PhysicsWorld.h"
#include "a3d/render/context/Window.h"
#include "a3d/scene/HitTestResult.h"
#include "a3d/scene/Node.h"
#include "a3d/ui/Panel.h"
#include "a3d/visual/camera/PerspectiveCamera.h"
#include "a3d/visual/light/AmbientLight.h"
#include "a3d/visual/light/DirectionalLight.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::ballpit {

namespace {

    constexpr float FOV = PI_OVER_4;
    constexpr array COUNTS {1024u, 2048u, 4096u, 8192u, 16384u, 32768u};

} // namespace

// [Public Lifecycle Functions]

App::App(int argc, char* argv[]):
    Application(argc, argv, log::Level::Info),
    _window {},
    _pit {},
    _camera {},
    _controller {},
    _pendingExplosion {},
    _count {COUNTS.front()},
    _resetRequested {false},
    _allowResting {false},
    _restitution {0.6f},
    _speed {6},
    _glassVisible {true},
    _gravity {9.81f},
    _strength {12.0f},
    _radius {5.0f} {}

App::~App() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> App::init() {
    _window = make_unique<Window>(uvec2 {1280, 720}, false);
    _window->title("ballpit");
    _window->vSyncEnabled(false);
    _window->cursorCaptured(false);

    auto world = make_unique<VisualWorld>(*_window);
    world->statsPanelVisible(true);
    world->background(Color {"#101829"});

    auto physics = make_unique<PhysicsWorld>();
    physics->gravity({0, -_gravity, 0});

    auto        scene = make_unique<Scene>(std::move(world), std::move(physics), Window::InputContext());
    const auto& root = scene->rootNode();

    auto config = _controller.config();
    config.invertPitch = true;
    config.minDistance = 1.0f;
    config.maxDistance = 100.0f;
    _controller.config(config);
    _camera = Node::CameraNode(make_shared<PerspectiveCamera>(0.1f, 500.0f, FOV));
    root->addChild(_camera);
    scene->visualWorld()->pointOfView(_camera);
    resetView();

    root->addChild(Node::LightNode(make_shared<AmbientLight>(Color {"#8798B5"})));
    auto key = Node::LightNode(make_shared<DirectionalLight>(Color {"#FFF5E9"}));
    key->transform(inverse(look_at({-4, 7, 5}, {0, 0, 0}, {0, 1, 0})));
    root->addChild(key);
    auto rim = Node::LightNode(make_shared<DirectionalLight>(Color {"#92BFFF"}));
    rim->transform(inverse(look_at({4, -2, -7}, {0, 0, 0}, {0, 1, 0})));
    root->addChild(rim);

    _pit = make_unique<BallPit>(*root);
    _pit->reset(_count, _allowResting, _restitution);
    _window->center();
    _window->open();
    return scene;
}

SimulationConfig App::simulationConfig() const {
    // keep input responsive when a large population exceeds the fixed-step budget
    return {.timeStep = 1.0 / 120.0, .maxCatchUpSteps = 2};
}

bool App::shouldContinue(const Scene&) {
    return _window->isOpen();
}

void App::runnerUpdate(Runner& runner, Scene&, const Runner::UpdateInfo&) {
    // reset even while paused, before input or physics can act on the new population
    if (_resetRequested) {
        _resetRequested = false;
        _pendingExplosion.reset();
        _pit->reset(_count, _allowResting, _restitution);
        runner.resetSimulation();
    }
}

void App::inputDidUpdate(Runner&       runner,
                         Scene&        scene,
                         InputContext& inputContext,
                         const InputContext::UpdateInfo&) {
    auto& input = static_cast<DesktopInputContext&>(inputContext);
    if (input.keyPressed(DesktopInputContext::Key::Escape)) {
        _window->close();
        return;
    }

    const auto size = _window->viewportLogicalSize();
    if (!size.x || !size.y) {
        return;
    }

    const auto result = _controller.update(input, FOV, float(size.y));
    _window->cursorCaptured(result.pointerDragging);
    if (result.orbitButtonClick && !runner.simulationPaused()) {
        pickBall(scene, result.orbitButtonClick->position);
    }
}

void App::sceneWillStep(Runner&, Scene&, const Scene::StepInfo& info) {
    _pit->rotateBy(radians(float(_speed)) * float(info.deltaTime));
    if (_pendingExplosion) {
        _pit->explode(*_pendingExplosion, _radius, _strength);
        _pendingExplosion.reset();
    }
}

void App::frameDidBegin(Runner& runner, Scene& scene, VisualWorld&, const VisualWorld::RenderInfo&) {
    drawPanel(runner, scene);
    _controller.apply(*_camera);
}

// [Private Member Functions]

void App::resetView() {
    const ext::TurntableCameraController::View view {.target = vec3 {0.0f},
                                                     .yaw = radians(30.0f),
                                                     .pitch = radians(17.0f),
                                                     .distance = 24.5f};
    _controller.view(view);
    _controller.apply(*_camera);
}

void App::pickBall(const Scene& scene, const vec2& position) {
    const auto& world = *scene.visualWorld();
    const auto  from = world.unprojectPoint({position.x, position.y, 0.0f});
    const auto  to = world.unprojectPoint({position.x, position.y, 1.0f});

    // all hits are ordered nearest first. Look through the kinematic walls
    const auto hits = scene.physicsWorld()->rayTest(from, to, {.searchMode = HitTestSearchMode::All});
    for (const auto& hit : hits) {
        const auto node = hit.node();
        if (node && node->physicsBody() && node->physicsBody()->type() == PhysicsBody::Type::Dynamic) {
            _pendingExplosion = hit.worldCoordinates();
            return;
        }
    }
}

void App::drawPanel(Runner& runner, Scene& scene) {
    ui::Panel panel("ballpit", {.width = 240.0f, .padding = {.top = 12.0f, .right = 12.0f}});
    panel.section("balls", {}, {.top = 0.0f, .bottom = 6.0f});
    panel.segmentedRow(COUNTS.size());
    for (const auto count : COUNTS) {
        const bool selected = count == _count;
        if (panel.option(to_string(count / 1024) + "K", selected) && !selected) {
            _count = count;
            _resetRequested = true;
        }
    }
    bool changed = panel.toggle("allow resting", _allowResting, {.top = 6.0f});
    changed |= panel.slider("restitution", _restitution, 0.0f, 1.0f);
    if (changed) {
        _pit->configureBalls(_allowResting, _restitution);
    }

    panel.section("enclosure");
    panel.slider("rotation", _speed, -30, 30, "%d deg/s");
    if (panel.toggle("glass visible", _glassVisible)) {
        _pit->glassVisible(_glassVisible);
    }

    panel.section("physics");
    if (panel.slider("gravity", _gravity, 0.0f, 20.0f, "%.2f")) {
        scene.physicsWorld()->gravity({0, -_gravity, 0});
    }

    panel.section("explosion");
    panel.text("Click a ball to explode.");
    panel.slider("strength", _strength, 0.0f, 24.0f, "%.1f");
    panel.slider("radius", _radius, 1.0f, 10.0f, "%.1f m");

    panel.section("simulation");
    panel.row(2);
    const bool paused = runner.simulationPaused();
    if (panel.button(paused ? "Resume" : "Pause")) {
        runner.simulationPaused(!paused);
        _pendingExplosion.reset();
    }
    if (panel.button("Reset")) {
        _resetRequested = true;
    }

    panel.section("view");
    if (panel.button("Reset View")) {
        resetView();
    }
    auto& world = *scene.visualWorld();
    bool  stats = world.statsPanelVisible();
    if (panel.toggle("stats", stats, {.top = 6.0f})) {
        world.statsPanelVisible(stats);
    }
}

} // namespace sandbox::ballpit
