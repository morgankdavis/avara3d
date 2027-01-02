//
//  OGLEnvironmentBuffer.cc
//  avara3d
//
//  Created by Morgan Davis on 12/25/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/render/backend/opengl/OGLEnvironmentBuffer.h"

#include <cstring>
#include <stdexcept>

#include "a3d/render/backend/opengl/gl.h"
#include "a3d/render/backend/opengl/OGLMemoryTracker.h"

namespace a3d {

// [Internal Lifecycle Functions]

OGLEnvironmentBuffer::OGLEnvironmentBuffer(OGLMemoryTracker& memoryTracker):
    _memoryTracker {memoryTracker},
    _id {0} {}

OGLEnvironmentBuffer::~OGLEnvironmentBuffer() {
    if (_id) {
        _memoryTracker.removeAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, _id});
        glDeleteBuffers(1, &_id);
    }
}

// [Internal Member Functions]

void OGLEnvironmentBuffer::initialize() {
    if (_id) {
        return;
    }

    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &maxSize);
    if (maxSize < static_cast<GLint>(sizeof(Block))) {
        throw std::runtime_error("Environment block exceeds GL_MAX_UNIFORM_BLOCK_SIZE.");
    }

    glGenBuffers(1, &_id);
    if (!_id) {
        throw std::runtime_error("Couldn't create environment uniform buffer.");
    }

    glBindBuffer(GL_UNIFORM_BUFFER, _id);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(Block), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, BINDING_POINT, _id);

    _memoryTracker.setAllocation({OGLMemoryTracker::ObjectNamespace::Buffer, _id},
                                 OGLMemoryTracker::Source::A3D, OGLMemoryTracker::Category::UniformBuffer,
                                 sizeof(Block));
}

void OGLEnvironmentBuffer::upload(const Block& block) {
    glBindBuffer(GL_UNIFORM_BUFFER, _id);

#ifdef A3D_GL_WEB
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(block), &block);
#else
    void* dst = glMapBufferRange(GL_UNIFORM_BUFFER, 0, sizeof(block),
                                 GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
    if (!dst) {
        throw std::runtime_error("Couldn't map environment uniform buffer.");
    }

    std::memcpy(dst, &block, sizeof(block));

    if (glUnmapBuffer(GL_UNIFORM_BUFFER) == GL_FALSE) {
        throw std::runtime_error("Environment uniform buffer contents became invalid.");
    }
#endif
    _memoryTracker.recordUpload(sizeof(block));
}

} // namespace a3d
