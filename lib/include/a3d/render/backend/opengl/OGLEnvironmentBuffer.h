//
//  OGLEnvironmentBuffer.h
//  avara3d
//
//  Created by Morgan Davis on 12/25/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLENVIRONMENTBUFFER_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLENVIRONMENTBUFFER_H

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "a3d/Math.h"
#include "a3d/render/backend/opengl/GLTypes.h"

namespace a3d {

class OGLMemoryTracker;

class OGLEnvironmentBuffer {

public:
    // [Internal Constants]

    static constexpr gl::uint_t BINDING_POINT {0};

    // [Internal Types]

    // Matches the std140 EnvironmentBlock in shaders/include/environment.glsl.
    struct alignas(16) Block {

        // [Internal Constants]

        static constexpr std::size_t MAX_AMBIENT_LIGHTS {16};
        static constexpr std::size_t MAX_DIRECTIONAL_LIGHTS {16};
        static constexpr std::size_t MAX_POINT_LIGHTS {128};
        static constexpr std::size_t MAX_SPOT_LIGHTS {64};

        // [Internal Types]

        static_assert(sizeof(math::vec4) == 16);
        static_assert(sizeof(math::vec3) == 12);

        struct AmbientLight {
            math::vec4 color;
        };

        static_assert(sizeof(AmbientLight) == 16);

        struct DirectionalLight {
            math::vec4 color;
            math::vec3 direction_eye;
            float      intensity;
        };

        static_assert(sizeof(DirectionalLight) == 32);

        struct PointLight {
            math::vec4 color;
            math::vec3 position_eye;
            float      intensity;
            float      constantAttenuation;
            float      linearAttenuation;
            float      quadraticAttenuation;
            float      _pad_0_;
        };

        static_assert(sizeof(PointLight) == 48);

        struct SpotLight {
            math::vec4    color;
            math::vec3    position_eye;
            float         intensity;
            math::vec3    direction_eye;
            float         _pad_0_;
            float         innerAngleCos;
            float         outerAngleCos;
            std::uint32_t featheringMode;
            float         constantAttenuation;
            float         linearAttenuation;
            float         quadraticAttenuation;
            float         _pad_1_;
            float         _pad_2_;
        };

        static_assert(sizeof(SpotLight) == 80);

        enum class SurfaceType : std::uint32_t {
            None   = 0,
            Plane  = 1,
            Sphere = 2
        };

        struct Surface {
            SurfaceType type;
            float       planeHeight;
            float       _pad_0_;
            float       _pad_1_;
            math::vec3  sphereCenter;
            float       sphereRadius;
        };

        static_assert(sizeof(Surface) == 32);

        struct Fog {
            math::vec4    color;
            float         startDistance;
            float         endDistance;
            float         transitionExponent;
            std::uint32_t enabled;
        };

        static_assert(sizeof(Fog) == 32);

        struct AtmosphereHaze {
            math::vec4    color;
            float         density;
            std::uint32_t enabled;
            float         _pad_0_;
            float         _pad_1_;
        };

        static_assert(sizeof(AtmosphereHaze) == 32);

        struct AtmosphereLimbGlow {
            math::vec4    color;
            float         intensity;
            std::uint32_t enabled;
            float         _pad_0_;
            float         _pad_1_;
        };

        static_assert(sizeof(AtmosphereLimbGlow) == 32);

        struct Atmosphere {
            float              scaleHeight;
            std::uint32_t      enabled;
            float              _pad_0_;
            float              _pad_1_;
            AtmosphereHaze     haze;
            AtmosphereLimbGlow limbGlow;
        };

        static_assert(sizeof(Atmosphere) == 80);

        // [Internal Member Variables]

        std::uint32_t    defaultLightingEnabled;
        std::uint32_t    fogAffectsGround;
        std::uint32_t    _pad0_[2];
        std::uint32_t    numAmbientLights;
        std::uint32_t    _pad1_[3];
        AmbientLight     ambientLights[MAX_AMBIENT_LIGHTS];
        std::uint32_t    numDirectionalLights;
        std::uint32_t    _pad2_[3];
        DirectionalLight directionalLights[MAX_DIRECTIONAL_LIGHTS];
        std::uint32_t    numPointLights;
        std::uint32_t    _pad3_[3];
        PointLight       pointLights[MAX_POINT_LIGHTS];
        std::uint32_t    numSpotLights;
        std::uint32_t    _pad4_[3];
        SpotLight        spotLights[MAX_SPOT_LIGHTS];
        Fog              fog;
        math::vec3       viewPosition_world; // TODO: move this out to a new ViewBlock
        float            contrast;
        Surface          surface;
        Atmosphere       atmosphere;
    };

    static_assert(std::is_trivially_copyable_v<Block>);
    static_assert(std::is_standard_layout_v<Block>);
    static_assert(offsetof(Block, fogAffectsGround) == 4);
    static_assert(offsetof(Block, fog) == 12112);
    static_assert(offsetof(Block, viewPosition_world) == 12144);
    static_assert(offsetof(Block, contrast) == 12156);
    static_assert(offsetof(Block, surface) == 12160);
    static_assert(offsetof(Block, atmosphere) == 12192);
    static_assert(sizeof(Block) == 12272);

    // [Internal Lifecycle Functions]

    explicit OGLEnvironmentBuffer(OGLMemoryTracker& memoryTracker);

    OGLEnvironmentBuffer(const OGLEnvironmentBuffer&)            = delete;
    OGLEnvironmentBuffer& operator=(const OGLEnvironmentBuffer&) = delete;

    OGLEnvironmentBuffer(OGLEnvironmentBuffer&&)            = delete;
    OGLEnvironmentBuffer& operator=(OGLEnvironmentBuffer&&) = delete;

    ~OGLEnvironmentBuffer();

    // [Internal Member Functions]

    void initialize();
    void upload(const Block& block);

private:
    // [Private Member Variables]

    OGLMemoryTracker& _memoryTracker;
    gl::uint_t        _id;
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLENVIRONMENTBUFFER_H
