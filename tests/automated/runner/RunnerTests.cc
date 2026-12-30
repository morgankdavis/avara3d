#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <optional>

#include "a3d/Runner.h"
#include "a3d/profile/FrameStatsHistory.h"
#include "a3d/scene/Scene.h"

using namespace a3d;

TEST_CASE("Runner is initially idle") {

    Scene  scene;
    Runner runner(scene);

    REQUIRE(runner.state() == Runner::State::Idle);
}

TEST_CASE("Runner publishes an independent snapshot after each update, even without rendering") {

    std::optional<FrameStats> first;
    {
        Scene  scene;
        Runner runner(scene);
        REQUIRE_FALSE(runner.frameStats());

        runner.updateCallback([](Runner& current, const Runner::UpdateInfo& info) {
            const auto previous = current.frameStats();
            if (info.updateIndex == 0) {
                REQUIRE_FALSE(previous);
            }
            else {
                REQUIRE(previous);
                REQUIRE(previous->updateIndex == info.updateIndex - 1);
            }
        });

        runner.start();
        runner.simulationPaused(true);
        runner.requestSimulationStep();
        REQUIRE(runner.update());

        first = runner.frameStats();
        REQUIRE(first);
        REQUIRE_FALSE(first->frameIndex);
        REQUIRE(first->frameInterval == std::chrono::nanoseconds::zero());
        REQUIRE(first->rendering.completedGpuDrawTimes().empty());
        REQUIRE(first->rendering.drawCalls() == 0);
        REQUIRE(first->display.msaaSamples == 0);

        REQUIRE(runner.update());
        const auto second = runner.frameStats();
        REQUIRE(second);
        REQUIRE(second->updateIndex == 1);
        REQUIRE(second->simulation.stepsThisUpdate == 0);
    }

    REQUIRE(first->updateIndex == 0);
    REQUIRE(first->simulation.stepsThisUpdate == 1);
}

TEST_CASE("GPU timings are reported on receipt and plotted against their originating frames") {

    using namespace std::chrono_literals;

    FrameStatsHistory history {3s};
    FrameStats        stats {};
    stats.frameIndex = 0;
    history.add(stats);

    stats.updateIndex = 1;
    stats.frameIndex.reset();
    history.add(stats);

    stats.updateIndex = 2;
    stats.frameIndex = 1;
    history.add(stats);
    REQUIRE_FALSE(history.averages(1s).gpuDrawTime);

    stats.updateIndex = 3;
    stats.frameIndex = 2;
    stats.rendering.addGpuDrawTime(0, 2ms);
    stats.rendering.addGpuDrawTime(1, 6ms);
    history.add(stats);

    const auto& samples = history.samples();
    REQUIRE(samples.size() == 4);
    REQUIRE(samples[0].gpuDrawTime == 2ms);
    REQUIRE_FALSE(samples[1].gpuDrawTime);
    REQUIRE(samples[2].gpuDrawTime == 6ms);
    REQUIRE_FALSE(samples[3].gpuDrawTime);
    REQUIRE(history.averages(1s).gpuDrawTime == 4ms);

    REQUIRE(samples[0].stats.rendering.completedGpuDrawTimes().empty());
    const auto copy = samples[3].stats;
    const auto results = copy.rendering.completedGpuDrawTimes();
    REQUIRE(results.size() == 2);
    REQUIRE(results[0].frameIndex == 0);
    REQUIRE(results[0].time == 2ms);
    REQUIRE(results[1].frameIndex == 1);
    REQUIRE(results[1].time == 6ms);
    REQUIRE(results.data() != samples[3].stats.rendering.completedGpuDrawTimes().data());
}

TEST_CASE("GPU results remain available when the original frame has left history") {

    using namespace std::chrono_literals;

    FrameStatsHistory history {3s};
    FrameStats        stats {};
    stats.updateIndex = 10;
    stats.frameIndex = 10;
    stats.rendering.addGpuDrawTime(2, 7ms);
    history.add(stats);

    const auto& sample = history.samples().back();
    REQUIRE_FALSE(sample.gpuDrawTime);
    REQUIRE_FALSE(history.averages(1s).gpuDrawTime);
    const auto results = sample.stats.rendering.completedGpuDrawTimes();
    REQUIRE(results.size() == 1);
    REQUIRE(results.front().frameIndex == 2);
    REQUIRE(results.front().time == 7ms);
}
