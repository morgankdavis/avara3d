//
//  FrameStatsHistory.cc
//  avara3d
//
//  Created by Morgan Davis on 12/6/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/profile/FrameStatsHistory.h"

#include "a3d/util/Chrono.h"

using namespace std;

namespace a3d {

// [Internal Member Functions]

double FrameStatsHistory::Averages::fps() const {
    const double seconds = util::chrono::Seconds(frameInterval);
    return seconds > 0.0 ? 1.0 / seconds : 0.0;
}

// [Internal Lifecycle Functions]

FrameStatsHistory::FrameStatsHistory(chrono::milliseconds historyTime):
    _historyTime(historyTime) {}

// [Internal Member Functions]

void FrameStatsHistory::add(const FrameStats& stats) {

    const auto now = chrono::steady_clock::now();
    _samples.emplace_back(now, stats);

    while (!_samples.empty() && now - _samples.front().completedAt > _historyTime) {
        _samples.pop_front();
    }
}

void FrameStatsHistory::recordGpuDrawTime(uint64_t frameIndex, chrono::nanoseconds time) {

    // results usually arrive a few frames late. the original sample may have expired
    for (auto it = _samples.rbegin(); it != _samples.rend(); ++it) {
        auto& sample = it->stats;
        if (!sample.frameIndex || *sample.frameIndex > frameIndex) {
            continue;
        }
        if (*sample.frameIndex == frameIndex) {
            sample.rendering.gpuDrawTime = time;
        }
        break;
    }
}

const deque<FrameStatsHistory::Sample>& FrameStatsHistory::samples() const {
    return _samples;
}

FrameStatsHistory::Averages FrameStatsHistory::averages(chrono::milliseconds window) const {

    Averages result {};
    if (_samples.empty() || window <= chrono::milliseconds::zero()) {
        return result;
    }

    // a slow frame in progress must not age the last completed frame out of the window
    const auto end = _samples.back().completedAt;

    unsigned            updates = 0;
    unsigned            intervals = 0;
    unsigned            frames = 0;
    unsigned            gpuSamples = 0;
    chrono::nanoseconds gpuTotal {};

    auto& app = result.application;
    for (auto it = _samples.rbegin(); it != _samples.rend(); ++it) {
        if (end - it->completedAt >= window) {
            break;
        }

        const auto& stats = it->stats;
        if (stats.frameInterval > chrono::nanoseconds::zero()) {
            result.frameInterval += stats.frameInterval;
            ++intervals;
        }

        ++updates;
        result.frameTime += stats.frameTime;
        result.physicsStepTime += stats.physics.stepTime;

        const auto& callbacks = stats.application;
        app.totalTime += callbacks.totalTime;
        app.runnerUpdateTime += callbacks.runnerUpdateTime;
        app.inputDidUpdateTime += callbacks.inputDidUpdateTime;
        app.sceneWillStepTime += callbacks.sceneWillStepTime;
        app.sceneDidStepTime += callbacks.sceneDidStepTime;
        app.frameDidBeginTime += callbacks.frameDidBeginTime;
        app.contactDidBeginTime += callbacks.contactDidBeginTime;
        app.contactDidContinueTime += callbacks.contactDidContinueTime;
        app.contactDidEndTime += callbacks.contactDidEndTime;

        if (!stats.frameIndex) {
            continue;
        }

        ++frames;
        const auto& rendering = stats.rendering;
        result.renderTime += rendering.renderTime;
        result.prepTime += rendering.prepTime;
        result.gatherTime += rendering.gatherTime;
        result.assembleTime += rendering.assembleTime;
        result.sortTime += rendering.sortTime;
        result.resolveTime += rendering.resolveTime;
        result.submitTime += rendering.submitTime;
        result.panelTime += rendering.panelTime;
        result.presentTime += rendering.presentTime;

        if (rendering.gpuDrawTime) {
            gpuTotal += *rendering.gpuDrawTime;
            ++gpuSamples;
        }
    }

    if (intervals > 0) {
        result.frameInterval /= intervals;
    }

    result.frameTime /= updates;
    result.physicsStepTime /= updates;
    app.totalTime /= updates;
    app.runnerUpdateTime /= updates;
    app.inputDidUpdateTime /= updates;
    app.sceneWillStepTime /= updates;
    app.sceneDidStepTime /= updates;
    app.frameDidBeginTime /= updates;
    app.contactDidBeginTime /= updates;
    app.contactDidContinueTime /= updates;
    app.contactDidEndTime /= updates;

    if (frames > 0) {
        result.renderTime /= frames;
        result.prepTime /= frames;
        result.gatherTime /= frames;
        result.assembleTime /= frames;
        result.sortTime /= frames;
        result.resolveTime /= frames;
        result.submitTime /= frames;
        result.panelTime /= frames;
        result.presentTime /= frames;
    }

    if (gpuSamples > 0) {
        result.gpuDrawTime = gpuTotal / gpuSamples;
    }

    return result;
}

} // namespace a3d
