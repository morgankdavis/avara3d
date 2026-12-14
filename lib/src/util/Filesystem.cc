//
//  Filesystem.cc
//  avara3d
//
//  Created by Morgan Davis on 1/1/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/util/Filesystem.h"

#include <array>
#include <format>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <system_error>

#ifdef A3D_POSIX
    #include <unistd.h>
#endif

#ifdef A3D_LINUX
    #include <linux/limits.h> // PATH_MAX
#endif

#ifdef A3D_MACOS
    #include <CoreGraphics/CoreGraphics.h> // NEEDED?
    #include <mach-o/dyld.h>
    #include <sys/syslimits.h> // PATH_MAX
#endif

#ifdef A3D_WINDOWS
    #include <windows.h> // MAX_PATH
    #define PATH_MAX MAX_PATH
#endif

#include "a3d/CubeImage.h"
#include "a3d/Font.h"
#include "a3d/Image.h"
#include "a3d/mesh/Mesh.h"
#include "a3d/scene/Scene.h"
#include "a3d/log/Log.h"

using namespace std;

namespace a3d::util::fs {
namespace {

    // [Private Search Paths Prototypes]

    const vector<filesystem::path>& ResourceSearchPaths();
    vector<filesystem::path>        ShaderSearchPaths();
    vector<filesystem::path>        SceneSearchPaths();
    vector<filesystem::path>        ModelSearchPaths();
    vector<filesystem::path>        ImageSearchPaths();
    vector<filesystem::path>        FontSearchPaths();
    vector<filesystem::path>        AuxiliarySearchPaths();
    optional<filesystem::path>      SearchInPaths(const filesystem::path&         resourcePath,
                                                  const vector<filesystem::path>& paths);

} // namespace

// [Process]

optional<filesystem::path> ExecutablePath() {

#if defined(A3D_MACOS)
    char     path[PATH_MAX];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0) {
        return filesystem::path(path);
    }
#elif defined(A3D_LINUX)
    char          path[PATH_MAX];
    const ssize_t count = readlink("/proc/self/exe", path, PATH_MAX - 1);
    if (count < 0) {
        return {};
    }
    path[count] = '\0';
    return filesystem::path(path);
#elif defined(A3D_WINDOWS)
    char path[PATH_MAX];
    if (GetModuleFileName(NULL, path, PATH_MAX)) {
        return filesystem::path(path);
    }
#endif
    return {};
}

optional<filesystem::path> ExecutableDirectory() {

    auto execPath = ExecutablePath();
    if (execPath) {
        return execPath->parent_path();
    }

    return nullopt;
}

optional<string> ExecutableName() {

    auto execPath = ExecutablePath();
    if (execPath) {
        return execPath->stem().string();
    }
    return nullopt;
}

optional<filesystem::path> CurrentWorkingDirectory() {

    error_code error;
    auto       path = filesystem::current_path(error);
    if (error) {
        return {};
    }
    return path;
}

// [Images]

unique_ptr<Image> ImageAt(const filesystem::path& resourcePath, bool flipVertical, bool flipHorizontal) {

    auto path = SearchInPaths(resourcePath, ImageSearchPaths());
    if (path) {
        log::t()("Found image at path: {}", path->string());
        return make_unique<Image>(*path, flipVertical, flipHorizontal);
    }

    return nullptr;
}

unique_ptr<CubeImage> CubeImageAt(const filesystem::path& baseFilename) {

    const auto searchPaths = ImageSearchPaths();
    const auto directory = baseFilename.parent_path();
    const auto stem = baseFilename.stem().string();
    const auto extension = baseFilename.extension().string();

    const auto loadFace = [&](string_view face, bool flipVertical, bool flipHorizontal) {
        const auto filename = directory / format("{}_{}{}", stem, face, extension);
        const auto path = SearchInPaths(filename, searchPaths);
        if (!path) {
            throw invalid_argument(format("Missing cubemap face '{}'.", filename.string()));
        }

        log::t()("Found image at path: {}", path->string());
        return Image {*path, flipVertical, flipHorizontal};
    };

    return make_unique<CubeImage>(array<Image, 6> {
        loadFace("x_pos", false, true),
        loadFace("x_neg", false, true),
        loadFace("y_pos", true, false),
        loadFace("y_neg", true, false),
        loadFace("z_pos", false, true),
        loadFace("z_neg", false, true),
    });
}

// [Scenes]

unique_ptr<Scene> SceneAt(const filesystem::path& resourcePath, Scene::ImportOptions options) {

    auto path = SearchInPaths(resourcePath, SceneSearchPaths());
    if (path) {
        log::t()("Found scene at path: {}", path->string());
        return Scene::FromFile(*path, options);
    }

    return nullptr;
}

// [Meshes]

shared_ptr<Mesh> MeshAt(const filesystem::path& resourcePath, Mesh::ImportOptions options) {

    auto path = SearchInPaths(resourcePath, ModelSearchPaths());
    if (path) {
        log::t()("Found mesh at path: {}", path->string());
        return Mesh::FromFile(*path, options);
    }

    return nullptr;
}

// [Text]

optional<string> TextAt(const filesystem::path& resourcePath) {

    auto path = SearchInPaths(resourcePath, ResourceSearchPaths());
    if (!path) {
        return {};
    }

    log::t()("Found text file at path: {}", path->string());

    ifstream file(*path);
    if (!file) {
        return {};
    }

    return string(istreambuf_iterator<char>(file), istreambuf_iterator<char>());
}

// [Fonts]

optional<Font> FontAt(const filesystem::path& resourcePath) {

    const auto path = SearchInPaths(resourcePath, FontSearchPaths());
    if (path) {
        log::t()("Found font at path: {}", path->string());
        return optional<Font> {in_place, *path};
    }

    return nullopt;
}

// [Auxiliary]

optional<filesystem::path> AuxiliaryFileAt(const filesystem::path& resourcePath) {

    auto path = SearchInPaths(resourcePath, AuxiliarySearchPaths());
    if (path) {
        log::t()("Found auxiliary file at path: {}", path->string());
        return path;
    }

    return nullopt;
}

// [Private Search Paths Implementations]

namespace {

    const vector<filesystem::path>& ResourceSearchPaths() {

        static const vector<filesystem::path> paths = [] {
            vector<filesystem::path>   paths;
            optional<filesystem::path> execDir {};
            optional<string>           execName {};

#ifdef A3D_DESKTOP

            execDir = ExecutableDirectory();
            execName = ExecutableName();

            // ! TEMPORARY ! python hack
            #ifdef A3D_PYTHON
            if (auto workingDirectory = CurrentWorkingDirectory()) {
                paths.push_back(*workingDirectory / "lib" / "data");
            }
            #endif

            if (execDir && execName) {

                const auto ancestor = [&](unsigned depth) {
                    auto path = *execDir;
                    while (depth-- > 0) {
                        path = path.parent_path();
                    }
                    return path;
                };

                const auto addAtDepths = [&](const filesystem::path&    relativePath,
                                             initializer_list<unsigned> depths) {
                    for (const auto depth : depths) {
                        paths.push_back(ancestor(depth) / relativePath);
                    }
                };

                // program-local data

                paths.push_back(*execDir / "data");

                addAtDepths(filesystem::path("tests") / "sandbox" / *execName / "data", {4});
                addAtDepths(filesystem::path("tests") / *execName / "data", {3});
                addAtDepths(filesystem::path("demos") / *execName / "data", {3});

                paths.push_back(*execDir);

                // shared test/demo data

                addAtDepths(filesystem::path("tests") / "data", {4, 3, 6});
                addAtDepths(filesystem::path("demos") / "data", {4, 3, 6});

                // shared project data

                addAtDepths("data", {1, 4, 3, 6});

                // engine data -- last so applications can override engine resources

                addAtDepths(filesystem::path("lib") / "data", {2, 3, 4});
            }

#elif A3D_WEB

            // program data takes precedence over engine data

            auto path = "/tests/data";
            paths.push_back(path);

            path = "/demos/data";
            paths.push_back(path);

            path = "/data";
            paths.push_back(path);

#endif

            return paths;
        }();

        return paths;
    }

    vector<filesystem::path> ShaderSearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "shaders");
        }
        return searchPaths;
    }

    vector<filesystem::path> SceneSearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "scenes");
        }
        return searchPaths;
    }

    vector<filesystem::path> ModelSearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "models");
        }
        return searchPaths;
    }

    vector<filesystem::path> ImageSearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "images");
        }
        return searchPaths;
    }

    vector<filesystem::path> FontSearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "fonts");
        }
        return searchPaths;
    }

    vector<filesystem::path> AuxiliarySearchPaths() {
        auto searchPaths = vector<filesystem::path>();
        for (const auto& path : ResourceSearchPaths()) {
            searchPaths.push_back(path / "auxiliary");
        }
        return searchPaths;
    }

    optional<filesystem::path> SearchInPaths(const filesystem::path&         resourcePath,
                                             const vector<filesystem::path>& paths) {

        if (resourcePath.is_absolute()) {

            if (filesystem::is_regular_file(resourcePath)) {
                return resourcePath;
            }

            log::w()("'{}' not found.", resourcePath.string());
            return {};
        }

        for (const auto& searchPath : paths) {

            if (filesystem::is_directory(searchPath)) {

                log::t()("Searching for '{}' in '{}'", resourcePath.string(), searchPath.string());

                auto path = searchPath / resourcePath;
                if (filesystem::is_regular_file(path)) {
                    return path;
                }
            }
        }

        log::w()("'{}' not found.", resourcePath.string());
        return {};
    }

} // namespace

} // namespace a3d::util::fs
