#version 460 core

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D gAlbedo;
layout(set = 0, binding = 1) uniform sampler2D gNormal;
layout(set = 0, binding = 2) uniform sampler2D gPosition;

layout(set = 0, binding = 3, std140) uniform LightData
{
    vec4 direction;       // xyz : direction de la lumière (vers la scène)
    vec4 color;           // rgb : couleur de la lumière
    vec4 cameraPosition;  // xyz : position de la caméra en espace monde
} light;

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
    vec3 diffusTerm = diffus * terrainColor * light.color.rgb;
    vec3 specularTerm = specular * light.color.rgb;

    vec3 finalColor = ambiantTerm + diffusTerm + specularTerm;
    outColor = vec4(finalColor, 1.0);
}