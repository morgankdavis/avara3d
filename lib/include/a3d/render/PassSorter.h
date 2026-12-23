//
//  PassSorter.h
//  avara3d
//
//  Created by Morgan Davis on 1/4/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_PASSSORTER_H
#define AVARA3D_RENDER_PASSSORTER_H

#include <cstdint>

#include "a3d/render/PassAssembly.h"

namespace a3d {

class PassSorter {

public:
    // [Internal Static Member Functions]

    static uint64_t MakeBatchKey(const PassAssembly::Item& item);
    static void     SortItems(PassAssembly& assembly);
};

} // namespace a3d

#endif // AVARA3D_RENDER_PASSSORTER_H
