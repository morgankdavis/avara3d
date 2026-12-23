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
struct ScenePacket;

class PassAssembler {

public:
    // [Internal Static Member Functions]

    // moves the background, ground, environment and debug lines into the assembly
    static PassAssembly Assemble(ScenePacket& scenePacket);
};

} // namespace a3d

#endif // AVARA3D_RENDER_PASSASSEMBLER_H
