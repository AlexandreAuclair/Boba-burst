#version 460 core

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D gAlbedo;
layout(set = 0, binding = 1) uniform sampler2D gNormal;
layout(set = 0, binding = 2) uniform sampler2D gPosition;
layout(set = 0, binding = 4) uniform sampler2DShadow shadowMap;

layout(set = 0, binding = 3, std140) uniform LightData
{
    vec4 direction;       // xyz : direction de la lumière (vers la scène)
    vec4 color;           // rgb : couleur de la lumière
    vec4 cameraPosition;  // xyz : position de la caméra en espace monde
    mat4 lightSpaceMatrix;
} light;

/*float CalculateShadow(vec3 worldPos, vec3 normal, vec3 lightDir)
{
   vec4 lightSpacePos =
        light.lightSpaceMatrix * vec4(worldPos, 1.0);

    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;

    // Convert Vulkan depth coordinates.
    vec2 shadowUV = projCoords.xy * 0.5 + 0.5;

    float currentDepth = projCoords.z;

    if (shadowUV.x < 0.0 || shadowUV.x > 1.0 ||
        shadowUV.y < 0.0 || shadowUV.y > 1.0 ||
        currentDepth < 0.0 || currentDepth > 1.0)
    {
        return 0.0;
    }

    float bias = max(
        0.0005 * (1.0 - dot(normal, lightDir)),
        0.00005);

    return 1.0 - texture(
        shadowMap,
        vec3(shadowUV, currentDepth - bias));
}*/

const vec2 poissonDisk[16] = vec2[](
    vec2(-0.94201624, -0.39906216),
    vec2( 0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870),
    vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432),
    vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543,  0.27676845),
    vec2( 0.97484398,  0.75648379),
    vec2( 0.44323325, -0.97511554),
    vec2( 0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023),
    vec2( 0.79197514,  0.19090188),
    vec2(-0.24188840,  0.99706507),
    vec2(-0.81409955,  0.91437590),
    vec2( 0.19984126,  0.78641367),
    vec2( 0.14383161, -0.14100790)
);

float CalculateShadow(vec3 worldPos, vec3 normal, vec3 lightDir)
{
    vec4 lightSpacePos =
        light.lightSpaceMatrix * vec4(worldPos, 1.0);

    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;

    vec2 shadowUV = projCoords.xy * 0.5 + 0.5;

    float currentDepth = projCoords.z;

    if (shadowUV.x < 0.0 || shadowUV.x > 1.0 ||
        shadowUV.y < 0.0 || shadowUV.y > 1.0 ||
        currentDepth < 0.0 || currentDepth > 1.0)
        return 0.0;

    float bias = max(
        0.0005 * (1.0 - dot(normal, lightDir)),
        0.00005
    );

    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));

    float shadow = 0.0;

    float filterRadius = 2.0;

    for (int i = 0; i < 16; ++i)
    {
        float visibility = texture(
            shadowMap,
            vec3(
                shadowUV + poissonDisk[i] * texelSize * filterRadius,
                currentDepth - bias
            )
        );

        shadow += 1.0 - visibility;
    }

    return shadow / 16.0;
}

void main()
{
    vec4 albedoSample = texture(gAlbedo, inUV);
    vec3 terrainColor = albedoSample.rgb;

    // Si aucun pixel géométrique n'a été écrit (alpha == 0), on laisse transparent ou fond
    if (albedoSample.a <= 0.0001)
    {
        discard;
    }

    vec3 worldPos = texture(gPosition, inUV).rgb;
    vec3 N = normalize(texture(gNormal, inUV).rgb * 2.0 - 1.0);
    vec3 L = normalize(-light.direction.xyz);
    vec3 V = normalize(light.cameraPosition.xyz - worldPos);
    vec3 H = normalize(L + V);

    float NdotL = max(dot(N, L), 0.0);

    float shadow = CalculateShadow(worldPos, N, L);

    // Etape 1 : ambiant
    float ambiant = 0.20;

    // Etape 2 : diffus
    float diffus = NdotL;

    // Etape 3 : Spéculaire
    float sp = 10.0;
    float specular = 0.0;

    if (NdotL > 0.0)
    {
        specular = pow(max(dot(H, N), 0.0), sp);
    }

    // Etape 4 : Couleur finale
    vec3 ambiantTerm = ambiant * terrainColor * light.color.rgb;
    vec3 diffusTerm = (1.0 - shadow) * diffus * terrainColor * light.color.rgb;
    vec3 specularTerm = (1.0 - shadow) * specular * light.color.rgb;

    vec3 finalColor = ambiantTerm + diffusTerm + specularTerm;
    outColor = vec4(finalColor, 1.0);
}