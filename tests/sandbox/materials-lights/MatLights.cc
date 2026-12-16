//
//  MatLights.cc
//  materials-lights
//
//  Created by Morgan Davis on 7/11/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "MatLights.h"

#include <functional>
#include <variant>

#include "a3d/a3d.h"

using namespace a3d;
using namespace a3d::math;
using namespace std;

namespace sandbox::matlights {

namespace {

    // [Private Non-Member Prototypes]

    void UpdateAllSamplers(Scene& scene, const std::function<void(Sampler&)>& update);
    void SetAllFilterModes(Sampler::FilterMode mode, Scene& scene);
    void SetAllMaxAnisotropy(float anisotropy, Scene& scene);

    // [Private Constants]

    const log::Level                  APP_LOG_LEVEL {log::Level::Debug};
    const uvec2                       WINDOW_SIZE {1280, 768};
    const bool                        FULLSCREEN {false};
    const bool                        ENABLE_HIGH_DPI {true};
    const RenderContext::Antialiasing ANTIALIASING {RenderContext::Antialiasing::Msaa4X};
    const bool                        ENABLE_VSYNC {false};
    const bool                        CAPTURE_CURSOR {false};
    const bool                        ORTHO_CAMERA {false};

    const float BACKGROUND_ROTATION_SPEED {radians(1.0)};
    const vec3  BACKGROUND_ROTATION_AXIS {0.258819f, 0.965926f, 0.0f};

} // namespace

// [Public Lifecycle Functions]

MatLights::MatLights(int argc, char* argv[]):
    Application(argc, argv, APP_LOG_LEVEL),
    _pointLightNode {},
    _pointLightOrbitRadius {0.0f} {}

MatLights::~MatLights() = default;

// [Application Protected Member Functions]

unique_ptr<Scene> MatLights::init() {
    try {
        _window = make_unique<Window>(WINDOW_SIZE, FULLSCREEN, ENABLE_HIGH_DPI, ANTIALIASING);
        _window->vSyncEnabled(ENABLE_VSYNC);
        _window->cursorCaptured(CAPTURE_CURSOR);

        auto visualWorld = make_unique<VisualWorld>(*_window);
        visualWorld->fog(Fog {
            .color = Color::LightGray(),
            .startDistance = 500.0f,
            .endDistance = 5000.0f,
            .transitionExponent = 1.0f,
        });
        //visualWorld->usesDefaultLighting(true);
        visualWorld->background(VisualWorld::Skybox {
            .image = util::fs::CubeImageAt("nebula1_blue.png"),
        });

        auto scene = util::fs::SceneAt("cat_island/cat_island.gltf", Scene::ImportOptions::ImportMeshes
                                                                         | Scene::ImportOptions::ImportMaterials
                                                                         | Scene::ImportOptions::ImportCameras);

        scene->visualWorld(std::move(visualWorld));
        scene->inputContext(std::move(Window::InputContext()));
        scene->debugOptions(Scene::DebugOptions::ShowStatsOverlay);

        auto ambientLight = make_shared<AmbientLight>(Color(0.05f));
        ambientLight->name("ambient");
        auto ambientLightNode = Node::LightNode(ambientLight);
        scene->rootNode()->addChild(ambientLightNode);

        auto pointLight = make_shared<PointLight>(Color::White());
        pointLight->name("point");
        pointLight->attenuation(Attenuation {.quadratic = 0.002f});
        auto pointLightNode = Node::LightNode(pointLight);
        auto material = Material::EmissionMaterial(Color::White());
        material.name("LIGHT material");
        auto geometry = Sphere::Mesh(1.5, 4, material);
        pointLightNode->mesh(geometry);
        scene->rootNode()->addChild(pointLightNode);
        _pointLightNode = pointLightNode;

        if (ORTHO_CAMERA) {

            const auto ySize = scene->rootNode()->extent().y;
            auto       orthoCameraNode =
                Node::CameraNode(make_shared<OrthographicCamera>("Ortho camera", 0.01f, 10000.0f, ySize));

            scene->rootNode()->addChild(orthoCameraNode);

            // find the imported camera node, get its world transform, and apply it to our ortho camera
            for (auto& node : scene->rootNode()->children(true)) {
                if (node->camera()) {
                    orthoCameraNode->transform(node->worldTransform());
                    auto pos = orthoCameraNode->position();
                    pos.y = 0;
                    orthoCameraNode->position(pos);
                    scene->visualWorld()->pointOfView(orthoCameraNode);
                    break;
                }
            }
        }

        _pointLightOrbitRadius = math::max(scene->rootNode()->extent()) * 0.46f;

        auto cameraConfig = _cameraController.config();
        cameraConfig.moveSpeed = math::max(scene->extent());
        _cameraController.config(cameraConfig);

        _window->center();
        _window->open();

        return scene;
    }
    catch (std::exception& e) {
        log::app::f()("Exception: {}", e.what());
        return nullptr;
    }
}

bool MatLights::shouldContinue(const Scene& scene) {
    return _window->isOpen();
}

void MatLights::inputDidUpdate(Runner&                         runner,
                               Scene&                          scene,
                               InputContext&                   inputContext,
                               const InputContext::UpdateInfo& info) {

    auto window = dynamic_cast<Window*>(scene.visualWorld()->renderContext());

    // get input

    auto input = static_cast<DesktopInputContext*>(&inputContext);

    auto mouseScrollWheelDelta = input->mouseScrollWheelDelta();

    using Key = DesktopInputContext::Key;

    if (input->keyPressed(Key::Escape)) {
        window->close();
    }

    if (input->keyPressed(Key::T)) {
        log::app::i()("TREE:\n{}", util::string::Tree(*(scene.rootNode())));
    }

    const bool maskLeaves = input->keyPressed(Key::Seven);
    const bool blendLeaves = input->keyPressed(Key::Eight);
    const bool fadeLeaves = input->keyPressed(Key::Nine);

    if (maskLeaves || blendLeaves || fadeLeaves) {
        for (const auto& node : scene.rootNode()->children(true)) {
            const auto& mesh = node->mesh();
            if (!mesh) {
                continue;
            }

            for (auto& material : mesh->materials()) {
                if (material.name() == "leaves") {
                    material.alphaMode(maskLeaves ? Material::AlphaMode::Mask : Material::AlphaMode::Blend);
                    material.diffuseTextureFactor(Color {1.0f, 1.0f, 1.0f, fadeLeaves ? 0.35f : 1.0f});
                }
            }
        }
    }

    using FilterMode = Sampler::FilterMode;
    const bool nearestPressed = input->keyPressed(Key::One);
    const bool linearPressed = input->keyPressed(Key::Two);
    const bool nearestMipmapNearestPressed = input->keyPressed(Key::Three);
    const bool nearestMipmapLinearPressed = input->keyPressed(Key::Four);
    const bool linearMipmapNearestPressed = input->keyPressed(Key::Five);
    const bool linearMipmapLinearPressed = input->keyPressed(Key::Six);

    if (nearestPressed) {
        SetAllFilterModes(FilterMode::Nearest, scene);
    }
    else if (linearPressed) {
        SetAllFilterModes(FilterMode::Linear, scene);
    }
    else if (nearestMipmapNearestPressed) {
        SetAllFilterModes(FilterMode::NearestMipmapNearest, scene);
    }
    else if (nearestMipmapLinearPressed) {
        SetAllFilterModes(FilterMode::NearestMipmapLinear, scene);
    }
    else if (linearMipmapNearestPressed) {
        SetAllFilterModes(FilterMode::LinearMipmapNearest, scene);
    }
    else if (linearMipmapLinearPressed) {
        SetAllFilterModes(FilterMode::LinearMipmapLinear, scene);
    }

    const bool minAnisotropyPressed = input->keyPressed(Key::LeftBracket);
    const bool maxAnisotropyPressed = input->keyPressed(Key::RightBracket);

    if (minAnisotropyPressed) {
        SetAllMaxAnisotropy(1, scene);
    }
    else if (maxAnisotropyPressed) {
        SetAllMaxAnisotropy(16, scene);
    }

    using DebugOptions = Scene::DebugOptions;

    if (input->keyPressed(Key::F)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowMeshWireframes)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowMeshWireframes));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowMeshWireframes));
        }
    }

    if (input->keyPressed(Key::B)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowMeshBounds)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowMeshBounds));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowMeshBounds));
        }
    }

    if (input->keyPressed(Key::I)) {
        if (util::bitmask::contains(scene.debugOptions(), DebugOptions::ShowStatsOverlay)) {
            scene.debugOptions(util::bitmask::remove(scene.debugOptions(), DebugOptions::ShowStatsOverlay));
        }
        else {
            scene.debugOptions(util::bitmask::add(scene.debugOptions(), DebugOptions::ShowStatsOverlay));
        }
    }

    if (input->keyPressed(Key::V)) {
        window->vSyncEnabled(!(window->vSyncEnabled()));
    }

    if (input->keyPressed(Key::Backslash)) {
        util::snapshot::SaveSnapshot(*window);
    }

    if (input->keyPressed(Key::Slash)) {
        window->cursorCaptured(!(window->cursorCaptured()));
    }

    if (auto pov = scene.visualWorld()->pointOfView().lock(); pov && _window->cursorCaptured()) {

        if (mouseScrollWheelDelta.y) {

            static const float FOV_SPEED = 2.5; // degrees/roll

            auto camera = dynamic_pointer_cast<PerspectiveCamera>(pov->camera());
            auto fov = camera->yFov();
            fov += mouseScrollWheelDelta.y * -radians(FOV_SPEED);
            camera->yFov(fov);
        }

        _cameraController.update(*pov, *input, info.deltaTime);
    }
}

void MatLights::sceneWillStep(Runner& runner, Scene& scene, const Scene::StepInfo& info) {

    if (auto pointLight = _pointLightNode.lock()) {
        const vec3  center {0.0f, 30.0f, 0.0f};
        const float angle = radians(30.0f) * static_cast<float>(info.endTime);
        const float x = math::sin(angle) * _pointLightOrbitRadius;
        const float y = math::cos(angle) * _pointLightOrbitRadius;
        pointLight->position(center + vec3 {x, y, -x});
    }
}

void MatLights::frameDidBegin(Runner&, Scene&, VisualWorld& visualWorld, const VisualWorld::RenderInfo& info) {

    const float delta = static_cast<float>(info.updateDeltaTime);

    static float angle = 0;
    angle += delta * BACKGROUND_ROTATION_SPEED;

    if (const auto& background = visualWorld.background()) {
        if (const auto* current = std::get_if<VisualWorld::Skybox>(&*background)) {
            auto skybox = *current;
            skybox.orientation = quaternion(BACKGROUND_ROTATION_AXIS, angle);
            visualWorld.background(skybox);
        }
    }
}

namespace {

    // [Private Non-Member Functions]

    void UpdateAllSamplers(Scene& scene, const std::function<void(Sampler&)>& update) {
        using Type = Material::PropertyType;

        for (const auto& node : scene.rootNode()->children(true)) {
            const auto& mesh = node->mesh();
            if (!mesh) {
                continue;
            }

            for (auto& material : mesh->materials()) {
                for (const auto& [property, type] : material.properties()) {
                    const auto* binding = std::get_if<TextureBinding>(property);
                    if (!binding) {
                        continue;
                    }

                    auto updated = *binding;
                    update(updated.sampler());

                    switch (type) {
                        case Type::Ambient:
                            material.ambient(updated);
                            break;
                        case Type::Diffuse:
                            material.diffuse(updated);
                            break;
                        case Type::Specular:
                            material.specular(updated);
                            break;
                        case Type::Emission:
                            material.emission(updated);
                            break;
                    }
                }
            }
        }
    }

    void SetAllFilterModes(Sampler::FilterMode mode, Scene& scene) {
        using Mode = Sampler::FilterMode;

        log::app::i()("SetAllFilterModes: {}", static_cast<unsigned>(mode));

        const bool nearest =
            mode == Mode::Nearest || mode == Mode::NearestMipmapNearest || mode == Mode::NearestMipmapLinear;

        UpdateAllSamplers(scene, [mode, nearest](Sampler& sampler) {
            sampler.minificationFilter(mode);
            sampler.magnificationFilter(nearest ? Mode::Nearest : Mode::Linear);
        });
    }

    void SetAllMaxAnisotropy(float anisotropy, Scene& scene) {
        log::app::i()("SetAllMaxAnisotropy: {}", anisotropy);

        UpdateAllSamplers(scene, [anisotropy](Sampler& sampler) {
            sampler.maxAnisotropy(anisotropy);
        });
    }

} // namespace

} // namespace sandbox::matlights
