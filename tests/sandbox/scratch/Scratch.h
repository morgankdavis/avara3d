//
//  Scratch.h
//  scratch
//
//  Created by Morgan Davis on 7/17/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_SCRATCH_H
#define AVARA3D_TEST_SANDBOX_SCRATCH_H

#include <array>
#include <cstddef>
#include <memory>
#include <random>

#include "a3d/Application.h"
#include "a3d/extension/camera/FlyCameraController.h"

namespace a3d {

class Node;
class Scene;
class Window;

} // namespace a3d

namespace sandbox::scratch {

class Scratch : public a3d::Application {

public:
    // [Public Lifecycle Functions]

    Scratch(int argc, char* argv[]);
    ~Scratch() override;

protected:
    // [Application Protected Member Functions]

    std::unique_ptr<a3d::Scene> init() override;
    a3d::SimulationConfig       simulationConfig() const override;
    bool                        shouldContinue(const a3d::Scene& scene) override;

    void inputDidUpdate(a3d::Runner&                         runner,
                        a3d::Scene&                          scene,
                        a3d::InputContext&                   inputContext,
                        const a3d::InputContext::UpdateInfo& info) override;

    void sceneWillStep(a3d::Runner& runner, a3d::Scene& scene, const a3d::Scene::StepInfo& info) override;

    void frameDidBegin(a3d::Runner&                        runner,
                       a3d::Scene&                         scene,
                       a3d::VisualWorld&                   visualWorld,
                       const a3d::VisualWorld::RenderInfo& info) override;

private:
    // [Private Types]

    using PlotSamples = std::array<float, 240>;

    // [Private Member Functions]

    void samplePlots();

    // [Private Member Variables]

    std::unique_ptr<a3d::Window>  _window;
    a3d::ext::FlyCameraController _cameraController;
    std::weak_ptr<a3d::Node>      _bananaNode;
    int                           _degreesPerSecond {30};
    bool                          _reverse {false};
    bool                          _bananaExpanded {true};
    float                         _panelScale {1.0f};
    int                           _panelMaxHeight {400};
    bool                          _panelInteractive {true};

    std::minstd_rand _random {42};
    std::size_t      _plotStep {0};
    PlotSamples      _sine {};
    PlotSamples      _noise {};
    PlotSamples      _spikes {};
    PlotSamples      _steps {};
    PlotSamples      _markers {};
};

} // namespace sandbox::scratch

#endif // AVARA3D_TEST_SANDBOX_SCRATCH_H
