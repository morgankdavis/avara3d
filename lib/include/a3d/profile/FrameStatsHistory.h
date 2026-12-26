//
//  FrameStatsHistory.h
//  avara3d
//
//  Created by Morgan Davis on 12/6/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_PROFILE_FRAMESTATSHISTORY_H
#define AVARA3D_PROFILE_FRAMESTATSHISTORY_H

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>

#include "a3d/profile/FrameStats.h"

namespace a3d {

class FrameStatsHistory {

public:
    // [Internal Types]

    using SteadyTimePoint = std::chrono::time_point<std::chrono::steady_clock>;

    struct Sample {
        SteadyTimePoint completedAt;
        FrameStats      stats;
    };

    struct Averages {

        double fps() const;

        // per update, excluding the first update's missing interval
        std::chrono::nanoseconds frameInterval {};
        std::chrono::nanoseconds frameTime {};
        std::chrono::nanoseconds physicsStepTime {};
        ApplicationStats         application {};

        // per rendered frame
        std::chrono::nanoseconds renderTime {};
        std::chrono::nanoseconds prepTime {};
        std::chrono::nanoseconds gatherTime {};
        std::chrono::nanoseconds assembleTime {};
        std::chrono::nanoseconds sortTime {};
        std::chrono::nanoseconds resolveTime {};
        std::chrono::nanoseconds submitTime {};
        std::chrono::nanoseconds panelTime {};
        std::chrono::nanoseconds presentTime {};

        // only frames with completed GPU queries contribute
        std::optional<std::chrono::nanoseconds> gpuDrawTime {};
    };

    // [Internal Lifecycle Functions]

    explicit FrameStatsHistory(std::chrono::milliseconds historyTime);

    // [Internal Member Functions]

    void                      add(const FrameStats& stats);
    void                      recordGpuDrawTime(std::uint64_t frameIndex, std::chrono::nanoseconds time);

    const std::deque<Sample>& samples() const;

    // the window ends at the latest completed update
    Averages                  averages(std::chrono::milliseconds window) const;

private:
    // [Private Member Variables]

    std::chrono::milliseconds _historyTime;
    std::deque<Sample>        _samples;
};

} // namespace a3d

#endif // AVARA3D_PROFILE_FRAMESTATSHISTORY_H
