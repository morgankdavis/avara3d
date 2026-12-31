//
//  App.h
//  ballpit
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_BALLPIT_APP_H
#define AVARA3D_TEST_SANDBOX_BALLPIT_APP_H

#include <memory>
#include <optional>

#include "a3d/Application.h"
#include "a3d/extension/camera/TurntableCameraController.h"
#include "BallPit.h"

namespace a3d {

class Window;

} // namespace a3d

namespace sandbox::ballpit {

class App : public a3d::Application {
public:
    // [Public Lifecycle Functions]

    App(int argc, char* argv[]);
    ~App() override;

protected:
    // [Application Protected Member Functions]

    std::unique_ptr<a3d::Scene> init() override;
    a3d::SimulationConfig       simulationConfig() const override;
    bool                        shouldContinue(const a3d::Scene& scene) override;
    void runnerUpdate(a3d::Runner& runner, a3d::Scene& scene, const a3d::Runner::UpdateInfo& info) override;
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
    // [Private Member Functions]

    void resetView();
    void pickBall(const a3d::Scene& scene, const a3d::math::vec2& position);
    void drawPanel(a3d::Runner& runner, a3d::Scene& scene);

    // [Private Member Variables]

    std::unique_ptr<a3d::Window>        _window;
    std::unique_ptr<BallPit>            _pit;
    std::shared_ptr<a3d::Node>          _camera;
    a3d::ext::TurntableCameraController _controller;
    std::optional<a3d::math::vec3>      _pendingExplosion;
    unsigned                            _count;
    bool                                _resetRequested;
    bool                                _allowResting;
    float                               _restitution;
    int                                 _speed;
    bool                                _glassVisible;
    float                               _gravity;
    float                               _strength;
    float                               _radius;
};

} // namespace sandbox::ballpit

#endif // AVARA3D_TEST_SANDBOX_BALLPIT_APP_H
