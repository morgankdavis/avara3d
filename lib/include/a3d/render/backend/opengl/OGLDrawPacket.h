//
//  OGLDrawPacket.h
//  avara3d
//
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H
#define AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H

#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "a3d/Math.h"
#include "a3d/render/PassAssembly.h"
#include "a3d/render/backend/opengl/GLTypes.h"
#include "a3d/render/backend/opengl/OGLResourceCache.h"

namespace a3d {

// valid for one submission. the assembly and renderer outlive the borrowed items and GPU resources
struct OGLDrawPacket {

    // [Internal Types]

    struct Item {
        const PassAssembly::Item& source;
        const OGLPipeline&        pipeline;
        const OGLMeshElement&     element;
        const OGLMaterial*        material;
    };

    // Matches the std140 EnvironmentBlock in shaders/include/environment.glsl.
    struct alignas(16) Environment {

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
        std::uint32_t    _pad0_[3];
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

    static_assert(std::is_trivially_copyable_v<Environment>);
    static_assert(std::is_standard_layout_v<Environment>);
    static_assert(offsetof(Environment, fog) == 12112);
    static_assert(offsetof(Environment, viewPosition_world) == 12144);
    static_assert(offsetof(Environment, contrast) == 12156);
    static_assert(offsetof(Environment, surface) == 12160);
    static_assert(offsetof(Environment, atmosphere) == 12192);
    static_assert(sizeof(Environment) == 12272);

    struct BackgroundPass {
        const OGLPipeline&    pipeline;
        const OGLMeshElement& element;
        math::mat3            sampleRotation;
        math::vec4            color;
        OGLTextureBinding     cubemap;
    };

    struct GroundPass {
        const OGLPipeline& pipeline;
        const Ground&      ground;
        const OGLMaterial* material;
    };

    struct LinesPass {
        const OGLPipeline& pipeline;
        math::mat4         model;
        gl::uint_t         vao;
        gl::sizei_t        vertexCount;
    };

    // [Internal Lifecycle Functions]

    OGLDrawPacket()                = default;
    OGLDrawPacket(OGLDrawPacket&&) = default;

    // [Internal Member Variables]

    Environment                                      environment {};

    // both containers preserve material addresses during insertion and packet moves
    std::unordered_map<const Material*, OGLMaterial> materials;
    std::forward_list<OGLMaterial>                   fallbackMaterials;
    std::optional<BackgroundPass>                    backgroundPass;
    std::optional<GroundPass>                        groundPass;
    std::vector<Item>                                items;
    std::optional<LinesPass>                         linesPass;
};

} // namespace a3d

#endif // AVARA3D_RENDER_BACKEND_OPENGL_OGLDRAWPACKET_H
