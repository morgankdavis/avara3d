#ifndef A3D_CONTRAST_GLSL
#define A3D_CONTRAST_GLSL

#include "environment.glsl"

// linear luminance thresholds for the transition out of the shadows
const float CONTRAST_START = 0.04;
const float CONTRAST_FULL = 0.11;

vec3 ApplyContrast(vec3 rgb) {

    if (Environment.contrast == 0.0) {
        return rgb;
    }

    float luminance = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    float y = clamp(luminance, 0.0, 1.0);
    float weight = smoothstep(CONTRAST_START, CONTRAST_FULL, y) * (1.0 - y);

    return rgb * (1.0 + Environment.contrast * weight);
}

#endif // A3D_CONTRAST_GLSL
