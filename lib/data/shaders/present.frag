#header

uniform highp sampler2D sceneColor;
out vec4 fragColor;

void main() {
    // sampling the sRGB attachment returns linear RGB. the canvas expects encoded bytes.
    vec4 color = texelFetch(sceneColor, ivec2(gl_FragCoord.xy), 0);
    vec3 srgb = mix(1.055 * pow(color.rgb, vec3(1.0 / 2.4)) - 0.055,
                    12.92 * color.rgb, lessThanEqual(color.rgb, vec3(0.0031308)));
    fragColor = vec4(srgb, color.a);
}
