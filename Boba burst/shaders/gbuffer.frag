#version 460 core

layout(location = 0) in vec3 normalInterpolated;
layout(location = 1) in vec3 worldPosition;
layout(location = 2) in vec2 UVInterpolated;

// 3 sorties correspondant aux 3 Color Attachments du G-Buffer
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outPosition;

// Dans votre code actuel, la texture est au binding 1 du set 0
layout(set = 0, binding = 1) uniform sampler2D terrainTexture;

void main()
{

    vec2 uv = vec2(UVInterpolated.x, 1.0 - UVInterpolated.y);
    vec4 texSample = texture(terrainTexture, uv);

    if (texSample.a <= 0.0001)
    {
        discard;
    }

    outAlbedo = texSample;
    outNormal = vec4(normalize(normalInterpolated) * 0.5 + 0.5, 1.0);
    outPosition = vec4(worldPosition, 1.0);
}