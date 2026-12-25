//  App.cc
//  wave

#include "App.h"

#include <array>
#include <exception>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "a3d/a3d.h"
#include "a3d/util/Bitmask.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::wave {

namespace {

    // using Riders = Wave::Riders;
    // constexpr array  TOUR {Riders::Ducks, Riders::Balls, Riders::Fruit, Riders::None};
    constexpr double STAGE_SECONDS = 6.0;

} // namespace

// [Public Lifecycle Functions]

App::App(int argc, char* argv[]):
    Application(argc, argv, log::Level::Info) {}

App::~App() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> App::init() {
    _window = make_unique<Window>(uvec2 {1280, 720}, false);
    _window->title("wave");
    _window->vSyncEnabled(false);
    _window->cursorCaptured(false);

    auto world = make_unique<VisualWorld>(*_window);
    world->background(Color::Black());

    // darken the troughs with height-dependent haze. the entire wave shares
    // one box, one material and one vertex buffer.
    world->surface(PlaneSurface {.height = -5.5f});
    world->atmosphere(Atmosphere {.scaleHeight = 4.2f,
                                  .haze = Atmosphere::Haze {.color = Color {"#0D234B"}, .density = 0.25f}});

    auto scene = make_unique<Scene>(std::move(world), nullptr, Window::InputContext());
    scene->debugOptions(Scene::DebugOptions::ShowStatsOverlay);
    const auto& root = scene->rootNode();

    auto camera = Node::CameraNode(make_shared<OrthographicCamera>(0.1f, 400.0f, 65.0f));
    camera->transform(inverse(look_at({27, 68, 123}, {0, 0, 0}, {0, 1, 0})));
    root->addChild(camera);
    scene->visualWorld()->pointOfView(camera);

    root->addChild(Node::LightNode(make_shared<AmbientLight>(Color(0.24f, 0.28f, 0.34f))));
    auto sun = Node::LightNode(make_shared<DirectionalLight>());
    sun->transform(inverse(look_at({4, 9, -4}, {0, 0, 0}, {0, 1, 0})));
    root->addChild(sun);

    _wave = make_unique<Wave>(*root);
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
}

void App::frameDidBegin(Runner& runner, Scene& scene, VisualWorld&, const VisualWorld::RenderInfo& info) {
    _wave->update(info.simulationTime);

    // only load the riders for the stage reached by the last completed step.
    const auto previousStage = _stage;
    while (_playing && info.simulationTime >= _nextStageTime) {
        ++_stage;
        _nextStageTime += STAGE_SECONDS;
        // _playing = _stage + 1 < TOUR.size();
    }
    // if (_stage != previousStage) {
    //     show(TOUR[_stage]);
    // }

    ui::Panel panel("wave", {.width = 192.0f, .padding = {.top = 12.0f, .right = 12.0f}});
    panel.section("wave", {}, {.top = 0.0f, .bottom = 6.0f});

    // keep a 2:1 grid and the same footprint at every density.
    const auto gridOption = [&](string_view label, unsigned columns) {
        if (panel.option(label, _wave->columns() == columns)) {
            _wave->columns(columns);
        }
    };
    panel.value("cubes", to_string(_wave->cubeCount()));
    panel.segmentedRow(6);
    gridOption("1K", 46);
    gridOption("2K", 64);
    gridOption("4K", 90);
    gridOption("8K", 128);
    gridOption("16K", 180);
    gridOption("32K", 256);

    // auto&       material = _wave->cubeMaterial();
    // const auto* specular = get_if<Color>(&material.specular());
    // float       strength = specular ? specular->r() : 0.0f;
    // float       exponent = material.specularExponent();
    // if (panel.slider("specular", strength, 0.0f, 1.0f, "%.2f", {.top = 8.0f})) {
    //     material.specular(strength > 0.0f ? Material::Property {Color(strength)} : Material::Property {});
    // }
    // if (panel.slider("sharpness", exponent, 1.0f, 16.0f, "%.1f")) {
    //     material.specularExponent(exponent);
    // }

    // const auto riderOption = [&](string_view label, Riders kind) {
    //     if (panel.option(label, _wave->riders() == kind)) {
    //         _playing = false;
    //         show(kind);
    //     }
    // };
    // panel.value("riders", to_string(_wave->riderCount()), {.top = 10.0f});
    // panel.segmentedRow(3);
    // riderOption("Ducks", Riders::Ducks);
    // riderOption("Balls", Riders::Balls);
    // riderOption("Fruit", Riders::Fruit);
    //
    // panel.row(2);
    // if (panel.button("Remove 1")) {
    //     _playing = false;
    //     _wave->removeLastRider();
    // }
    // if (panel.button("Clear")) {
    //     _playing = false;
    //     show(Riders::None);
    // }

    panel.spacer(8.0f);
    panel.row(1);
    const bool paused = runner.simulationPaused();
    if (panel.button(paused ? "Resume" : "Pause")) {
        runner.simulationPaused(!paused);
    }
    // if (panel.button(_playing ? "Stop tour" : "Tour")) {
    //     _playing = !_playing;
    //     if (_playing) {
    //         runner.simulationPaused(false);
    //         _stage = 0;
    //         _nextStageTime = info.simulationTime + STAGE_SECONDS;
    //         show(TOUR.front());
    //     }
    // }

    constexpr auto stats = Scene::DebugOptions::ShowStatsOverlay;
    const auto     options = scene.debugOptions();
    bool           enabled = util::bitmask::contains(options, stats);
    if (panel.toggle("stats", enabled, {.top = 6.0f})) {
        scene.debugOptions(enabled ? util::bitmask::add(options, stats)
                                   : util::bitmask::remove(options, stats));
    }
}

// [Private Member Functions]

// void App::show(Riders kind) {
//     try {
//         _wave->replaceRiders(kind);
//     }
//     catch (const exception& e) {
//         _playing = false;
//         log::app::e()("Unable to switch riders: {}", e.what());
//     }
// }

} // namespace sandbox::wave
