//
//  Scratch.cc
//  scratch
//
//  Created by Morgan Davis on 7/11/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "Scratch.h"

#include <format>
#include <limits>
#include <string>
#include <string_view>

#include "a3d/a3d.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::scratch {

namespace {

    // [Private Constants]

    const log::Level                  APP_LOG_LEVEL {log::Level::Debug};
    const uvec2                       WINDOW_SIZE {1280, 768};
    const bool                        FULLSCREEN {false};
    const bool                        ENABLE_HIGH_DPI {true};
    const RenderContext::Antialiasing ANTIALIASING {RenderContext::Antialiasing::Msaa4X};
    const bool                        ENABLE_VSYNC {false};
    const bool                        CAPTURE_CURSOR {false};
    const double                      TIMESTEP {1.0 / 120.0};
    const bool                        DARK {false};

} // namespace

// [Public Lifecycle Functions]

Scratch::Scratch(int argc, char* argv[]):
    Application(argc, argv, APP_LOG_LEVEL) {

    // Start with a full history so the first frame exercises the entire plot.
    for (size_t i = 0; i < _sine.size(); ++i) {
        samplePlots();
    }
}

Scratch::~Scratch() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> Scratch::init() {
    try {
        _window = make_unique<Window>(WINDOW_SIZE, FULLSCREEN, ENABLE_HIGH_DPI, ANTIALIASING);
        _window->vSyncEnabled(ENABLE_VSYNC);
        _window->cursorCaptured(CAPTURE_CURSOR);

        auto visualWorld = make_unique<VisualWorld>(*_window);

        visualWorld->background(Color(u8vec3 {109, 136, 164}));

        visualWorld->defaultLightingEnabled(true);

        visualWorld->surface(SphereSurface {
            .center = {0.0f, -5000.0f, 0.0f},
            .radius = 5000.0f,
        });

        visualWorld->ground(Ground {
            .fill =
                Ground::Procedural {
                    .content =
                        Ground::Procedural::Grid {
                            .color = Color::DarkGray(),
                            .minor =
                                Ground::Procedural::GridComponent {
                                    .color = {0.5f, 0.5f, 0.5f, 0.25f},
                                    .spacing = 1.0f,
                                    .lineWidthPixels = 1.0f,
                                    .reliefStrength = -0.15f,
                                },
                            .major =
                                Ground::Procedural::GridComponent {
                                    .color = {0.75f, 0.75f, 0.75f, 0.25f},
                                    .spacing = 10.0f,
                                    .lineWidthPixels = 1.0f,
                                    .reliefStrength = -0.15f,
                                },
                            .specularIntensity = 0.15f,
                            .specularExponent = 32.0f,
                        },
                },
            // .horizonHaze =
            //     Ground::HorizonHaze {
            //         .color = {0.1f, 0.1f, 0.1f, 0.5f},
            //         .angularWidth = math::radians(2.5f),
            //     },
        });

        auto physicsWorld = make_unique<PhysicsWorld>();

        auto scene =
            make_unique<Scene>(std::move(visualWorld), std::move(physicsWorld), Window::InputContext());
        scene->debugOptions(Scene::DebugOptions::ShowStatsOverlay | Scene::DebugOptions::ShowMeshBounds);

        auto groundNode = Node::NamedNode("Ground");
        groundNode->orientation(math::quaternion({1.0f, 0.0f, 0.0f}, radians(-90.0f)));
        auto groundShape = make_shared<InfinitePlanePhysicsShape>();
        auto groundBody = make_unique<PhysicsBody>(PhysicsBody::Type::Static, groundShape);
        groundNode->physicsBody(std::move(groundBody));
        scene->rootNode()->addChild(groundNode);

        auto bananaNode = Node::MeshNode(util::fs::MeshAt("banana_lod/banana_lod.gltf"));
        auto rx = math::quaternion({1.0f, 0.0f, 0.0f}, radians(90.0f));
        auto ry = math::quaternion({0.0f, 1.0f, 0.0f}, radians(90.0f));
        bananaNode->orientation(rx * ry);
        bananaNode->position({0.0f, bananaNode->extent().y * 0.5f, 0.0f});
        scene->rootNode()->addChild(bananaNode);
        _bananaNode = bananaNode;

        // auto ambientLight = make_shared<AmbientLight>(Color(0.15f));
        // auto ambientLightNode = Node::LightNode(ambientLight);
        // scene->rootNode()->addChild(ambientLightNode);
        //
        // auto pointLight = make_shared<PointLight>(Color::White());
        // pointLight->attenuation(Attenuation {
        //     .quadratic = 0.05f,
        // });
        //
        // auto pointLightNode = Node::LightNode(pointLight);
        // pointLightNode->position({5.0f, 5.0f, 5.0f});
        // scene->rootNode()->addChild(pointLightNode);

        auto cameraConfig = _cameraController.config();
        cameraConfig.moveSpeed = math::max(scene->extent());
        _cameraController.config(cameraConfig);

        _window->center();
        _window->open();

        return scene;
    }
    catch (std::exception& e) {
        log::app::f()("Exception: {}", e.what());
        return nullptr;
    }
}

SimulationConfig Scratch::simulationConfig() const {
    return {.timeStep = TIMESTEP};
}

bool Scratch::shouldContinue(const Scene& scene) {
    return _window->isOpen();
}

void Scratch::inputDidUpdate(Runner&                         runner,
                             Scene&                          scene,
                             InputContext&                   inputContext,
                             const InputContext::UpdateInfo& info) {

    Window* window = nullptr;
    if (scene.visualWorld()) {
        window = dynamic_cast<Window*>(scene.visualWorld()->renderContext());
    }

    // get input

    auto& input = static_cast<DesktopInputContext&>(inputContext);

    using Key = DesktopInputContext::Key;
    using MouseButton = DesktopInputContext::MouseButton;

    if (input.keyPressed(Key::Escape)) {
        window->close();
    }

    if (input.keyPressed(Key::T)) {
        log::app::i()("TREE:\n{}", util::string::Tree(*(scene.rootNode())));
    }

    if (input.keyPressed(Key::P)) {
        if (auto pov = scene.visualWorld()->pointOfView().lock()) {
            auto world = pov->worldPosition() + pov->worldForward() * 10.0f;
            auto screen = scene.visualWorld()->projectPoint(world);
            auto roundTrip = scene.visualWorld()->unprojectPoint(screen);

            log::app::i()("world: {}, {}, {}", world.x, world.y, world.z);
            log::app::i()("screen: {}, {}, {}", screen.x, screen.y, screen.z);
            log::app::i()("roundTrip: {}, {}, {}", roundTrip.x, roundTrip.y, roundTrip.z);

            auto visualWorld = scene.visualWorld();
            auto viewportSize = visualWorld->renderContext()->viewportLogicalSize();

            const float centerX = float(viewportSize.x) * 0.5f;
            const float centerY = float(viewportSize.y) * 0.5f;

            auto nearPoint = visualWorld->unprojectPoint({centerX, centerY, 0.0f});
            auto farPoint = visualWorld->unprojectPoint({centerX, centerY, 1.0f});
            auto rayDirection = normalize(farPoint - nearPoint);

            if (auto pov = visualWorld->pointOfView().lock()) {
                auto cameraForward = pov->worldForward();
                log::app::i()("ray: {}, {}, {}", rayDirection.x, rayDirection.y, rayDirection.z);
                log::app::i()("forward: {}, {}, {}", cameraForward.x, cameraForward.y, cameraForward.z);
                log::app::i()("dot: {}", dot(rayDirection, cameraForward));
            }
        }
    }

    if (input.keyPressed(Key::One)) {

        //auto cameraNodes = vector<Node*>();
        auto cameraNodes = vector<shared_ptr<Node>>();
        for (auto& node : scene.rootNode()->children(true)) {
            auto camera = node->camera();
            if (camera) {
                cameraNodes.push_back(node);
            }
        }

        scene.visualWorld()->pointOfView(cameraNodes[0]);
    }

    if (input.keyPressed(Key::Two)) {

        auto cameraNodes = vector<shared_ptr<Node>>();
        for (auto& node : scene.rootNode()->children(true)) {
            auto camera = node->camera();
            if (camera) {
                cameraNodes.push_back(node);
            }
        }

        scene.visualWorld()->pointOfView(cameraNodes[1]);
    }

    if (input.keyPressed(Key::Three)) {

        auto cameraNodes = vector<shared_ptr<Node>>();
        for (auto& node : scene.rootNode()->children(true)) {
            auto camera = node->camera();
            if (camera) {
                cameraNodes.push_back(node);
            }
        }

        scene.visualWorld()->pointOfView(cameraNodes[2]);
    }

    using DebugOptions = Scene::DebugOptions;

    if (input.keyPressed(Key::F)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowMeshWireframes)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowMeshWireframes));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowMeshWireframes));
        }
    }
    if (input.keyPressed(Key::B)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowMeshBounds)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowMeshBounds));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowMeshBounds));
        }
    }
    if (input.keyPressed(Key::I)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowStatsOverlay)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowStatsOverlay));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowStatsOverlay));
        }
    }
    if (input.keyPressed(Key::P)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowPhysicsBounds)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowPhysicsBounds));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowPhysicsBounds));
        }
    }
    if (input.keyPressed(Key::G)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowPhysicsWireframes)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(),
                                                     DebugOptions::ShowPhysicsWireframes));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowPhysicsWireframes));
        }
    }
    if (input.keyPressed(Key::C)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowPhysicsContactPoints)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(),
                                                     DebugOptions::ShowPhysicsContactPoints));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(),
                                                  DebugOptions::ShowPhysicsContactPoints));
        }
    }
    if (input.keyPressed(Key::N)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowPhysicsNormals)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowPhysicsNormals));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowPhysicsNormals));
        }
    }

    if (input.keyPressed(Key::V)) {
        window->vSyncEnabled(!window->vSyncEnabled());
    }

    if (input.keyPressed(Key::Backslash)) {
        util::snapshot::SaveSnapshot(*window);
    }

    if (input.keyPressed(Key::Slash)) {
        window->cursorCaptured(!(window->cursorCaptured()));
    }

    if (auto pov = scene.visualWorld()->pointOfView().lock(); pov && _window->cursorCaptured()) {
        _cameraController.update(*pov, input, info.deltaTime);
    }
}

void Scratch::sceneWillStep(Runner& runner, Scene& scene, const Scene::StepInfo& info) {

    samplePlots();

    if (auto bananaNode = _bananaNode.lock()) {
        const float speed = static_cast<float>(_reverse ? _degreesPerSecond : -_degreesPerSecond);
        const float rotation = static_cast<float>(info.deltaTime) * radians(speed);
        const auto  rotationY = math::quaternion({0.0f, 1.0f, 0.0f}, rotation);
        bananaNode->orientation(rotationY * bananaNode->orientation());
    }
}

void Scratch::frameDidBegin(Runner& runner, Scene& scene, VisualWorld&, const VisualWorld::RenderInfo& info) {

    // Keep these controls available even when the main panel ignores input.
    {
        ui::Panel layout("scratch-layout", {.padding = {.bottom = 12.0f, .right = 12.0f},
                                            .anchor = ui::Panel::Anchor::BottomRight,
                                            .scale = 0.75f});
        layout.section("main panel", {}, {.top = 0.0f, .bottom = 4.0f});

        const auto scaleOption = [&](string_view label, float scale) {
            if (layout.option(label, _panelScale == scale)) {
                _panelScale = scale;
            }
        };
        layout.segmentedRow(4);
        scaleOption("0.75x", 0.75f);
        scaleOption("1x", 1.0f);
        scaleOption("1.25x", 1.25f);
        scaleOption("1.5x", 1.5f);
        layout.toggle("interactive", _panelInteractive, {.top = 4.0f});
        layout.slider("max height", _panelMaxHeight, 120, 400);
    }

    // The bottom-right controls stay at a fixed scale as the main panel changes size.
    constexpr float LAYOUT_SPACE {92.0f};
    ui::Panel panel("scratch", {.padding = {.top = 12.0f, .bottom = LAYOUT_SPACE / _panelScale, .right = 12.0f},
                                .scale = _panelScale,
                                .interactive = _panelInteractive,
                                .maxHeight = static_cast<float>(_panelMaxHeight)});

    if (panel.section("plots", std::format("{} samples", _sine.size()), {.collapsible = true},
                      {.top = 0.0f, .bottom = 2.0f})) {
        const size_t oldest = _plotStep % _sine.size();
        const size_t latest = oldest == 0 ? _sine.size() - 1 : oldest - 1;
        const auto noise = math::is_finite(_noise[latest]) ? std::format("{:.2f}", _noise[latest]) : "--";

        panel.indent();
        panel.plot(_sine, {.label = "sine",
                           .value = std::format("{:.2f}", _sine[latest]),
                           .minimum = -1.0f,
                           .maximum = 1.0f,
                           .offset = oldest});
        panel.plot(_noise, {.label = "noise", .value = noise, .height = 24.0f, .offset = oldest});
        panel.plot(_spikes, {.label = "spikes",
                             .value = std::format("{:.2f}", _spikes[latest]),
                             .height = 24.0f,
                             .minimum = 0.0f,
                             .offset = oldest});
        panel.plot(_steps, {.label = "steps",
                            .value = std::format("{:.0f}", _steps[latest]),
                            .height = 24.0f,
                            .minimum = 0.0f,
                            .maximum = 4.0f,
                            .offset = oldest,
                            .markers = _markers,
                            .stepped = true});
        panel.plot({}, {.label = "empty", .value = "unavailable", .height = 24.0f});
        panel.unindent();
    }

    const bool paused = runner.simulationPaused();
    const auto step = to_string(info.simulationStepCount);
    if (panel.section("simulation", paused ? "paused" : "step " + step,
                      {.uppercase = true, .collapsible = true})) {
        panel.indent();
        panel.value("step #", step);
        panel.row(2);
        if (panel.button(paused ? "Resume" : "Pause")) {
            runner.simulationPaused(!paused);
        }
        if (panel.button("Step")) {
            runner.simulationPaused(true);
            runner.requestSimulationStep();
        }
        panel.text("Step pauses, then advances.", {.top = 2.0f, .bottom = 6.0f});

        float scale = static_cast<float>(runner.timeScale());
        if (panel.slider("time scale", scale, 0.1f, 2.0f, "%.2fx")) {
            runner.timeScale(scale);
        }
        const auto preset = [&](string_view label, float value) {
            if (panel.subOption(label, scale == value)) {
                runner.timeScale(value);
            }
        };
        panel.indent(8.0f);
        panel.segmentedRow(4);
        preset("0.25x", 0.25f);
        preset("0.5x", 0.5f);
        preset("1x", 1.0f);
        preset("2x", 2.0f);
        panel.unindent();
        panel.unindent();
    }

    const auto speed = to_string(_degreesPerSecond) + " deg/s";
    if (panel.section("banana", speed, _bananaExpanded)) {
        panel.indent();
        panel.segmentedRow(2);
        if (panel.option("Forward", !_reverse)) {
            _reverse = false;
        }
        if (panel.option("Reverse", _reverse)) {
            _reverse = true;
        }
        panel.slider("speed", _degreesPerSecond, 1, 180, "%d deg/s");
        panel.unindent();
    }

    using Debug = Scene::DebugOptions;
    const auto enabled = [&](Debug flag) {
        return util::bitmask::contains(scene.debugOptions(), flag);
    };
    const int active = enabled(Debug::ShowMeshBounds) + enabled(Debug::ShowMeshWireframes)
                       + enabled(Debug::ShowStatsOverlay);
    if (panel.section("display", to_string(active) + " active",
                      {.collapsible = true, .initiallyExpanded = false, .showSummaryWhenExpanded = true})) {
        const auto debugToggle = [&](string_view label, Debug flag) {
            bool checked = enabled(flag);
            if (panel.toggle(label, checked)) {
                const auto options = scene.debugOptions();
                scene.debugOptions(checked ? util::bitmask::add(options, flag)
                                           : util::bitmask::remove(options, flag));
            }
        };
        panel.indent();
        debugToggle("mesh bounds", Debug::ShowMeshBounds);
        debugToggle("wireframe", Debug::ShowMeshWireframes);
        debugToggle("stats", Debug::ShowStatsOverlay);
        panel.unindent();
    }

    panel.spacer(8.0f);
    const auto pointer = panel.hovered() ? "over panel" : "outside panel";
    panel.value("pointer", _panelInteractive ? pointer : "ignored");
}

// [Private Member Functions]

void Scratch::samplePlots() {

    constexpr array<float, 8> STEPS {1, 2, 1, 0, 4, 2, 3, 1};
    const size_t tick = _plotStep++;
    const size_t i = tick % _sine.size();
    const float noise = static_cast<float>(_random() % 1000) / 1000.0f;

    _sine[i] = math::sin(math::TWO_PI * static_cast<float>(tick % 120) / 120.0f);
    _noise[i] = tick % 96 < 10 ? numeric_limits<float>::quiet_NaN() : noise;
    _spikes[i] = tick % 53 == 0 ? 1.0f : 0.1f + noise * 0.1f;
    _steps[i] = STEPS[(tick / 15) % STEPS.size()];
    _markers[i] = tick % 120 == 60 ? 1.0f : 0.0f;
}

} // namespace sandbox::scratch
