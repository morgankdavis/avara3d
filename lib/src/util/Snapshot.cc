//
//  Snapshot.cc
//  avara3d
//
//  Created by Morgan Davis on 1/1/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/util/Snapshot.h"

#include <filesystem>
#include <format>

#include "a3d/Image.h"
#include "a3d/render/context/RenderContext.h"
#include "a3d/log/Log.h"
#include "a3d/util/Filesystem.h"
#include "a3d/util/String.h"

namespace a3d::util::snapshot {

void SaveSnapshot(RenderContext& context) {

    const auto execDir = fs::ExecutableDirectory();
    if (!execDir) {
        log::e()("Failed to save snapshot. Couldn't locate executable directory.");
        return;
    }

    const auto image = context.snapshot();
    if (!image) {
        log::e()("Failed to save snapshot. No renderer is available.");
        return;
    }

    const auto path = *execDir / std::format("Snapshot_{}.png", string::Timestamp());
    log::i()("Saving snapshot to '{}'", path.string());
    if (!image->writePNG(path)) {
        log::e()("Failed to write snapshot to '{}'.", path.string());
    }
}

} // namespace a3d::util::snapshot
