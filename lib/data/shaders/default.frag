#header

#include "atmosphere.glsl"
#include "contrast.glsl"
#include "environment.glsl"
#include "fog.glsl"
#include "lighting.glsl"
#include "material.glsl"

// matches Material::AlphaMode.
const uint ALPHA_MODE_MASK = 1u;
const uint ALPHA_MODE_BLEND = 2u;

in vec3 frag_vertPos_world;
in vec3 frag_vertPos_eye;
in vec3 frag_vertNorm_eye;
in vec2 frag_texCoord[2];

uniform vec4  tint;
uniform uint  alphaMode;
uniform float alphaCutoff;

out vec4 fragColor;

float SurfaceAlpha(float alpha) {
    if (alphaMode == ALPHA_MODE_MASK && alpha < alphaCutoff) {
        discard;
    }
    return alphaMode == ALPHA_MODE_BLEND ? alpha : 1.0;
}

void main() {

    // ApplyDefaultLighting selects emission first, then diffuse, then ambient.
    if (Environment.defaultLightingEnabled > 0u || emissionContentsType != MATERIAL_PROPERTY_CONTENTS_TYPE_NONE) {
        fragColor = ApplyDefaultLighting(frag_texCoord);
        fragColor.a = SurfaceAlpha(fragColor.a);
    }
    else {
        vec4 Ka = GetBaseColor(MATERIAL_PROPERTY_TYPE_AMBIENT, ambientContentsType, frag_texCoord);
        vec4 Kd = GetBaseColor(MATERIAL_PROPERTY_TYPE_DIFFUSE, diffuseContentsType, frag_texCoord);
        vec4 Ks = GetBaseColor(MATERIAL_PROPERTY_TYPE_SPECULAR, specularContentsType, frag_texCoord);

        bool hasDiffuse = diffuseContentsType != MATERIAL_PROPERTY_CONTENTS_TYPE_NONE;
        fragColor.a = SurfaceAlpha(hasDiffuse ? Kd.a : Ka.a);

        if (locksAmbientWithDiffuse && hasDiffuse) {
            Ka = Kd;
        }

        vec3 surfaceNormalEye = normalize(frag_vertNorm_eye);
        // reverse normals on back faces of double-sided materials
        if (!gl_FrontFacing) {
            surfaceNormalEye = -surfaceNormalEye;
        }

        fragColor.rgb = CalcAmbientLighting(Ka.rgb);
        fragColor.rgb += CalcDirectionalLighting(Kd.rgb, Ks.rgb, frag_vertPos_eye, surfaceNormalEye,
            specularExponent);
        fragColor.rgb += CalcPointLighting(Kd.rgb, Ks.rgb, frag_vertPos_eye, surfaceNormalEye,
            specularExponent);
        fragColor.rgb += CalcSpotLighting(Kd.rgb, Ks.rgb, frag_vertPos_eye, surfaceNormalEye,
            specularExponent);
    }

    // per-draw tint

    fragColor.rgb = mix(fragColor.rgb, tint.rgb, clamp(tint.a, 0.0, 1.0));

    // fog

    fragColor = ApplyFog(fragColor, length(frag_vertPos_eye));

    // atmosphere

    fragColor.rgb = ApplyAtmosphereHaze(fragColor.rgb, frag_vertPos_world);

    // contrast

    fragColor.rgb = ApplyContrast(fragColor.rgb);
}
