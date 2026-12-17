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


