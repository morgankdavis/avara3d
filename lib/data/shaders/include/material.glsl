#ifndef A3D_MATERIAL_GLSL
#define A3D_MATERIAL_GLSL

const uint MATERIAL_PROPERTY_CONTENTS_TYPE_NONE = 0u;
const uint MATERIAL_PROPERTY_CONTENTS_TYPE_COLOR = 1u;
const uint MATERIAL_PROPERTY_CONTENTS_TYPE_TEXTURE = 2u;

const uint MATERIAL_PROPERTY_TYPE_AMBIENT = 0u;
const uint MATERIAL_PROPERTY_TYPE_DIFFUSE = 1u;
const uint MATERIAL_PROPERTY_TYPE_SPECULAR = 2u;
const uint MATERIAL_PROPERTY_TYPE_EMISSION = 3u;

// GL ES does not like this
//struct Samplers {
//	sampler2D ambient;
//	sampler2D diffuse;
//	sampler2D specular;
//	sampler2D emission;
//};
uniform sampler2D ambientSampler;
uniform sampler2D diffuseSampler;
uniform sampler2D specularSampler;
uniform sampler2D emissionSampler;

struct Colors {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
    vec4 emission;
};

uniform uint  ambientContentsType;
uniform uint  diffuseContentsType;
uniform uint  specularContentsType;
uniform uint  emissionContentsType;
uniform uint  ambientUVChannel;
uniform uint  diffuseUVChannel;
uniform uint  specularUVChannel;
uniform uint  emissionUVChannel;
uniform mat3  ambientUVTransform;
uniform mat3  diffuseUVTransform;
uniform mat3  specularUVTransform;
uniform mat3  emissionUVTransform;
uniform float specularExponent;
uniform bool  locksAmbientWithDiffuse;
uniform Colors colors;

vec2 TransformUV(vec2 uv, mat3 transform) {
    return (transform * vec3(uv, 1.0)).xy;
}

vec4 GetBaseColor(uint propertyType, uint propertyContentsType, vec2 texCoord[2]) {

    switch (propertyType) {

        case MATERIAL_PROPERTY_TYPE_AMBIENT:
            switch (propertyContentsType) {
                case MATERIAL_PROPERTY_CONTENTS_TYPE_COLOR:
                    return colors.ambient;
                case MATERIAL_PROPERTY_CONTENTS_TYPE_TEXTURE:
                    return texture(ambientSampler, TransformUV(texCoord[ambientUVChannel], ambientUVTransform));
                default :
                    return vec4(0.0, 0.0, 0.0, 1.0);
            }

        case MATERIAL_PROPERTY_TYPE_DIFFUSE:
            switch (propertyContentsType) {
                case MATERIAL_PROPERTY_CONTENTS_TYPE_COLOR:
                    return colors.diffuse;
                case MATERIAL_PROPERTY_CONTENTS_TYPE_TEXTURE:
                    return texture(diffuseSampler, TransformUV(texCoord[diffuseUVChannel], diffuseUVTransform))
                        * colors.diffuse;
                default :
                    return vec4(0.0, 0.0, 0.0, 1.0);
            }

        case MATERIAL_PROPERTY_TYPE_SPECULAR:
            switch (propertyContentsType) {
                case MATERIAL_PROPERTY_CONTENTS_TYPE_COLOR:
                    return vec4(colors.specular.rgb, 1.0);
                case MATERIAL_PROPERTY_CONTENTS_TYPE_TEXTURE:
                    return texture(specularSampler, TransformUV(texCoord[specularUVChannel], specularUVTransform))
                        * vec4(colors.specular.rgb, 1.0);
                default :
                    return vec4(0.0, 0.0, 0.0, 1.0);
            }

        case MATERIAL_PROPERTY_TYPE_EMISSION:
            switch (propertyContentsType) {
                case MATERIAL_PROPERTY_CONTENTS_TYPE_COLOR:
                    return colors.emission;
                case MATERIAL_PROPERTY_CONTENTS_TYPE_TEXTURE:
                    return texture(emissionSampler, TransformUV(texCoord[emissionUVChannel], emissionUVTransform));
                default :
                    return vec4(0.0, 0.0, 0.0, 1.0);
            }
    }

    return vec4(0.0, 0.0, 0.0, 1.0);
}

vec4 ApplyDefaultLighting(vec2 texCoord[2]) {

    if (emissionContentsType != MATERIAL_PROPERTY_CONTENTS_TYPE_NONE) {
        return GetBaseColor(MATERIAL_PROPERTY_TYPE_EMISSION, emissionContentsType, texCoord);
    }
    else if (diffuseContentsType != MATERIAL_PROPERTY_CONTENTS_TYPE_NONE) {
        return GetBaseColor(MATERIAL_PROPERTY_TYPE_DIFFUSE, diffuseContentsType, texCoord);
    }
    else if (ambientContentsType != MATERIAL_PROPERTY_CONTENTS_TYPE_NONE) {
        return GetBaseColor(MATERIAL_PROPERTY_TYPE_AMBIENT, ambientContentsType, texCoord);
    }

    return vec4(1.0);
}

#endif // A3D_MATERIAL_GLSL
