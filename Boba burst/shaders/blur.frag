#version 460 core

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D uInputTex;

layout(push_constant) uniform BlurParams
{
    vec2 direction; // (1.0/width, 0.0) en horizontal, (0.0, 1.0/height) en vertical
    float padding0;
    float padding1;
} blur;

void main()
{
    // Noyau gaussien 9 taps symétrique
    const float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

    vec3 result = texture(uInputTex, inUV).rgb * weights[0];
    for (int i = 1; i < 5; i++)
    {
        vec2 offset = blur.direction * float(i) * 1.5;
        result += texture(uInputTex, clamp(inUV + offset, 0.0, 1.0)).rgb * weights[i];
        result += texture(uInputTex, clamp(inUV - offset, 0.0, 1.0)).rgb * weights[i];
    }

    outColor = vec4(result, 1.0);
}