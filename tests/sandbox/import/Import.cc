//
//  Import.cc
//  import
//
//  Created by Morgan Davis on 7/11/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "Import.h"

#include <iostream>
#include <memory>
#include <utility>

#include "a3d/a3d.h"
#include "a3d/util/Filesystem.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::import {

namespace {

    // [Private Constants]

    const log::Level                  APP_LOG_LEVEL {log::Level::Debug};
    const uvec2                       WINDOW_SIZE {1280, 768};
    const bool                        FULLSCREEN {false};
    const bool                        ENABLE_HIGH_DPI {true};
    const RenderContext::Antialiasing ANTIALIASING {RenderContext::Antialiasing::Msaa4X};
    const bool                        ENABLE_VSYNC {false};
    const bool                        CAPTURE_CURSOR {false};

} // namespace

// [Public Lifecycle Functions]

Import::Import(int argc, char* argv[]):
    Application(argc, argv, APP_LOG_LEVEL) {}

Import::~Import() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> Import::init() {
    try {
        _window = make_unique<Window>(WINDOW_SIZE, FULLSCREEN, ENABLE_HIGH_DPI, ANTIALIASING);
        _window->vSyncEnabled(ENABLE_VSYNC);
        _window->cursorCaptured(CAPTURE_CURSOR);

        auto visualWorld = make_unique<VisualWorld>(*_window);
        visualWorld->background(Color(u8vec3 {109, 136, 164}));
        //visualWorld->defaultLightingEnabled(true);

        auto scene = make_unique<Scene>();
        scene->visualWorld(std::move(visualWorld));
        scene->inputContext(Window::InputContext());

        auto testScene =
            util::fs::SceneAt("import_test/import_test.gltf",
                              Scene::ImportOptions::ImportMeshes | Scene::ImportOptions::ImportMaterials
                                  | Scene::ImportOptions::ImportLights | Scene::ImportOptions::ImportCameras);
        auto testSceneNodes = testScene->rootNode()->children();
        auto importLightsCamerasRoot = make_shared<Node>("importLightsCamerasRoot");
        auto importMeshRoot = make_shared<Node>("importMeshRoot");

        for (auto& node : testSceneNodes) {

            // NOTE: maybe figure out a better way to handle node reparenting
            if (node->light() || node->camera()) {
                importLightsCamerasRoot->addChild(node, true);
            }
            else {
                importMeshRoot->addChild(node, true);
            }
        }

        scene->rootNode()->addChild(importLightsCamerasRoot);
        scene->rootNode()->addChild(importMeshRoot);

        scene->debugOptions(Scene::DebugOptions::ShowStatsOverlay);

        _window->center();
        _window->open();

        return scene;
    }
    catch (std::exception& e) {
        log::app::f()("Exception: {}", e.what());
        return nullptr;
    }
}

bool Import::shouldContinue(const Scene& scene) {
    return _window->isOpen();
}

void Import::inputDidUpdate(Runner&       runner,
                            Scene&        scene,
                            InputContext& inputContext,
                            const InputContext::UpdateInfo&) {

    auto& input = static_cast<DesktopInputContext&>(inputContext);

    using Key = DesktopInputContext::Key;

    if (input.keyPressed(Key::Escape)) {
        _window->close();
    }

    if (input.keyPressed(Key::C)) {
        auto*      world = scene.visualWorld();
        const auto current = world->pointOfView().lock();

        for (const auto& node : scene.rootNode()->children(true)) {
            if (node->camera() && node != current) {
                world->pointOfView(node);
                break;
            }
        }
    }
}

} // namespace sandbox::import
