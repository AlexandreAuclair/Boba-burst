#version 460 core

layout(push_constant) uniform Matrices
{
    mat4 worldViewProjMatrix;
    mat4 worldMatrix;
} matrices;

layout(location = 0) in vec3 inPosition;

void main()
{
    gl_Position = matrices.worldViewProjMatrix * vec4(inPosition, 1.0);
}