//
//  PassAssembler.h
//  avara3d
//
//  Created by Morgan Davis on 12/28/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_PASSASSEMBLER_H
#define AVARA3D_RENDER_PASSASSEMBLER_H

namespace a3d {

struct PassAssembly;
struct SceneGlob;

class PassAssembler {

public:
    // [Internal Static Member Functions]

    // moves the mesh owners, background, ground, environment and lines into the assembly
    static PassAssembly Assemble(SceneGlob& sceneGlob);
};

} // namespace a3d

#endif // AVARA3D_RENDER_PASSASSEMBLER_H
