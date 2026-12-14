// PAUSE_MENU_GEOMETRY_H => Calculer les demi-dimensions du menu pause

#pragma once

#include <cstdint>

// Paramètres de transformation d'un rectangle UI en NDC.
// Transmis au Vertex Shader via les Push Constants
struct UIPushConstants
{
    // Membres pour mise à l'échelle du sommet
    float halfWidth = 0.0f;
    float halfHeight = 0.0f;

    // Membres pour translation des sommets
    float translateX = 0.0f;
    float translateY = 0.0f;

    // Portion de la texture à dessiner (va servir surtout pour le UIText)
    float uMin = 0.0f;
    float vMin = 0.0f;

    float uMax = 1.0f;
    float vMax = 1.0f;

    // Channels de couleur & opacité (blanc par défaut)
    float rouge = 1.0f;
    float vert = 1.0f;
    float bleu = 1.0f;
    float alpha = 1.0f;
};

// Calcule les dimensions du PNG à afficher sans déformation.
inline UIPushConstants CalculateTextureSize(
    uint32_t textureWidth,
    uint32_t textureHeight,
    uint32_t framebufferWidth,
    uint32_t framebufferHeight)
{
    // Éviter toute division par zéro.
    if (textureWidth == 0 || textureHeight == 0 ||
        framebufferWidth == 0 || framebufferHeight == 0)
    {
        return {};
    }

    // Le menu occupe 50 % de la hauteur du framebuffer.
    constexpr float halfHeight = 0.5f;

    // Rapport largeur / hauteur de la texture.
    const float textureRatio =
        static_cast<float>(textureWidth) /
        static_cast<float>(textureHeight);

    // Compensation du rapport d'aspect du framebuffer.
    const float framebufferRatio =
        static_cast<float>(framebufferHeight) /
        static_cast<float>(framebufferWidth);

    const float halfWidth =
        halfHeight * textureRatio * framebufferRatio;

    // J'AI FAIT UNE MODIFICATION A LA MAIN POUR TESTER LE TRANSLATE DE L'UI (DOIT ËTRE EN HAUT A GAUCHE DE L ECRAN)
    return { halfWidth, halfHeight, -0.5f, -0.5f };
}


