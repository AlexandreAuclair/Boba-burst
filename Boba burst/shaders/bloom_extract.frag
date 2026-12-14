#version 460 core

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outBright;

layout(set = 0, binding = 0) uniform sampler2D uSceneColor;

layout(push_constant) uniform BloomParams
{
    vec2 texelSize;
    float threshold;
    float intensity;
} params;

void main()
{
    vec3 col = texture(uSceneColor, inUV).rgb;
    float brightness = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float softKnee = max(brightness - params.threshold, 0.0);
    vec3 bright = (brightness > 0.0001) ? col * (softKnee / max(brightness, 0.0001)) : vec3(0.0);
    outBright = vec4(bright, 1.0);
}