//
//  AppUI.cc
//  janus
//
//  Created by Morgan Davis on 8/30/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "App.h"

#include <algorithm>
#include <memory>
#include <ranges>
#include <string_view>

#include "a3d/a3d.h"

#include "Constants.h"

using namespace a3d;
using namespace a3d::math;

namespace demo::janus {

// [App Private Member Functions]

bool App::drawPanel() {

    auto& input = static_cast<DesktopInputContext&>(*scene().inputContext());

    if (input.keyDown(DesktopInputContext::Key::D)) {
        return drawDevPanel();
    }

    return drawDemoPanel();
}

bool App::drawDemoPanel() {
    const float PANEL_WIDTH {200.0f};
    const float panelScale = env::is(Platform::Desktop) ? 0.75f : 1.00f;

    auto& runner = App::runner();
    auto& scene = App::scene();
    auto& visualWorld = *scene.visualWorld();
    auto& physicsWorld = *scene.physicsWorld();

    ui::Panel panel("controls",
                    {.width = PANEL_WIDTH, .padding = {.top = 12.0f, .right = 12.0f}, .scale = panelScale});

    // -- action --

    panel.section("action", {.bold = true}, {.top = 0.0f, .bottom = 6.0f});
    panel.indent();

    panel.segmentedRow(3);
    if (panel.option("Drop", _action == Action::Drop)) {
        _action = Action::Drop;
    }
    if (panel.option("Throw", _action == Action::Throw)) {
        _action = Action::Throw;
    }
    if (panel.option("Poke", _action == Action::Poke)) {
        _action = Action::Poke;
    }

    panel.segmentedRow(3);
    switch (_action) {
        case Action::Drop:
            if (panel.subOption("Rocks", _dropAction == DropAction::Rocks)) {
                _dropAction = DropAction::Rocks;
            }
            if (panel.subOption("Coins", _dropAction == DropAction::Coins)) {
                _dropAction = DropAction::Coins;
            }
            if (panel.subOption("Balls", _dropAction == DropAction::Balls)) {
                _dropAction = DropAction::Balls;
            }
            break;
        case Action::Throw:
            if (panel.subOption("Hammer", _throwAction == ThrowAction::Hammer)) {
                _throwAction = ThrowAction::Hammer;
            }
            if (panel.subOption("Hula", _throwAction == ThrowAction::Hula)) {
                _throwAction = ThrowAction::Hula;
            }
            if (panel.subOption("Duck", _throwAction == ThrowAction::Duck)) {
                _throwAction = ThrowAction::Duck;
            }
            break;
        case Action::Poke:
            if (panel.subOption("Soft", _pokiness == Pokiness::Soft)) {
                _pokiness = Pokiness::Soft;
            }
            if (panel.subOption("Hard", _pokiness == Pokiness::Hard)) {
                _pokiness = Pokiness::Hard;
            }
            if (panel.subOption("Flip", _pokiness == Pokiness::Flip)) {
                _pokiness = Pokiness::Flip;
            }
            break;
    }
    panel.unindent();

    panel.spacer(6.0f);

    // -- simulation --

    panel.section("simulation", {.bold = true});
    panel.indent();

    const bool paused = runner.simulationPaused();

    // panel.value("state", paused ? "paused" : "running");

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

    // const auto gravity = physicsWorld.gravity();
    // panel.text("gravity");
    //
    // const auto isGravity = [&gravity](const vec3& value) {
    //     return length(gravity - value) < 0.001f;
    // };
    //
    // panel.segmentedRow(3);
    // if (panel.option("Earth", isGravity(GRAVITY_EARTH))) {
    //     physicsWorld.gravity(GRAVITY_EARTH);
    // }
    // if (panel.option("Moon", isGravity(GRAVITY_MOON))) {
    //     physicsWorld.gravity(GRAVITY_MOON);
    // }
    // if (panel.option("Zero", isGravity(GRAVITY_ZERO))) {
    //     physicsWorld.gravity(GRAVITY_ZERO);
    // }
    //
    // panel.spacer(6.0f);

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
        _pendingReset = true;
    }

    panel.unindent();

    panel.spacer(6.0f);

    // -- environment --

    panel.section("environment", {.bold = true});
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

    panel.section("selection", {.bold = true});
    panel.indent();

    if (!_selection) {
        panel.text("< right-click to select >");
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
        panel.text("< right-click to select >");
    }

    panel.unindent();

    panel.spacer(6.0f);

    // -- debug --

    // panel.section("debug", {.bold = true});
    if (panel.section("debug",
                  {.collapsible = true, .initiallyExpanded = false}/*,
                  {.top = 0.0f, .bottom = 6.0f}*/)) {
    panel.indent();

    using DebugOptions = Scene::DebugOptions;

    auto debugOptions = scene.debugOptions();

    auto debugToggle = [&](const char* title, DebugOptions option) {
        bool enabled = util::bitmask::contains(debugOptions, option);
        if (panel.toggle(title, enabled)) {
            if (enabled) {
                util::bitmask::add_inplace(debugOptions, option);
            }
            else {
                util::bitmask::remove_inplace(debugOptions, option);
            }
            scene.debugOptions(debugOptions);
        }
    };

    debugToggle("stats", DebugOptions::ShowStatsPanel);

    bool defaultLighting = visualWorld.defaultLightingEnabled();
    if (panel.toggle("default lighting", defaultLighting)) {
        visualWorld.defaultLightingEnabled(defaultLighting);
    }

    debugToggle("mesh bounds", DebugOptions::ShowMeshBounds);
    debugToggle("mesh frames", DebugOptions::ShowMeshFrames);

    if (visualWorld.capabilities().wireframeRendering) {
        debugToggle("mesh wireframes", DebugOptions::ShowMeshWireframes);
    }
    else {
        panel.value("mesh wireframes", "n/a", {0.0f, 1.0f, 0.0f, 0.0f});
    }

    debugToggle("physics bounds", DebugOptions::ShowPhysicsBounds);
    debugToggle("physics frames", DebugOptions::ShowPhysicsFrames);
    debugToggle("physics wireframes", DebugOptions::ShowPhysicsWireframes);

    panel.unindent();
    }

    // panel.spacer(6.0f);

    if (panel.section("tweaks",
              {.collapsible = true, .initiallyExpanded = false}/*,
              {.top = 0.0f, .bottom = 6.0f}*/)) {
        panel.indent();

        // -- atmosphere --

        panel.section("atmosphere", {}, {.top = 0.0f, .bottom = 4.0f});
        // if (panel.section("atmosphere",
        //           {.collapsible = true, .initiallyExpanded = false}/*,
        //           {.top = 0.0f, .bottom = 6.0f}*/)) {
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

            panel.unindent();
        // }

        // -- ground --

        panel.section("ground");
        // if (panel.section("ground",
        //           {.collapsible = true, .initiallyExpanded = false}/*,
        //           {.top = 0.0f, .bottom = 6.0f}*/)) {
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

            panel.unindent();
        // }

        // -- lighting --

        panel.section("lighting");
        // if (panel.section("lighting",
        //       {.collapsible = true, .initiallyExpanded = false}/*,
        //       {.top = 0.0f, .bottom = 6.0f}*/)) {
            panel.indent();

            const bool defaultLighting = visualWorld.defaultLightingEnabled();

            auto dynamicLightNodes =
                scene.rootNode()->children(true) | std::views::filter([](const auto& node) {
                    return dynamic_cast<SpotLight*>(node->light().get()) != nullptr
                           || dynamic_cast<PointLight*>(node->light().get()) != nullptr
                           || dynamic_cast<DirectionalLight*>(node->light().get()) != nullptr;
                });

            bool dynamicLightsEnabled = std::ranges::any_of(dynamicLightNodes, [](const auto& node) {
                return !node->hidden();
            });

            if (panel.toggle("enable dynamic lights", dynamicLightsEnabled)) {
                for (const auto& node : dynamicLightNodes) {
                    node->hidden(!dynamicLightsEnabled);
                }
            }

            // capture the authored values once. the Evora spots have different intensities.
            if (!_lightingControls) {
                auto& controls = _lightingControls.emplace(LightingControls {});

                for (const auto& node : scene.rootNode()->childrenView()) {
                    if (auto ambient = std::dynamic_pointer_cast<AmbientLight>(node->light())) {
                        controls.ambient = ambient;
                        controls.initialAmbient = ambient->color().r();
                        break;
                    }
                }

                constexpr std::string_view PREFIX {"light_"};
                for (const auto& node : dynamicLightNodes) {
                    const auto& light = node->light();
                    controls.initialColors.try_emplace(light, light->color().rgba());

                    const auto& name = node->name();
                    if (!name || !name->starts_with(PREFIX)) {
                        continue;
                    }

                    const auto label =
                        name->starts_with("light_evora_") ? "evora" : name->substr(PREFIX.size());
                    if (auto spot = std::dynamic_pointer_cast<SpotLight>(light)) {
                        controls.groups[label].sources.push_back({spot, spot->intensity()});
                    }
                    else if (auto point = std::dynamic_pointer_cast<PointLight>(light)) {
                        controls.groups[label].sources.push_back({point, point->intensity()});
                    }
                }
            }

            auto& controls = *_lightingControls;

            const auto applyScale = [](const LightGroup& group) {
                for (const auto& [light, initialIntensity] : group.sources) {
                    std::visit(
                        [&](const auto& source) {
                            source->intensity(initialIntensity * group.scale);
                        },
                        light);
                }
            };

            if (!defaultLighting && controls.ambient) {
                float ambient = controls.ambient->color().r();
                if (panel.slider("ambient", ambient, 0.0f, 0.3f, "%.3f")) {
                    controls.ambient->color(Color {ambient});
                }
            }

            const auto applyWarmth = [&controls] {
                // interpolate in linear RGB. Half strength gives sRGB #FFF5E8 on white.
                static const Color WARM {"#FFEACD"};
                const auto tint = math::lerp_linear_rgba(vec4 {1.0f}, WARM.rgba(), controls.warmth / 100.0f);

                for (const auto& [light, initialColor] : controls.initialColors) {
                    light->color(Color {initialColor * tint});
                }
            };

            if (!defaultLighting && dynamicLightsEnabled) {
                if (panel.slider("warmth", controls.warmth, 0, 100, "%d%%")) {
                    applyWarmth();
                }

                for (auto& [label, group] : controls.groups) {
                    if (panel.slider(label, group.scale, 0.0f, 3.0f, "%.2fx")) {
                        applyScale(group);
                    }
                }
            }

            // panel.row(2);
            if (panel.button("Reset Lights")) {
                controls.warmth = 0;
                applyWarmth();

                if (controls.ambient) {
                    controls.ambient->color(Color {controls.initialAmbient});
                }
                for (auto& [label, group] : controls.groups) {
                    group.scale = 1.0f;
                    applyScale(group);
                }
            }

            panel.unindent();
        // }

        panel.unindent();
    }

    return panel.hovered();
}

bool App::drawDevPanel() {

    const float PANEL_WIDTH {220.0f};

    auto& scene = App::scene();
    auto& visualWorld = *scene.visualWorld();

    ui::Panel panel("dev", {.width = PANEL_WIDTH, .padding = {.top = 12.0f, .right = 12.0f}});

    // -- atmosphere --

    panel.section("atmosphere", {}, {.top = 0.0f, .bottom = 4.0f});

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

            changed |= panel.slider("limb intensity", atmosphere.limbGlow->intensity, 0.0f, 2.0f, "%.2f");
        }

        if (changed) {
            visualWorld.atmosphere(atmosphere);
        }
    }

    // -- ground --

    panel.section("ground");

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
            changed |= panel.slider("fade start", fade.startDistance, 0.0f, fade.endDistance - 0.1f, "%.1f");
            changed |= panel.slider("fade end", fade.endDistance, fade.startDistance + 0.1f, 250.0f, "%.1f");
        }

        if (changed) {
            visualWorld.ground(ground);
        }
    }

    // -- lighting --

    panel.section("lighting");

    const bool defaultLighting = visualWorld.defaultLightingEnabled();

    auto dynamicLightNodes = scene.rootNode()->children(true) | std::views::filter([](const auto& node) {
                                 return dynamic_cast<SpotLight*>(node->light().get()) != nullptr
                                        || dynamic_cast<PointLight*>(node->light().get()) != nullptr
                                        || dynamic_cast<DirectionalLight*>(node->light().get()) != nullptr;
                             });

    bool dynamicLightsEnabled = std::ranges::any_of(dynamicLightNodes, [](const auto& node) {
        return !node->hidden();
    });

    if (panel.toggle("enable dynamic lights", dynamicLightsEnabled)) {
        for (const auto& node : dynamicLightNodes) {
            node->hidden(!dynamicLightsEnabled);
        }
    }

    // capture the authored values once. the Evora spots have different intensities.
    if (!_lightingControls) {
        auto& controls = _lightingControls.emplace(LightingControls {});

        for (const auto& node : scene.rootNode()->childrenView()) {
            if (auto ambient = std::dynamic_pointer_cast<AmbientLight>(node->light())) {
                controls.ambient = ambient;
                controls.initialAmbient = ambient->color().r();
                break;
            }
        }

        constexpr std::string_view PREFIX {"light_"};
        for (const auto& node : dynamicLightNodes) {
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

    auto& controls = *_lightingControls;

    const auto applyScale = [](const LightGroup& group) {
        for (const auto& [light, initialIntensity] : group.sources) {
            std::visit(
                [&](const auto& source) {
                    source->intensity(initialIntensity * group.scale);
                },
                light);
        }
    };

    if (!defaultLighting && controls.ambient) {
        float ambient = controls.ambient->color().r();
        if (panel.slider("ambient", ambient, 0.0f, 0.3f, "%.3f")) {
            controls.ambient->color(Color {ambient});
        }
    }

    const auto applyWarmth = [&controls] {
        // interpolate in linear RGB. Half strength gives sRGB #FFF5E8 on white.
        static const Color WARM {"#FFEACD"};
        const auto         tint = math::lerp_linear_rgba(vec4 {1.0f}, WARM.rgba(), controls.warmth / 100.0f);

        for (const auto& [light, initialColor] : controls.initialColors) {
            light->color(Color {initialColor * tint});
        }
    };

    if (!defaultLighting && dynamicLightsEnabled) {
        if (panel.slider("warmth", controls.warmth, 0, 100, "%d%%")) {
            applyWarmth();
        }

        for (auto& [label, group] : controls.groups) {
            if (panel.slider(label, group.scale, 0.0f, 3.0f, "%.2fx")) {
                applyScale(group);
            }
        }
    }

    panel.row(2);
    if (panel.button("Reset Lights")) {
        controls.warmth = 0;
        applyWarmth();

        if (controls.ambient) {
            controls.ambient->color(Color {controls.initialAmbient});
        }
        for (auto& [label, group] : controls.groups) {
            group.scale = 1.0f;
            applyScale(group);
        }
    }
    if (panel.button("Print Lights")) {
        log::app::i()("warmth {}%", controls.warmth);
        if (controls.ambient) {
            log::app::i()("Light::Ambient(Color {{{:.3f}f}})", controls.ambient->color().r());
        }
        for (const auto& [label, group] : controls.groups) {
            for (const auto& source : group.sources) {
                std::visit(
                    [&](const auto& light) {
                        const auto& color = light->color();
                        log::app::i()("{}  {:.2f}x  glTF intensity {}  color [{}, {}, {}]"
                                      "  sRGB #{:02X}{:02X}{:02X}",
                                      light->name().value_or(label), group.scale, light->intensity(), color.r(),
                                      color.g(), color.b(), color.u8r(), color.u8g(), color.u8b());
                    },
                    source.light);
            }
        }
    }

    panel.spacer(12.0f);

    if (panel.button("Print Camera")) {

        const auto& view = _cameraController.view();
        const auto& target = std::get<vec3>(view.target);

        log::app::d()("controller.view({{\n"
                      "    .target = vec3 {{{}f, {}f, {}f}},\n"
                      "    .yaw = radians({}f),\n"
                      "    .pitch = radians({}f),\n"
                      "    .distance = {}f\n"
                      "}});",
                      target.x, target.y, target.z, degrees(view.yaw), degrees(view.pitch), view.distance);
    }

    return panel.hovered();
}

} // namespace demo::janus
