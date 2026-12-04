#version 440
// CRT: slight screen curve, soft horizontal blend, scanlines whose width
// follows brightness, an RGB aperture mask, and a vignette.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 sourceSize; // game frame, in pixels
    vec2 outputSize; // drawn size, in physical pixels
};
layout(binding = 1) uniform sampler2D source;

vec3 texel(vec2 p) // p in source pixels, at texel centres
{
    vec2 uv = clamp(p, vec2(0.5), sourceSize - 0.5) / sourceSize;
    vec3 c = texture(source, uv).rgb;
    return c * c; // to linear light (gamma 2.0)
}

float beam(float d, vec3 c) // weight of a scanline at distance d (in lines)
{
    float luma = dot(c, vec3(0.299, 0.587, 0.114));
    float width = mix(0.28, 0.42, sqrt(luma)); // bright lines bloom wider
    return exp(-(d * d) / (2.0 * width * width));
}

void main()
{
    // Curvature
    vec2 uv = qt_TexCoord0 * 2.0 - 1.0;
    uv *= 1.0 + (uv.yx * uv.yx) * vec2(0.035, 0.045);
    if (abs(uv.x) > 1.0 || abs(uv.y) > 1.0) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0) * qt_Opacity;
        return;
    }
    uv = uv * 0.5 + 0.5;

    float scale = outputSize.y / max(sourceSize.y, 1.0);
    float strength = clamp((scale - 1.5) / 1.5, 0.0, 1.0);

    vec2 p = uv * sourceSize;
    vec2 base = floor(p - 0.5) + 0.5;
    vec2 f = p - base;
    float fx = smoothstep(0.15, 0.85, f.x); // mostly sharp, slightly soft

    vec3 top = mix(texel(base), texel(base + vec2(1.0, 0.0)), fx);
    vec3 bottom = mix(texel(base + vec2(0.0, 1.0)), texel(base + vec2(1.0, 1.0)), fx);
    vec3 lines = top * beam(f.y, top) + bottom * beam(1.0 - f.y, bottom);
    vec3 flat_ = mix(top, bottom, f.y);
    vec3 color = mix(flat_, lines * 1.55, strength);

    // Aperture grille: every third physical column favours one of R, G, B.
    int column = int(mod(gl_FragCoord.x, 3.0));
    vec3 mask = column == 0 ? vec3(1.0, 0.78, 0.78) : column == 1 ? vec3(0.78, 1.0, 0.78) : vec3(0.78, 0.78, 1.0);
    color *= mix(vec3(1.0), mask * 1.18, strength * 0.8);

    // Vignette
    vec2 v = uv * (1.0 - uv.yx);
    color *= clamp(pow(v.x * v.y * 18.0, 0.18), 0.0, 1.0);

    fragColor = vec4(sqrt(max(color, 0.0)), 1.0) * qt_Opacity;
}
