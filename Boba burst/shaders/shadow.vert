#version 450

layout(location = 0) in vec3 inPosition;

layout(push_constant) uniform ShadowMatrices
{
    mat4 lightSpaceMatrix;
    mat4 worldMatrix;
} pushData;

void main()
{
    gl_Position =
        pushData.lightSpaceMatrix *
        // pushData.worldMatrix *
        vec4(inPosition, 1.0);
}