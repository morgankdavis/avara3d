//
//  AppUI.cc
//  janus
//
//  Created by Morgan Davis on 8/30/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "App.h"

#include <algorithm>
#include <map>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "a3d/a3d.h"

#include "Constants.h"

using namespace a3d;
using namespace a3d::math;

namespace demo::janus {

namespace {

    // [Private Constants]

    constexpr unsigned FULL_PANEL_MIN_WIDTH {560};
    constexpr float    PANEL_WIDTH_AT_80_PERCENT {948.0f};

    // [Private Non-Member Functions]

    float PanelScale(float width) {

        if (width < FULL_PANEL_MIN_WIDTH) {
            return math::remap_01(320.0f, FULL_PANEL_MIN_WIDTH - 1, 0.6f, 0.7f, width);
        }
        if (width < PANEL_WIDTH_AT_80_PERCENT) {
            return math::remap_01(FULL_PANEL_MIN_WIDTH, PANEL_WIDTH_AT_80_PERCENT, 0.7f, 0.8f, width);
        }
        return math::remap_01(PANEL_WIDTH_AT_80_PERCENT, 1280.0f, 0.8f, 1.0f, width);
    }

    auto DynamicLightNodes(const Scene& scene) {
        return scene.rootNode()->children(true) | std::views::filter([](const auto& node) {
                   const auto* light = node->light().get();
                   return dynamic_cast<const SpotLight*>(light) || dynamic_cast<const PointLight*>(light)
                          || dynamic_cast<const DirectionalLight*>(light);
               });
    }

} // namespace

// [App Private Types]

struct App::LightingControls {
    struct LightGroup {
        using Light = std::variant<std::shared_ptr<SpotLight>, std::shared_ptr<PointLight>>;

        struct Source {
            Light light;
            float initialIntensity;
        };

        float               scale {1.0f};
        std::vector<Source> sources;

        void applyScale() const {
            for (const auto& [light, initialIntensity] : sources) {
                std::visit(
                    [&](const auto& source) {
                        source->intensity(initialIntensity * scale);
                    },
                    light);
            }
        }
    };

    std::shared_ptr<AmbientLight>     ambient;
    float                             initialAmbient {0.0f};
    std::map<std::string, LightGroup> groups;

    int                                    warmth {0};
    std::map<std::shared_ptr<Light>, vec4> initialColors;

    void applyWarmth() const {
        // interpolate in linear RGB. half strength gives sRGB #FFF5E8 on white
        static const Color WARM {"#FFEACD"};
        const auto         tint = math::lerp_linear_rgba(vec4 {1.0f}, WARM.rgba(), warmth / 100.0f);

        for (const auto& [light, initialColor] : initialColors) {
            light->color(Color {initialColor * tint});
        }
    }
};

// [App Private Member Functions]

void App::initLightingControls(Scene& scene) {

    _lightingControls = std::make_shared<LightingControls>();
    auto& controls = *_lightingControls;

    for (const auto& node : scene.rootNode()->childrenView()) {
        if (auto ambient = std::dynamic_pointer_cast<AmbientLight>(node->light())) {
            controls.ambient = ambient;
            controls.initialAmbient = ambient->color().r();
            break;
        }
    }

    // capture each light's authored intensity separately. the Evora spots share one slider
    constexpr std::string_view PREFIX {"light_"};
    for (const auto& node : DynamicLightNodes(scene)) {
        const auto& light = node->light();
        controls.initialColors.try_emplace(light, light->color().rgba());

        const auto& name = node->name();
        if (!name || !name->starts_with(PREFIX)) {
            continue;
        }

        const auto label = name->starts_with("light_evora_") ? "evora" : name->substr(PREFIX.size());
        if (auto spot = std::dynamic_pointer_cast<SpotLight>(light)) {
            controls.groups[label].sources.push_back({spot, spot->intensity()});
        }
        else if (auto point = std::dynamic_pointer_cast<PointLight>(light)) {
            controls.groups[label].sources.push_back({point, point->intensity()});
        }
    }
}

bool App::drawPanel() {

    const float PANEL_WIDTH {200.0f};

    auto& scene = App::scene();
    auto& visualWorld = *scene.visualWorld();

    const auto width = _window->viewportLogicalSize().x;
    const bool compact = width < FULL_PANEL_MIN_WIDTH;
    if (_lastPanelViewportWidth != width) {
        const float scale = PanelScale(static_cast<float>(width));
        if (visualWorld.statsPanelConfig().scale != scale) {
            auto config = visualWorld.statsPanelConfig();
            config.scale = scale;
            visualWorld.statsPanelConfig(config);
        }
        visualWorld.statsPanelVisible(!compact);
        _lastPanelViewportWidth = width;
    }

    // keep the full panel's scroll position separate from the compact tabs
    const char* id = compact ? "actions" : "controls";
    ui::Panel panel(id, {.width = PANEL_WIDTH,
                         .padding = {.top = 12.0f, .bottom = 12.0f, .right = 12.0f},
                         .scale = visualWorld.statsPanelConfig().scale});

    // -- action --

    if (!compact) {
        panel.section("action", {.bold = true}, {.top = 0.0f, .bottom = 12.0f});
        panel.indent();
    }

    panel.beginTabs(3);
    if (panel.tab("Drop", _action == Action::Drop)) {
        _action = Action::Drop;
    }
    if (panel.tab("Throw", _action == Action::Throw)) {
        _action = Action::Throw;
    }
    if (panel.tab("Poke", _action == Action::Poke)) {
        _action = Action::Poke;
    }

    panel.row(3);
    switch (_action) {
        case Action::Drop:
            if (panel.radio("Rocks", _dropAction == DropAction::Rocks)) {
                _dropAction = DropAction::Rocks;
            }
            if (panel.radio("Coins", _dropAction == DropAction::Coins)) {
                _dropAction = DropAction::Coins;
            }
            if (panel.radio("Balls", _dropAction == DropAction::Balls)) {
                _dropAction = DropAction::Balls;
            }
            break;
        case Action::Throw:
            if (panel.radio("Hammer", _throwAction == ThrowAction::Hammer)) {
                _throwAction = ThrowAction::Hammer;
            }
            if (panel.radio("Hula", _throwAction == ThrowAction::Hula)) {
                _throwAction = ThrowAction::Hula;
            }
            if (panel.radio("Duck", _throwAction == ThrowAction::Duck)) {
                _throwAction = ThrowAction::Duck;
            }
            break;
        case Action::Poke:
            if (panel.radio("Soft", _pokiness == Pokiness::Soft)) {
                _pokiness = Pokiness::Soft;
            }
            if (panel.radio("Hard", _pokiness == Pokiness::Hard)) {
                _pokiness = Pokiness::Hard;
            }
            if (panel.radio("Flip", _pokiness == Pokiness::Flip)) {
                _pokiness = Pokiness::Flip;
            }
            break;
    }
    panel.endTabs();
    if (compact) {
        return panel.hovered();
    }
    panel.unindent();

    auto& runner = App::runner();
    auto& physicsWorld = *scene.physicsWorld();
    auto& input = static_cast<DesktopInputContext&>(*scene.inputContext());

    // -- simulation --

    panel.section("simulation", {.bold = true}, {.top = 12.0f, .bottom = 6.0f});
    panel.indent();

    const bool paused = runner.simulationPaused();

    panel.value("state", paused ? "paused" : "running");
    panel.spacer(0.0f);

    int stepRate = static_cast<int>(math::round(1.0 / runner.timeStep()));
    if (panel.slider("time step", stepRate, 30, 480, "1/%ds")) {
        runner.timeStep(1.0 / stepRate);
    }

    int maxCatchUpSteps = runner.maxCatchUpSteps();
    if (panel.slider("catch-up steps", maxCatchUpSteps, 1, 16, "%d")) {
        runner.maxCatchUpSteps(maxCatchUpSteps);
    }

    float timeScale = runner.timeScale();
    if (panel.slider("time scale", timeScale, 0.1f, 2.0f, "%.1fx")) {
        runner.timeScale(timeScale);
    }

    panel.row(paused ? 2 : 1);

    if (panel.button(paused ? "Resume" : "Pause")) {
        runner.simulationPaused(!paused);
    }
    if (paused) {
        if (panel.button("Step")) {
            runner.requestSimulationStep();
        }
    }

    if (panel.button("Reset")) {
        _pendingSimulationReset = true;
    }

    panel.unindent();

    // -- environment --

    panel.section("environment", {.bold = true}, {.top = 12.0f, .bottom = 6.0f});
    panel.indent();

    const auto gravity = physicsWorld.gravity();
    panel.text("gravity");

    const auto isGravity = [&gravity](const vec3& value) {
        return length(gravity - value) < 0.001f;
    };

    panel.segmentedRow(3);
    if (panel.option("Earth", isGravity(GRAVITY_EARTH))) {
        physicsWorld.gravity(GRAVITY_EARTH);
    }
    if (panel.option("Moon", isGravity(GRAVITY_MOON))) {
        physicsWorld.gravity(GRAVITY_MOON);
    }
    if (panel.option("Zero", isGravity(GRAVITY_ZERO))) {
        physicsWorld.gravity(GRAVITY_ZERO);
    }

    panel.unindent();

    panel.spacer(6.0f);

    // -- selection --

    panel.section("selection", {.bold = true}, {.top = 8.0f, .bottom = 6.0f});
    panel.indent();

    if (!_selection) {
        panel.text("<right-click to select>");
    }
    else if (auto node = _selection->node.lock()) {

        panel.value("name", node->name().value_or("(unnamed)"));

        if (auto body = node->physicsBody()) {

            static auto bodyTypeName = [](PhysicsBody::Type type) -> std::string_view {
                switch (type) {
                    case PhysicsBody::Type::Static:
                        return "static";
                    case PhysicsBody::Type::Dynamic:
                        return "dynamic";
                    case PhysicsBody::Type::Kinematic:
                        return "kinematic";
                }

                return "unknown";
            };

            static auto shapeTypeName = [](PhysicsShape::Type type) -> std::string_view {
                switch (type) {
                    case PhysicsShape::Type::Primitive:
                        return "primitive";
                    case PhysicsShape::Type::BoundingBox:
                        return "bounding box";
                    case PhysicsShape::Type::ConvexHull:
                        return "convex";
                    case PhysicsShape::Type::ConcavePolyhedron:
                        return "concave";
                }

                return "unknown";
            };

            panel.spacer(6.0f);

            panel.value("body", bodyTypeName(body->type()));
            panel.value("shape", body->shape() ? shapeTypeName(body->shape()->type()) : "none");

            panel.spacer(6.0f);

            panel.value("mass", std::format("{:.1f}", body->mass()));
            panel.value("friction", std::format("{:.1f}", body->friction()));
            panel.value("restitution", std::format("{:.1f}", body->restitution()));
            panel.value("contacts", std::format("{}", physicsWorld.contactTest(*body).size()));
            panel.value("resting", body->resting() ? "yes" : "no");
        }
        else {
            panel.spacer(6.0f);
            panel.value("body", "none", {.top = 6.0f});
        }

        if (const auto& mesh = node->mesh()) {

            panel.spacer(6.0f);

            panel.value("mesh", mesh->name().value_or("(unnamed)"));
            std::uint64_t polygons = 0;
            for (const auto& e : mesh->elements()) {
                polygons += e->indexCount() / 3u;
            }
            panel.value("polygons", std::format("{:.1f}k", static_cast<float>(polygons) / 1000.0f));
            panel.value("materials", std::format("{}", mesh->materials().size()));
        }
    }
    else {
        // the selected node was removed from the scene
        select({});
        panel.text("<right-click to select>");
    }

    panel.unindent();

    panel.spacer(6.0f);

    // -- tweaks --

    if (input.keyDown(DesktopInputContext::Key::T)) {

        // if (panel.section("tweaks", {.collapsible = true, .initiallyExpanded = true}, {.top = 6.0f, .bottom = 6.0f})) {

            // -- atmosphere --

            panel.section("atmosphere", {.bold = true}, {.top = 4.0f, .bottom = 4.0f});
            panel.indent();

            bool atmosphereEnabled = visualWorld.atmosphere().has_value();
            if (panel.toggle("enable atmosphere", atmosphereEnabled)) {
                visualWorld.atmosphere(atmosphereEnabled ? std::optional {_atmosphere} : std::nullopt);
            }

            if (atmosphereEnabled) {

                auto& atmosphere = _atmosphere;
                bool  changed = false;

                if (atmosphere.haze) {

                    float alpha = atmosphere.haze->color.a();

                    if (panel.slider("haze alpha", alpha, 0.0f, 1.0f, "%.2f")) {
                        const auto rgb = atmosphere.haze->color.rgb();
                        atmosphere.haze->color = Color {rgb.x, rgb.y, rgb.z, alpha};
                        changed = true;
                    }

                    changed |= panel.slider("haze density", atmosphere.haze->density, 0.0f, 1.5f, "%.2f");
                }

                changed |= panel.slider("scale height", atmosphere.scaleHeight, 0.1f, 5.0f, "%.2f");

                if (atmosphere.limbGlow) {

                    float alpha = atmosphere.limbGlow->color.a();

                    if (panel.slider("limb alpha", alpha, 0.0f, 1.0f, "%.2f")) {
                        const auto rgb = atmosphere.limbGlow->color.rgb();
                        atmosphere.limbGlow->color = Color {rgb.x, rgb.y, rgb.z, alpha};
                        changed = true;
                    }

                    changed |=
                        panel.slider("limb intensity", atmosphere.limbGlow->intensity, 0.0f, 2.0f, "%.2f");
                }

                if (changed) {
                    visualWorld.atmosphere(atmosphere);
                }
            }

            if (panel.button("Reset Atmosphere")) {
                resetAtmosphere();
            }

            panel.unindent();

            // -- ground --

            panel.section("ground", {.bold = true}, {.top = 8.0f, .bottom = 4.0f});
            panel.indent();

            bool groundEnabled = visualWorld.ground().has_value();
            if (panel.toggle("enable ground", groundEnabled)) {
                visualWorld.ground(groundEnabled ? std::optional {_ground} : std::nullopt);
            }

            if (groundEnabled) {

                auto& ground = _ground;
                bool  changed = false;

                if (ground.horizonHaze) {

                    float alpha = ground.horizonHaze->color.a();

                    if (panel.slider("horizon alpha", alpha, 0.0f, 1.0f, "%.2f")) {
                        const auto rgb = ground.horizonHaze->color.rgb();
                        ground.horizonHaze->color = Color {rgb.x, rgb.y, rgb.z, alpha};
                        changed = true;
                    }

                    float angularWidth = degrees(ground.horizonHaze->angularWidth);

                    if (panel.slider("horizon width", angularWidth, 0.1f, 15.0f, "%.1f deg")) {
                        ground.horizonHaze->angularWidth = radians(angularWidth);
                        changed = true;
                    }
                }

                if (ground.radialFade) {
                    auto& fade = *ground.radialFade;
                    changed |=
                        panel.slider("fade start", fade.startDistance, 0.0f, fade.endDistance - 0.1f, "%.1f");
                    changed |=
                        panel.slider("fade end", fade.endDistance, fade.startDistance + 0.1f, 250.0f, "%.1f");
                }

                if (changed) {
                    visualWorld.ground(ground);
                }
            }

            if (panel.button("Reset Ground")) {
                resetGround();
            }

            panel.unindent();

            // -- lighting --

            panel.section("lighting", {.bold = true}, {.top = 8.0f, .bottom = 4.0f});
            panel.indent();

            const bool defaultLighting = visualWorld.defaultLightingEnabled();

            auto dynamicLightNodes = DynamicLightNodes(scene);
            bool dynamicLightsEnabled = std::ranges::any_of(dynamicLightNodes, [](const auto& node) {
                return !node->hidden();
            });

            if (panel.toggle("enable dynamic lights", dynamicLightsEnabled)) {
                for (const auto& node : dynamicLightNodes) {
                    node->hidden(!dynamicLightsEnabled);
                }
            }

            auto& controls = *_lightingControls;

            if (!defaultLighting && controls.ambient) {
                float ambient = controls.ambient->color().r();
                if (panel.slider("ambient", ambient, 0.0f, 0.3f, "%.3f")) {
                    controls.ambient->color(Color {ambient});
                }
            }

            if (!defaultLighting && dynamicLightsEnabled) {
                if (panel.slider("warmth", controls.warmth, 0, 100, "%d%%")) {
                    controls.applyWarmth();
                }

                for (auto& [label, group] : controls.groups) {
                    if (panel.slider(label, group.scale, 0.0f, 3.0f, "%.2fx")) {
                        group.applyScale();
                    }
                }
            }

            if (panel.button("Reset Lights")) {
                resetLighting();
            }

            panel.unindent();
        // }
    }

    return panel.hovered();
}

void App::resetLighting() const {

    auto& controls = *_lightingControls;
    controls.warmth = 0;
    controls.applyWarmth();

    if (controls.ambient) {
        controls.ambient->color(Color {controls.initialAmbient});
    }

    for (auto& [label, group] : controls.groups) {
        group.scale = 1.0f;
        group.applyScale();
    }
}

} // namespace demo::janus
