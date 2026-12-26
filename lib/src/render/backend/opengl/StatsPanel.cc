//
//  StatsPanel.cc
//  avara3d
//
//  Created by Morgan Davis on 8/10/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/StatsPanel.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <imgui/imgui.h>

#include "a3d/Buffer.h"
#include "a3d/BuildInfo.h"
#include "a3d/Font.h"
#include "a3d/Math.h"
#include "a3d/profile/FrameStats.h"
#include "a3d/profile/FrameStatsHistory.h"
#include "a3d/render/backend/opengl/ImguiContext.h"
#include "a3d/ui/Panel.h"
#include "a3d/util/Bitmask.h"
#include "a3d/util/Chrono.h"
#include "a3d/util/Filesystem.h"
#include "a3d/util/String.h"

using namespace a3d::math;
using namespace std;

namespace a3d {
namespace {

    using ui::Panel;
    using Averages    = FrameStatsHistory::Averages;
    using PlotSamples = StatsPanel::PlotSamples;

    // [Private Constants]

    constexpr float STATS_WIDTH {280.0f};
    constexpr float STATS_INSET {12.0f};
    constexpr float STATS_TITLE_FONT_SIZE {21.0f};
    constexpr float STATS_BODY_FONT_SIZE {15.0f};
    const string    STATS_TITLE_FONT {"Neuropol Nova Xp.ttf"};

    constexpr chrono::milliseconds FRAME_STATS_AVERAGING_DURATION {250};
    constexpr chrono::milliseconds FRAME_STATS_AVERAGE_UPDATE_INTERVAL {100};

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
            return std::format("{:.1f}M", count / 1000000.0);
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

    string FormatMemorySize(uint64_t bytes) {
        constexpr double KB = 1024.0;
        constexpr double MB = KB * 1024.0;
        constexpr double GB = MB * 1024.0;

        if (bytes >= GB) {
            return std::format("{:.1f}GB", bytes / GB);
        }
        if (bytes >= MB) {
            return std::format("{:.1f}MB", bytes / MB);
        }
        if (bytes >= KB) {
            return std::format("{:.1f}KB", bytes / KB);
        }
        return std::format("{}B", bytes);
    }

    void DrawBrand(ImFont& titleFont, ImFont& bodyFont, bool active) {

        static const auto build = [] {
            const auto& info = BuildInfo::Info();
            const auto  version = info.version();
            return std::format("v{}.{}.{} build {}\n{}", version.major, version.minor, version.patch,
                               info.number(), util::string::Lowercase(BuildInfo::TypeString(info.type())));
        }();

        // reserve space inside the panel so both fonts share its position and clip rectangle
        const auto line = [active](ImFont& font, float size, const char* text) {
            ImGui::PushFont(&font, size);
            const auto pos = ImGui::GetCursorScreenPos();
            ImGui::Dummy({1.0f, ImGui::CalcTextSize(text).y});
            auto* list = ImGui::GetWindowDrawList();
            if (active) {
                list->AddText({pos.x + 1.0f, pos.y + 1.0f}, IM_COL32(0, 0, 0, 255), text);
            }
            list->AddText(pos, IM_COL32(255, 255, 255, active ? 255 : 89), text);
            ImGui::PopFont();
        };

        line(titleFont, STATS_TITLE_FONT_SIZE, "avara3d");
        line(bodyFont, STATS_BODY_FONT_SIZE, build.c_str());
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

    void DrawSimulation(Panel& panel, const SimulationStats& sim, const PlotSamples& plots) {

        panel.indent();
        panel.plot(plots.steps, {.label = "steps",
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
        panel.value("sim time", FormatSimulationTime(sim.time));
        panel.value("time step", sim.timeStep > 0.0 ? std::format("1/{:.5g}s", 1.0 / sim.timeStep) : "off");
        panel.value("time scale", sim.timeScale == std::floor(sim.timeScale)
                                      ? std::format("{:.1f}x", sim.timeScale)
                                      : std::format("{:.4g}x", sim.timeScale));
        panel.unindent();
    }

    void DrawRendering(Panel&                panel,
                       const RenderingStats& stats,
                       const Averages&       avg,
                       const PlotSamples&    plots,
                       bool                  gpuTimingAvailable) {

        panel.indent();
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
        DrawTiming(panel, "panel", plots.panelTime, avg.panelTime);
        DrawTiming(panel, "present", plots.presentTime, avg.presentTime);

        panel.value("draw calls", FormatCount(stats.drawCalls()));
        panel.indent();
        panel.value("opaque", FormatCount(stats.opaqueDrawCalls));
        panel.value("mask", FormatCount(stats.maskDrawCalls));
        panel.value("transparent", FormatCount(stats.transparentDrawCalls));
        panel.value("other", FormatCount(stats.otherDrawCalls));
        panel.unindent();
        panel.value("triangles", FormatTriangles(stats.triangles));
        panel.value("pipeline changes", FormatCount(stats.pipelineChanges));
        panel.value("program changes", FormatCount(stats.programChanges));
        panel.value("texture binds", FormatCount(stats.textureBinds));
        panel.value("culled items", FormatCount(stats.culledItems));
        panel.value("submitted items", FormatCount(stats.submittedItems));
        panel.value("render passes", FormatCount(stats.renderPasses));
        panel.unindent();
    }

    void DrawPhysics(Panel& panel, const PhysicsStats& stats, const Averages& avg, const PlotSamples& plots) {

        panel.indent();
        DrawTiming(panel, "step", plots.physicsStepTime, avg.physicsStepTime);
        panel.value("bodies", FormatCount(stats.bodyCount()));
        panel.indent();
        panel.value("static", FormatCount(stats.staticBodies));
        panel.value("dynamic", FormatCount(stats.dynamicBodies));
        panel.value("kinematic", FormatCount(stats.kinematicBodies));
        panel.unindent();
        panel.value("shapes", FormatCount(stats.shapeCount()));
        panel.indent();
        panel.value("primitive", FormatCount(stats.primitiveShapes));
        panel.value("bounding box", FormatCount(stats.boundingBoxShapes));
        panel.value("convex", FormatCount(stats.convexHullShapes));
        panel.value("concave", FormatCount(stats.concavePolyhedronShapes));
        panel.unindent();
        panel.value("sleeping bodies", FormatCount(stats.sleepingBodies));
        panel.value("contacts", FormatCount(stats.activeContacts));
        panel.unindent();
    }

    void DrawApplication(Panel& panel, const ApplicationStats& avg, const PlotSamples& plots) {

        panel.indent();
        DrawTiming(panel, "application", plots.applicationTime, avg.totalTime);
        panel.value("runner update", FormatTime(avg.runnerUpdateTime));
        panel.value("input did update", FormatTime(avg.inputDidUpdateTime));
        panel.value("scene will step", FormatTime(avg.sceneWillStepTime));
        panel.value("scene did step", FormatTime(avg.sceneDidStepTime));
        panel.value("frame did begin", FormatTime(avg.frameDidBeginTime));
        panel.value("contact did begin", FormatTime(avg.contactDidBeginTime));
        panel.value("contact did continue", FormatTime(avg.contactDidContinueTime));
        panel.value("contact did end", FormatTime(avg.contactDidEndTime));
        panel.unindent();
    }

    void DrawResources(Panel&                  panel,
                       const GPUResourceStats& stats,
                       const PlotSamples&      plots,
                       string_view             current) {

        panel.indent();
        panel.value("meshes", FormatCount(stats.meshes));
        panel.value("elements", FormatCount(stats.elements));
        panel.value("textures", FormatCount(stats.textures));
        panel.value("samplers", FormatCount(stats.samplers));
        panel.value("pipelines", FormatCount(stats.pipelines));
        panel.value("programs", FormatCount(stats.programs));
        panel.value("render targets", FormatCount(stats.renderTargets));

        panel.spacer(6.0f);
        const auto usage = stats.memory.totalUsage();
        panel.value("vertex buffers", FormatMemorySize(usage.vertexBufferBytes));
        panel.value("index buffers", FormatMemorySize(usage.indexBufferBytes));
        panel.value("textures", FormatMemorySize(usage.textureBytes));
        panel.value("render targets", FormatMemorySize(usage.renderTargetBytes));
        panel.value("uniforms", FormatMemorySize(usage.uniformBufferBytes));
        panel.value("other", FormatMemorySize(usage.otherBytes));

        panel.spacer(6.0f);
        panel.plot(plots.gpuMemoryMiB, {.label = "current",
                                        .value = current,
                                        .height = 24.0f,
                                        .minimum = 0.0f});
        panel.value("peak", FormatMemorySize(stats.memory.peakTotalBytes));

        panel.spacer(6.0f);
        panel.value("created", FormatCount(stats.created));
        panel.value("released", FormatCount(stats.released));
        panel.value("uploaded", FormatMemorySize(stats.uploadedBytes));
        panel.unindent();
    }

    void DrawScene(Panel& panel, const SceneStats& stats, string_view nodes) {

        panel.indent();
        panel.value("nodes", nodes);
        panel.value("unique meshes", FormatCount(stats.uniqueMeshes));
        panel.value("mesh instances", FormatCount(stats.meshInstances));
        panel.value("elements", FormatCount(stats.elements));
        panel.value("triangles", FormatTriangles(stats.triangles));

        panel.spacer(6.0f);
        panel.value("lights", FormatCount(stats.lights));
        panel.indent();
        panel.value("ambient", FormatCount(stats.ambientLights));
        panel.value("point", FormatCount(stats.pointLights));
        panel.value("spot", FormatCount(stats.spotLights));
        panel.value("directional", FormatCount(stats.directionalLights));
        panel.unindent();

        panel.spacer(6.0f);
        panel.value("cameras", FormatCount(stats.cameras));
        panel.unindent();
    }

    void DrawSystem(Panel& panel, const SystemStats& stats, const SystemStats::Graphics& graphics) {

        panel.indent();
        const auto field = [&](string_view label, string_view value) {
            if (value.empty()) {
                value = "unavailable";
            }
            // long driver strings need a separate wrapping line
            const float width = ImGui::CalcTextSize(label.data(), label.data() + label.size()).x
                                + ImGui::CalcTextSize(value.data(), value.data() + value.size()).x;
            if (width + 20.0f <= ImGui::GetContentRegionAvail().x) {
                panel.value(label, value);
            }
            else {
                panel.text(label);
                panel.indent();
                panel.text(value);
                panel.unindent();
            }
        };
        field("platform", SystemStats::platform);
        field("architecture", SystemStats::architecture);
        field("renderer", graphics.renderer);
        field("version", graphics.version);
        field("vendor", graphics.vendor);
        field("gpu", graphics.gpu);

        panel.spacer(6.0f);
        const auto size = [](math::uvec2 dimensions) {
            return std::format("{}×{}", dimensions.x, dimensions.y);
        };
        panel.value("window", size(stats.windowSize));
        panel.value("framebuffer", size(stats.framebufferSize));
        panel.value("render size", size(stats.renderSize));
        panel.value("msaa", stats.msaaSamples > 1 ? std::format("{}x", stats.msaaSamples) : "off");
        panel.value("vsync", stats.vSyncEnabled ? "on" : "off");
        panel.unindent();
    }

} // namespace

// [Internal Member Functions]

void StatsPanel::PlotSamples::collect(const FrameStatsHistory& history,
                                      const Sections&          sections,
                                      bool                     gpuTimingAvailable) {

    constexpr float BYTES_PER_MIB = 1024.0f * 1024.0f;

    const auto& samples = history.samples();
    const auto  count = samples.size();
    const auto  renderCount = sections.rendering ? count : 0;

    frameTime.resize(count);
    steps.resize(sections.simulation ? count : 0);
    discardMarkers.resize(steps.size());
    physicsStepTime.resize(sections.physics ? count : 0);
    applicationTime.resize(sections.application ? count : 0);
    renderTime.resize(renderCount);
    prepTime.resize(renderCount);
    submitTime.resize(renderCount);
    gpuDrawTime.resize(gpuTimingAvailable ? renderCount : 0);
    panelTime.resize(renderCount);
    presentTime.resize(renderCount);
    gpuMemoryMiB.resize(sections.gpuResources ? count : 0);

    const auto ms = [](chrono::nanoseconds time) {
        return static_cast<float>(util::chrono::Milliseconds(time));
    };

    for (size_t i = 0; i < count; ++i) {
        const auto& stats = samples[i].stats;
        frameTime[i] = ms(stats.frameTime);

        if (sections.simulation) {
            steps[i] = static_cast<float>(stats.simulation.stepsThisUpdate);
            discardMarkers[i] = stats.simulation.discardedTime > 0.0 ? 1.0f : 0.0f;
        }
        if (sections.physics) {
            physicsStepTime[i] = ms(stats.physics.stepTime);
        }
        if (sections.application) {
            applicationTime[i] = ms(stats.application.totalTime);
        }

        const bool rendered = stats.frameIndex.has_value();
        if (sections.rendering) {
            const auto& rendering = stats.rendering;
            renderTime[i] = rendered ? ms(rendering.renderTime) : F32_QUIET_NAN;
            prepTime[i] = rendered ? ms(rendering.prepTime) : F32_QUIET_NAN;
            submitTime[i] = rendered ? ms(rendering.submitTime) : F32_QUIET_NAN;
            panelTime[i] = rendered ? ms(rendering.panelTime) : F32_QUIET_NAN;
            presentTime[i] = rendered ? ms(rendering.presentTime) : F32_QUIET_NAN;

            if (gpuTimingAvailable) {
                gpuDrawTime[i] = rendered && rendering.gpuDrawTime ? ms(*rendering.gpuDrawTime) : F32_QUIET_NAN;
            }
        }
        if (sections.gpuResources) {
            const auto& memory = stats.gpuResources.memory;
            gpuMemoryMiB[i] = rendered ? static_cast<float>(memory.totalBytes()) / BYTES_PER_MIB : F32_QUIET_NAN;
        }
    }
}

// [Internal Lifecycle Functions]

StatsPanel::StatsPanel():
    _titleImFont {nullptr},
    _bodyImFont {nullptr} {}

StatsPanel::~StatsPanel() = default;

// [Internal Member Functions]

void StatsPanel::initialize(ImguiContext& context) {

    _bodyImFont = context.defaultFont();

    if (!_bodyImFont) {
        throw runtime_error("ImguiContext has no default UI font.");
    }

    auto panelTitleFont = util::fs::FontAt(STATS_TITLE_FONT);

    if (panelTitleFont && panelTitleFont->buffer() && panelTitleFont->buffer()->size()) {
        _titleImFont = context.addFont(std::move(*panelTitleFont));
    }
    else {
        throw runtime_error(std::format("Unable to load font: {}", STATS_TITLE_FONT));
    }
}

void StatsPanel::draw(const RenderContext&,
                      const Scene&,
                      FrameStats&              stats,
                      const FrameStatsHistory& statsHistory,
                      Scene::DebugOptions      debugOptions,
                      bool                     gpuTimingAvailable) {

    const bool showStats = util::bitmask::contains(debugOptions, Scene::DebugOptions::ShowStatsPanel);
    const auto viewport = ImGui::GetIO().DisplaySize;
    const float width = math::clamp(viewport.x - 2.0f * STATS_INSET, 1.0f, STATS_WIDTH);
    float bodyTop = 0.0f;

    // use a separate, input-transparent panel to keep the header fixed while the sections scroll
    {
        ui::Panel header("a3d.stats.header", {.width = width,
                                             .padding = {.top = 4.0f, .left = STATS_INSET},
                                             .anchor = Panel::Anchor::TopLeft,
                                             .interactive = false});
        DrawBrand(*_titleImFont, *_bodyImFont, showStats);
        if (!showStats) {
            _refreshPlots = true;
            _nextAverageUpdate = {};
            return;
        }

        const auto now = chrono::steady_clock::now();
        if (now >= _nextAverageUpdate) {
            _averages = statsHistory.averages(FRAME_STATS_AVERAGING_DURATION);
            _nextAverageUpdate = now + FRAME_STATS_AVERAGE_UPDATE_INTERVAL;
        }

        // refresh every other visible frame and immediately when the panel opens
        const bool hadGpuTiming = !_plots.gpuDrawTime.empty();
        const bool timingChanged = _sections.rendering && hadGpuTiming != gpuTimingAvailable;
        if (_refreshPlots || _plots.frameTime.empty() || timingChanged) {
            _plots.collect(statsHistory, _sections, gpuTimingAvailable);
            _refreshPlots = false;
        }
        else {
            _refreshPlots = true;
        }

        const double fps = _averages.fps();
        const auto   rate = fps > 0.0 && fps < 1.0 ? std::format("{:.2f}", fps)
                                                  : FormatCount(static_cast<uint64_t>(std::llround(fps)));
        header.value("", rate + "fps", {.top = 6.0f});
        DrawTiming(header, "frame", _plots.frameTime, _averages.frameTime, 34.0f);
        bodyTop = ImGui::GetCursorScreenPos().y;
    }

    if (bodyTop + STATS_INSET >= viewport.y) {
        return;
    }

    ui::Panel panel("a3d.stats", {.width = width,
                                  .padding = {.top = bodyTop, .bottom = STATS_INSET, .left = STATS_INSET},
                                  .anchor = Panel::Anchor::TopLeft});

    // keep all ten body plots within a 16-bit draw list even without texture-backed lines
    auto& flags = ImGui::GetWindowDrawList()->Flags;
    if (sizeof(ImDrawIdx) == 2 && !(flags & ImDrawListFlags_AllowVtxOffset)
        && !(flags & ImDrawListFlags_AntiAliasedLinesUseTex)) {
        flags &= ~ImDrawListFlags_AntiAliasedLines;
    }

    const auto plotSection = [&](string_view label, string_view summary, bool& expanded) {
        const bool wasExpanded = expanded;
        if (!panel.section(label, summary, expanded)) {
            return false;
        }
        if (!wasExpanded) {
            // populate the newly opened plots immediately from the retained history
            _plots.collect(statsHistory, _sections, gpuTimingAvailable);
        }
        return true;
    };

    const auto steps = stats.simulation.stepsThisUpdate;
    if (plotSection("simulation", std::format("{} step{}", steps, steps == 1 ? "" : "s"), _sections.simulation)) {
        DrawSimulation(panel, stats.simulation, _plots);
    }
    if (plotSection("rendering", FormatTime(_averages.renderTime), _sections.rendering)) {
        DrawRendering(panel, stats.rendering, _averages, _plots, gpuTimingAvailable);
    }
    if (plotSection("physics", FormatTime(_averages.physicsStepTime), _sections.physics)) {
        DrawPhysics(panel, stats.physics, _averages, _plots);
    }
    if (plotSection("application", FormatTime(_averages.application.totalTime), _sections.application)) {
        DrawApplication(panel, _averages.application, _plots);
    }

    const auto current = FormatMemorySize(stats.gpuResources.memory.totalBytes());
    if (plotSection("gpu resources", current, _sections.gpuResources)) {
        DrawResources(panel, stats.gpuResources, _plots, current);
    }

    const auto nodes = FormatCount(stats.scene.nodes);
    if (panel.section("scene", nodes + (stats.scene.nodes == 1 ? " node" : " nodes"), _sections.scene)) {
        DrawScene(panel, stats.scene, nodes);
    }

    static const SystemStats::Graphics unavailable {};
    const auto& graphics = stats.system.graphics ? *stats.system.graphics : unavailable;
    if (panel.section("system", graphics.renderer, _sections.system)) {
        DrawSystem(panel, stats.system, graphics);
    }
}

} // namespace a3d
