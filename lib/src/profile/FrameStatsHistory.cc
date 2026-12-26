//
//  FrameStatsHistory.cc
//  avara3d
//
//  Created by Morgan Davis on 12/6/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/profile/FrameStatsHistory.h"

using namespace std;

namespace a3d {

// [Public Static Member Functions]

void FrameStatsHistory::GetAverages(const FrameStatsHistory&       history,
                                    chrono::nanoseconds&           frameInterval,
                                    chrono::nanoseconds&           frame,
                                    chrono::nanoseconds&           renderPrep,
                                    chrono::nanoseconds&           renderSubmit,
                                    optional<chrono::nanoseconds>& gpuDraw,
                                    chrono::nanoseconds&           physics,
                                    chrono::nanoseconds&           appCpu,
                                    chrono::milliseconds           averagingDuration) {

    frameInterval = chrono::nanoseconds {0};
    frame = chrono::nanoseconds {0};
    renderPrep = chrono::nanoseconds {0};
    renderSubmit = chrono::nanoseconds {0};
    gpuDraw.reset();
    physics = chrono::nanoseconds {0};
    appCpu = chrono::nanoseconds {0};

    const SteadyTimePoint now = chrono::steady_clock::now();

    chrono::nanoseconds gpuTotal {};
    unsigned gpuCount = 0;
    unsigned intervalCount = 0;
    unsigned count = 0;

    for (auto it = history._samples.rbegin(); it != history._samples.rend(); ++it) {

        const auto& [sampleTime, sample] = *it;

        if ((now - sampleTime) >= averagingDuration) {
            break;
        }

        if (sample.frameInterval > chrono::nanoseconds::zero()) {
            frameInterval += sample.frameInterval;
            ++intervalCount;
        }

        if (sample.rendering.gpuDrawTime) {
            gpuTotal += *sample.rendering.gpuDrawTime;
            ++gpuCount;
        }

        frame += sample.frameTime;
        renderPrep += sample.rendering.prepTime;
        renderSubmit += sample.rendering.submitTime;
        physics += sample.physics.stepTime;
        appCpu += sample.application.totalTime;

        ++count;
    }

    if (intervalCount > 0) {
        frameInterval /= intervalCount;
    }

    if (gpuCount > 0) {
        gpuDraw = gpuTotal / gpuCount;
    }

    if (count > 0) {
        frame /= count;
        renderPrep /= count;
        renderSubmit /= count;
        physics /= count;
        appCpu /= count;
    }
}

// [Public Lifecycle Functions]

FrameStatsHistory::FrameStatsHistory(chrono::milliseconds historyTime):
    _historyTime(historyTime) {}

// [Public Member Functions]

void FrameStatsHistory::add(FrameStats stats) {

    const SteadyTimePoint now = chrono::steady_clock::now();

    _samples.push_back({now, stats});

    while (!_samples.empty()
           //&& chrono::duration<float>(now - get<0>(_samples.front())).count() > _historyTime) {
           && ((now - get<0>(_samples.front())) > _historyTime)) {
        _samples.pop_front();
    }
}

void FrameStatsHistory::recordGpuDrawTime(uint64_t frameIndex, chrono::nanoseconds time) {

    // results usually arrive a few frames late. the original sample may have expired
    for (auto it = _samples.rbegin(); it != _samples.rend(); ++it) {
        auto& sample = get<1>(*it);
        if (!sample.frameIndex || *sample.frameIndex > frameIndex) {
            continue;
        }
        if (*sample.frameIndex == frameIndex) {
            sample.rendering.gpuDrawTime = time;
        }
        break;
    }
}

const deque<tuple<FrameStatsHistory::SteadyTimePoint, FrameStats>>& FrameStatsHistory::samples() const {
    return _samples;
}

} // namespace a3d
