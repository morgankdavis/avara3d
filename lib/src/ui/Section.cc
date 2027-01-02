//
//  Section.cc
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/Section.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "a3d/Environment.h"
#include "a3d/Math.h"
#include "a3d/ui/Panel.h"
#include "a3d/ui/StatsPanelData.h"
#include "a3d/util/Bitmask.h"
#include "a3d/util/Chrono.h"
#include "a3d/util/String.h"
#include "a3d/visual/VisualWorld.h"

using namespace std;

namespace a3d::ui {
namespace {

    // [Private Constants]

    constexpr float STATS_GROUP_GAP {6.0f};
    constexpr bool  INDENT_FRAME_PLOT {false};

    // [Private Non-Member Functions]

    string FormatCount(uint64_t count) {
        // keep grouping consistent on targets without an installed US locale
        auto text = std::to_string(count);
        for (size_t i = text.size(); i > 3; i -= 3) {
            text.insert(i - 3, 1, ',');
        }
        return text;
    }

    string FormatTriangles(uint64_t count) {
        if (count >= 1000000) {
            return std::format("{:.1f}m", count / 1000000.0);
        }
        if (count >= 1000) {
            return std::format("{:.1f}k", count / 1000.0);
        }
        return FormatCount(count);
    }

    string FormatTime(chrono::nanoseconds time) {
        return std::format("{:.2f}ms", util::chrono::Milliseconds(time));
    }

    string FormatSimulationTime(double seconds) {
        if (seconds < 60.0) {
            return std::format("{:.2f}s", seconds);
        }

        const auto elapsed = static_cast<uint64_t>(seconds);
        if (elapsed < 3600) {
            return std::format("{}:{:02}", elapsed / 60, elapsed % 60);
        }
        return std::format("{}:{:02}:{:02}", elapsed / 3600, elapsed / 60 % 60, elapsed % 60);
    }

    string FormatDimensions(math::uvec2 dimensions) {
        return std::format("{}×{}", dimensions.x, dimensions.y);
    }

    string FormatViewportScale(const DisplayStats& stats) {
        if (!stats.viewportSize.x || !stats.viewportSize.y || !stats.framebufferSize.x || !stats.framebufferSize.y) {
            return "n/a";
        }

        const auto x = std::format("{:.2f}x", stats.viewportScale.x);
        const auto y = std::format("{:.2f}x", stats.viewportScale.y);
        return x == y ? x : x + " / " + y;
    }

    string FormatMemorySize(uint64_t bytes) {
        constexpr double KB = 1024.0;
        constexpr double MB = KB * 1024.0;
        constexpr double GB = MB * 1024.0;

        if (bytes >= GB) {
            return std::format("{:.1f}gb", bytes / GB);
        }
        if (bytes >= MB) {
            return std::format("{:.1f}mb", bytes / MB);
        }
        if (bytes >= KB) {
            return std::format("{:.1f}kb", bytes / KB);
        }
        return std::format("{}b", bytes);
    }

    void DrawTiming(Panel&              panel,
                    string_view         label,
                    span<const float>   samples,
                    chrono::nanoseconds average,
                    float               height = 24.0f) {

        // preserve the familiar 17ms scale and leave headroom for slower frames
        const float ms = static_cast<float>(util::chrono::Milliseconds(average));
        panel.plot(samples, {.label = label,
                             .value = FormatTime(average),
                             .height = height,
                             .minimum = 0.0f,
                             .maximum = math::max(17.0f, ms * 1.2f)});
    }

} // namespace

// [Public Static Member Functions]

void Section::Simulation::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& sim = data.stats().simulation;
    const auto& plots = data.plots(StatsPanelData::Simulation);
    const auto  time = FormatSimulationTime(sim.time);

    panel.plot(plots.steps, {.label = "steps/frame",
                             .value = FormatCount(sim.stepsThisUpdate),
                             .height = 24.0f,
                             .minimum = 0.0f,
                             .maximum = math::max(1.0f, static_cast<float>(sim.maxCatchUpSteps)),
                             .markers = plots.discardMarkers,
                             .stepped = true});

    const double discarded = sim.totalDiscardedTime;
    panel.value("discarded", discarded >= 1.0 ? std::format("{:.2f}s", discarded)
                                              : std::format("{:.2f}ms", discarded * 1000.0));
    panel.value("step #", FormatCount(sim.stepCount));
    panel.value("time", time);
    panel.value("time step", sim.timeStep > 0.0 ? std::format("1/{:.5g}s", 1.0 / sim.timeStep) : "off");
    panel.value("time scale", sim.timeScale == std::floor(sim.timeScale)
                                  ? std::format("{:.1f}x", sim.timeScale)
                                  : std::format("{:.4g}x", sim.timeScale));
}

void Section::Rendering::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& stats = data.stats().rendering;
    const auto& avg = data.averages();
    const auto& plots = data.plots(StatsPanelData::Rendering);
    const bool  gpuTimingAvailable = data.gpuTimingAvailable();

    DrawTiming(panel, "render", plots.renderTime, avg.renderTime);
    DrawTiming(panel, "prep", plots.prepTime, avg.prepTime);
    panel.indent();
    panel.value("gather", FormatTime(avg.gatherTime));
    panel.value("assemble", FormatTime(avg.assembleTime));
    panel.value("sort", FormatTime(avg.sortTime));
    panel.value("resolve", FormatTime(avg.resolveTime));
    panel.unindent();

    panel.spacer(4.0f);
    DrawTiming(panel, "submit", plots.submitTime, avg.submitTime);
    if (gpuTimingAvailable && avg.gpuDrawTime) {
        DrawTiming(panel, "draw", plots.gpuDrawTime, *avg.gpuDrawTime);
    }
    else {
        panel.plot(plots.gpuDrawTime, {.label = "draw",
                                       .value = gpuTimingAvailable ? "pending" : "unavailable",
                                       .height = 24.0f,
                                       .minimum = 0.0f,
                                       .maximum = 17.0f});
    }
    DrawTiming(panel, "present", plots.presentTime, avg.presentTime);
    panel.value("panel", FormatTime(avg.panelTime));

    panel.spacer(STATS_GROUP_GAP);
    panel.value("draw calls", FormatCount(stats.drawCalls()));
    panel.indent();
    panel.value("opaque", FormatCount(stats.opaqueDrawCalls));
    panel.value("mask", FormatCount(stats.maskDrawCalls));
    panel.value("transparent", FormatCount(stats.transparentDrawCalls));
    panel.value("other", FormatCount(stats.otherDrawCalls));
    panel.unindent();

    panel.spacer(STATS_GROUP_GAP);
    panel.value("triangles", FormatTriangles(stats.triangles));
    panel.value("pipeline changes", FormatCount(stats.pipelineChanges));
    panel.value("program changes", FormatCount(stats.programChanges));
    panel.value("texture binds", FormatCount(stats.textureBinds));
    panel.value("culled items", FormatCount(stats.culledItems));
    panel.value("submitted items", FormatCount(stats.submittedItems));
    panel.value("render passes", FormatCount(stats.renderPasses));
}

void Section::Physics::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& stats = data.stats().physics;
    const auto& avg = data.averages();
    const auto& plots = data.plots(StatsPanelData::Physics);

    DrawTiming(panel, "step", plots.physicsStepTime, avg.physicsStepTime);
    panel.value("bodies", FormatCount(stats.bodyCount()));
    panel.indent();
    panel.value("static", FormatCount(stats.staticBodies));
    panel.value("dynamic", FormatCount(stats.dynamicBodies));
    panel.value("kinematic", FormatCount(stats.kinematicBodies));
    panel.unindent();

    panel.spacer(STATS_GROUP_GAP);
    panel.value("shapes", FormatCount(stats.shapeCount()));
    panel.indent();
    panel.value("primitive", FormatCount(stats.primitiveShapes));
    panel.value("bounding box", FormatCount(stats.boundingBoxShapes));
    panel.value("convex", FormatCount(stats.convexHullShapes));
    panel.value("concave", FormatCount(stats.concavePolyhedronShapes));
    panel.unindent();

    panel.spacer(STATS_GROUP_GAP);
    panel.value("sleeping bodies", FormatCount(stats.sleepingBodies));

    panel.spacer(STATS_GROUP_GAP);
    panel.value("contacts", FormatCount(stats.activeContacts));
}

void Section::Application::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& avg = data.averages().application;
    const auto& plots = data.plots(StatsPanelData::Application);

    DrawTiming(panel, "application", plots.applicationTime, avg.totalTime);
    panel.value("runner update", FormatTime(avg.runnerUpdateTime));
    panel.value("input did update", FormatTime(avg.inputDidUpdateTime));
    panel.value("scene will step", FormatTime(avg.sceneWillStepTime));
    panel.value("scene did step", FormatTime(avg.sceneDidStepTime));
    panel.value("frame did begin", FormatTime(avg.frameDidBeginTime));
    panel.value("contact did begin", FormatTime(avg.contactDidBeginTime));
    panel.value("contact did cont.", FormatTime(avg.contactDidContinueTime));
    panel.value("contact did end", FormatTime(avg.contactDidEndTime));
}

void Section::GPUResources::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& stats = data.stats().gpuResources;
    const auto& plots = data.plots(StatsPanelData::GPUResources);
    const auto  current = FormatMemorySize(stats.memory.totalBytes());

    panel.plot(plots.gpuMemoryMiB,
               {.label = "current", .value = current, .height = 24.0f, .minimum = 0.0f});
    panel.value("peak", FormatMemorySize(stats.memory.peakTotalBytes));

    panel.spacer(STATS_GROUP_GAP);
    const auto usage = stats.memory.totalUsage();
    panel.value("vertex buffers", FormatMemorySize(usage.vertexBufferBytes));
    panel.value("index buffers", FormatMemorySize(usage.indexBufferBytes));
    panel.value("textures", FormatMemorySize(usage.textureBytes));
    panel.value("render targets", FormatMemorySize(usage.renderTargetBytes));
    panel.value("uniforms", FormatMemorySize(usage.uniformBufferBytes));

    panel.spacer(STATS_GROUP_GAP);
    panel.value("meshes", FormatCount(stats.meshes));
    panel.value("elements", FormatCount(stats.elements));
    panel.value("textures", FormatCount(stats.textures));
    panel.value("samplers", FormatCount(stats.samplers));
    panel.value("pipelines", FormatCount(stats.pipelines));
    panel.value("programs", FormatCount(stats.programs));
    panel.value("render targets", FormatCount(stats.renderTargets));

    panel.spacer(STATS_GROUP_GAP);
    panel.value("created/frame", FormatCount(stats.created));
    panel.value("released/frame", FormatCount(stats.released));
    panel.value("uploaded/frame", FormatMemorySize(stats.uploadedBytes));
}

void Section::Scene::Draw(Panel& panel) {

    auto&       data = StatsPanelData::Current();
    const auto& stats = data.stats().scene;
    const auto  nodes = FormatCount(stats.nodes);

    panel.value("nodes", nodes);
    panel.value("unique meshes", FormatCount(stats.uniqueMeshes));
    panel.value("mesh instances", FormatCount(stats.meshInstances));
    panel.value("elements", FormatCount(stats.elements));
    panel.value("triangles", FormatTriangles(stats.triangles));

    panel.spacer(STATS_GROUP_GAP);
    panel.value("lights", FormatCount(stats.lights));
    panel.indent();
    panel.value("ambient", FormatCount(stats.ambientLights));
    panel.value("point", FormatCount(stats.pointLights));
    panel.value("spot", FormatCount(stats.spotLights));
    panel.value("directional", FormatCount(stats.directionalLights));
    panel.unindent();

    panel.spacer(STATS_GROUP_GAP);
    panel.value("cameras", FormatCount(stats.cameras));
}

void Section::Display::Draw(Panel& panel) {

    const auto& stats = StatsPanelData::Current().stats().display;

    panel.value("viewport", FormatDimensions(stats.viewportSize));
    panel.wrappedValue("viewport scale", FormatViewportScale(stats));
    panel.value("framebuffer", FormatDimensions(stats.framebufferSize));
    panel.value("render size", FormatDimensions(stats.renderSize));
    panel.value("msaa", stats.msaaSamples > 1 ? std::format("{}x", stats.msaaSamples) : "off");
    panel.value("vsync", stats.vSyncEnabled ? "on" : "off");
}

void Section::System::Draw(Panel& panel) {

    const auto info = StatsPanelData::Current().world().rendererInfo().value_or(RendererInfo {});

    const auto field = [&](string_view label, string_view value) {
        panel.wrappedValue(label, value.empty() ? "unavailable" : value);
    };
    field("platform", env::platformName);
    field("architecture", env::architectureName);
    field("renderer", info.api);
    field("version", util::string::Lowercase(info.version));
    field("vendor", util::string::Lowercase(info.vendor));
    string_view gpu = info.gpu;
    if (gpu.ends_with(')')) {
        gpu = gpu.substr(0, gpu.rfind(" ("));
    }
    field("gpu", util::string::Lowercase(gpu));
}

void Section::Debug::Draw(Panel& panel) {

    using DebugOptions = VisualWorld::DebugOptions;

    auto& world = StatsPanelData::Current().world();

    const auto debugToggle = [&](string_view title, DebugOptions option) {
        const auto options = world.debugOptions();
        bool       enabled = util::bitmask::contains(options, option);
        if (panel.toggle(title, enabled)) {
            world.debugOptions(enabled ? util::bitmask::add(options, option)
                                       : util::bitmask::remove(options, option));
        }
    };

    bool defaultLighting = world.defaultLightingEnabled();
    if (panel.toggle("default lighting", defaultLighting)) {
        world.defaultLightingEnabled(defaultLighting);
    }

    debugToggle("mesh bounds", DebugOptions::ShowMeshBounds);
    debugToggle("mesh frames", DebugOptions::ShowMeshFrames);
    if (world.capabilities().wireframeRendering) {
        debugToggle("mesh wireframes", DebugOptions::ShowMeshWireframes);
    }
    else {
        panel.value("mesh wireframes", "n/a", {0.0f, 1.0f, 0.0f, 0.0f});
    }

    debugToggle("physics bounds", DebugOptions::ShowPhysicsBounds);
    debugToggle("physics frames", DebugOptions::ShowPhysicsFrames);
    debugToggle("physics wireframes", DebugOptions::ShowPhysicsWireframes);
}

// [Internal Member Functions]

void StatsPanelData::drawContents(Panel& panel) {

    using Kind = StatsPanel::Section::Kind;

    auto&       visualWorld = world();
    const auto& frame = stats();
    const auto& avg = averages();

    const double fps = avg.fps();
    const auto   rate = fps > 0.0 && fps < 1.0 ? std::format("{:.2f}", fps)
                                               : FormatCount(static_cast<uint64_t>(std::llround(fps)));
    panel.value("", rate + "fps");

    if constexpr (INDENT_FRAME_PLOT) {
        panel.indent();
    }
    DrawTiming(panel, "frame", plots(Frame).frameTime, avg.frameTime, 34.0f);
    if constexpr (INDENT_FRAME_PLOT) {
        panel.unindent();
    }

    for (const auto& section : visualWorld.statsPanelConfig().sections) {
        bool& expanded = visualWorld.statsPanelSectionExpanded(section.kind);
        const auto draw = [&](string_view label, string_view summary, void (*drawBody)(Panel&)) {
            if (panel.section(label, summary, expanded)) {
                panel.indent();
                drawBody(panel);
                panel.unindent();
            }
        };

        switch (section.kind) {
            case Kind::Simulation:
                draw("simulation", FormatSimulationTime(frame.simulation.time), Section::Simulation::Draw);
                break;
            case Kind::Rendering:
                draw("rendering", FormatTime(avg.renderTime), Section::Rendering::Draw);
                break;
            case Kind::Physics:
                draw("physics", FormatTime(avg.physicsStepTime), Section::Physics::Draw);
                break;
            case Kind::Application:
                draw("application", FormatTime(avg.application.totalTime), Section::Application::Draw);
                break;
            case Kind::GPUResources:
                draw("gpu resources", FormatMemorySize(frame.gpuResources.memory.totalBytes()),
                     Section::GPUResources::Draw);
                break;
            case Kind::Scene: {
                const auto nodes = frame.scene.nodes;
                draw("scene", FormatCount(nodes) + (nodes == 1 ? " node" : " nodes"), Section::Scene::Draw);
                break;
            }
            case Kind::Display:
                draw("display", FormatDimensions(frame.display.renderSize), Section::Display::Draw);
                break;
            case Kind::System:
                draw("system", env::platformName, Section::System::Draw);
                break;
            case Kind::Debug:
                draw("debug", {}, Section::Debug::Draw);
                break;
        }
    }
}

} // namespace a3d::ui
