#version 440
// Scanlines: darkens the gap between the game's lines, like a CRT's beam.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 sourceSize; // game frame, in pixels
    vec2 outputSize; // drawn size, in physical pixels
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    vec2 uv = qt_TexCoord0;
    vec3 color = texture(source, uv).rgb;

    // Below ~2x there's no room for a dark gap; fade the effect out.
    float scale = outputSize.y / max(sourceSize.y, 1.0);
    float strength = clamp((scale - 1.5) / 1.5, 0.0, 1.0) * 0.6;

    float y = fract(uv.y * sourceSize.y) - 0.5; // -0.5..0.5 within one game line
    float beam = exp(-y * y * 10.0);           // bright centre, dark edges
    float shade = mix(1.0, beam, strength);
    color *= shade * (1.0 + strength * 0.45);  // win back some of the lost brightness

    fragColor = vec4(color, 1.0) * qt_Opacity;
}
