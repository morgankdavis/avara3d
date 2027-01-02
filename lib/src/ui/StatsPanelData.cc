//
//  StatsPanelData.cc
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/StatsPanelData.h"

#include <chrono>
#include <stdexcept>

#include <imgui/imgui.h>

#include "a3d/Math.h"
#include "a3d/util/Chrono.h"

using namespace std;

namespace a3d::ui {
namespace {

    // [Private Constants]

    constexpr chrono::milliseconds FRAME_STATS_AVERAGING_DURATION {250};
    constexpr chrono::milliseconds FRAME_STATS_AVERAGE_UPDATE_INTERVAL {100};

} // namespace

// [Internal Lifecycle Functions]

StatsPanelData::StatsPanelData():
    _world {},
    _history {},
    _gpuTimingAvailable {},
    _averages {},
    _nextAverageUpdate {},
    _usedAverages {},
    _refreshPlots {} {}

// [Internal Static Member Functions]

StatsPanelData& StatsPanelData::Current() {
    if (!ImGui::GetCurrentContext() || !ImGui::GetIO().UserData) {
        throw logic_error("A stats section requires an active A3D UI frame.");
    }
    return *static_cast<StatsPanelData*>(ImGui::GetIO().UserData);
}

// [Internal Member Functions]

void StatsPanelData::beginFrame(VisualWorld* world, const FrameStatsHistory& history, bool gpuTimingAvailable) {

    // A3D owns the ImGui context. Bind only for the UI frame, including the application's callbacks.
    ImGui::GetIO().UserData = this;
    _world = world;
    _history = &history;

    const bool reset = history.samples().empty() || gpuTimingAvailable != _gpuTimingAvailable;
    _gpuTimingAvailable = gpuTimingAvailable;
    if (reset || !_usedAverages) {
        _nextAverageUpdate = {};
    }
    _usedAverages = false;

    _previous = reset ? PlotMask {} : _requested;
    _requested.reset();
    _refreshPlots = _previous.none() || !_refreshPlots;
}

void StatsPanelData::endFrame() {
    ImGui::GetIO().UserData = nullptr;
    // Do not throttle the first real sample after a frame with no history.
    if (_history->samples().empty()) {
        _usedAverages = false;
        _requested.reset();
    }
    _world = nullptr;
    _history = nullptr;
}

VisualWorld& StatsPanelData::world() const {
    if (!_world) {
        throw logic_error("No VisualWorld is attached to the active render context.");
    }
    return *_world;
}

bool StatsPanelData::gpuTimingAvailable() const {
    return _gpuTimingAvailable;
}

const FrameStats& StatsPanelData::stats() const {

    // A Runner update can complete without rendering. Skip those updates for the point-in-time counters.
    const auto& samples = _history->samples();
    for (auto it = samples.rbegin(); it != samples.rend(); ++it) {
        if (it->stats.frameIndex) {
            return it->stats;
        }
    }

    static const FrameStats empty {};
    return empty;
}

const FrameStatsHistory::Averages& StatsPanelData::averages() {

    if (!_usedAverages) {
        const auto now = chrono::steady_clock::now();
        if (now >= _nextAverageUpdate) {
            _averages = _history->averages(FRAME_STATS_AVERAGING_DURATION);
            _nextAverageUpdate = now + FRAME_STATS_AVERAGE_UPDATE_INTERVAL;
        }
        _usedAverages = true;
    }
    return _averages;
}

const StatsPanelData::PlotSamples& StatsPanelData::plots(Plot plot) {

    // Batch the previous frame's visible plots into one history pass every other frame.
    // A newly opened section fills its own plots immediately, even on an intervening frame.
    if (_requested.none() && _refreshPlots) {
        auto mask = _previous;
        mask.set(plot);
        collectPlots(mask);
    }
    else if (!_previous.test(plot) && !_requested.test(plot)) {
        PlotMask mask;
        mask.set(plot);
        collectPlots(mask);
    }
    _requested.set(plot);
    return _plots;
}

// [Private Member Functions]

void StatsPanelData::collectPlots(PlotMask mask) {

    constexpr float BYTES_PER_MIB = 1024.0f * 1024.0f;
    const auto& samples = _history->samples();
    const auto  count = samples.size();

    if (mask[Frame]) {
        _plots.frameTime.resize(count);
    }
    if (mask[Simulation]) {
        _plots.steps.resize(count);
        _plots.discardMarkers.resize(count);
    }
    if (mask[Physics]) {
        _plots.physicsStepTime.resize(count);
    }
    if (mask[Application]) {
        _plots.applicationTime.resize(count);
    }
    if (mask[Rendering]) {
        _plots.renderTime.resize(count);
        _plots.prepTime.resize(count);
        _plots.submitTime.resize(count);
        _plots.gpuDrawTime.resize(_gpuTimingAvailable ? count : 0);
        _plots.presentTime.resize(count);
    }
    if (mask[GPUResources]) {
        _plots.gpuMemoryMiB.resize(count);
    }

    const auto ms = [](chrono::nanoseconds time) {
        return static_cast<float>(util::chrono::Milliseconds(time));
    };

    for (size_t i = 0; i < count; ++i) {
        const auto& stats = samples[i].stats;
        if (mask[Frame]) {
            _plots.frameTime[i] = ms(stats.frameTime);
        }
        if (mask[Simulation]) {
            _plots.steps[i] = static_cast<float>(stats.simulation.stepsThisUpdate);
            _plots.discardMarkers[i] = stats.simulation.discardedTime > 0.0 ? 1.0f : 0.0f;
        }
        if (mask[Physics]) {
            _plots.physicsStepTime[i] = ms(stats.physics.stepTime);
        }
        if (mask[Application]) {
            _plots.applicationTime[i] = ms(stats.application.totalTime);
        }

        const bool rendered = stats.frameIndex.has_value();
        if (mask[Rendering]) {
            const auto& rendering = stats.rendering;
            _plots.renderTime[i] = rendered ? ms(rendering.renderTime) : math::F32_QUIET_NAN;
            _plots.prepTime[i] = rendered ? ms(rendering.prepTime) : math::F32_QUIET_NAN;
            _plots.submitTime[i] = rendered ? ms(rendering.submitTime) : math::F32_QUIET_NAN;
            _plots.presentTime[i] = rendered ? ms(rendering.presentTime) : math::F32_QUIET_NAN;
            if (_gpuTimingAvailable) {
                const auto& time = samples[i].gpuDrawTime;
                _plots.gpuDrawTime[i] = time ? ms(*time) : math::F32_QUIET_NAN;
            }
        }
        if (mask[GPUResources]) {
            const auto& memory = stats.gpuResources.memory;
            _plots.gpuMemoryMiB[i] =
                rendered ? static_cast<float>(memory.totalBytes()) / BYTES_PER_MIB : math::F32_QUIET_NAN;
        }
    }
}

} // namespace a3d::ui
