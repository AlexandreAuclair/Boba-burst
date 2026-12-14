#version 460 core

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D uSceneColor;
layout(set = 0, binding = 1) uniform sampler2D uBloomBlur;

layout(push_constant) uniform BloomParams
{
    vec2 texelSize;
    float threshold;
    float intensity;
} params;

void main()
{
    vec3 sceneCol = texture(uSceneColor, inUV).rgb;
    vec3 bloomCol = texture(uBloomBlur, inUV).rgb;
    vec3 finalCol = sceneCol + bloomCol * params.intensity;
    outColor = vec4(finalCol, 1.0);
}