//
//  App.h
//  wave
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_TEST_SANDBOX_WAVE_APP_H
#define AVARA3D_TEST_SANDBOX_WAVE_APP_H

#include <memory>

#include "a3d/Application.h"
#include "Wave.h"

namespace a3d {

class Window;

} // namespace a3d

namespace sandbox::wave {

class App : public a3d::Application {
public:
    // [Public Lifecycle Functions]

    App(int argc, char* argv[]);
    ~App() override;

protected:
    // [Application Protected Member Functions]

    std::unique_ptr<a3d::Scene> init() override;
    bool                        shouldContinue(const a3d::Scene& scene) override;

    void inputDidUpdate(a3d::Runner&                         runner,
                        a3d::Scene&                          scene,
                        a3d::InputContext&                   inputContext,
                        const a3d::InputContext::UpdateInfo& info) override;
    void frameDidBegin(a3d::Runner&                        runner,
                       a3d::Scene&                         scene,
                       a3d::VisualWorld&                   visualWorld,
                       const a3d::VisualWorld::RenderInfo& info) override;

private:
    // [Private Member Functions]

    // void show(Wave::Riders kind);

    // [Private Member Variables]

    std::unique_ptr<a3d::Window> _window;
    std::unique_ptr<Wave>        _wave;
    bool                         _playing;
    unsigned                     _stage;
    double                       _nextStageTime;
};

} // namespace sandbox::wave
#endif // AVARA3D_TEST_SANDBOX_WAVE_APP_H
