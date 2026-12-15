#pragma once

#include <cstdint>
#include <algorithm>
#include "PauseMenuGeometry.h" // UIPushConstants

// Rectangle défini dans l'espace logique de l'UI (représentation indépendante de Vulkan par laquelle on va passer pour les éléments de l'UI)
// (0,0 est le bord suppérieur gauche de l'écran ^^)
// N.B : Résolution logique de l'écran de 1920 x 1080
// x, y => pixel de départ de l'élément
// width, height => taille de l'élément
struct UIRect
{
    float x;           
    float y;
    float width;
    float height;
};


// Région d'une texture définie en coordonnées UV
// uMin, vMin => coordonnée UV min
// uMax, vMax => coordonnée UV max
struct UVRect
{
    float uMin = 0.0f;
    float vMin = 0.0f;
    float uMax = 1.0f;
    float vMax = 1.0f;
};


// Informations nécessaires à l'interaction avec l'UI
struct UIInput
{
    double mouseX{};
    double mouseY{};

    int windowWidth{};
    int windowHeight{};

    bool leftDown{};
    bool leftPressed{};
};

struct UIPoint
{
    float x{};
    float y{};
};


// Dimensions du canva logique de référence
// On place les éléments dans celui-ci pour ce sera adapté aux dimensions réelles de l'écran
enum class CanvaDimensions {
    HEIGHT_CANVA = 1080,
    WIDTH_CANVA = 1920
};

////////////////////////////////////////
////////////////////////////////////////

// Souris GLFW → framebuffer → canvas logique
// Convertit la position de la souris dans la fenêtre en position dans le canvas logique de l'UI
inline UIPoint CalculateCanvasMousePosition(
    const UIInput& input,
    uint32_t framebufferWidth,
    uint32_t framebufferHeight)
{
    // Eviter les divisions par zero.
    if (input.windowWidth <= 0 ||
        input.windowHeight <= 0 ||
        framebufferWidth == 0 ||
        framebufferHeight == 0)
    {
        return {-1.0f, -1.0f};
    }

    constexpr float canvasWidth = 1920.0f;
    constexpr float canvasHeight = 1080.0f;

    // 1. Convertir les coordonnées fenêtre en coordonnées framebuffer
    const float mouseX = static_cast<float>(
        input.mouseX * framebufferWidth / input.windowWidth
    );

    const float mouseY = static_cast<float>(
        input.mouseY * framebufferHeight / input.windowHeight
    );

    // 2. Retrouver le facteur d'échelle du canvas
    const float factor = std::min(
        framebufferWidth / canvasWidth,
        framebufferHeight / canvasHeight
    );

    // 3. Retrouver les marges de centrage
    const float offsetX =
        (framebufferWidth - canvasWidth * factor) / 2.0f;

    const float offsetY =
        (framebufferHeight - canvasHeight * factor) / 2.0f;

    // 4. Annuler la translation et la mise à l'échelle
    return {
        (mouseX - offsetX) / factor,
        (mouseY - offsetY) / factor
    };
}


//Canvas logique → framebuffer → NDC
/// @brief Fais la transformation de l'UI depuis l'espace logique vers l'espace NDC pour le vertex shader
/// @param rect Rectangle dans l'espace logique à transformer dans l'espace NDC pour le vertex shader 
/// @param framebufferWidth largeur framebuffer
/// @param framebufferHeight hauteur framebuffer
/// @return Structure UIPUshConstants qui sera transmise au vertex shader (translateX et translateY sont les coordonnées du centre en NDC pour ensuite adapter le reste des sommets dans le vertex shader)
inline UIPushConstants CalculateUITransform(
    const UIRect& rect, 
    uint32_t framebufferWidth, 
    uint32_t framebufferHeight){

     // ==================================================
    // ETAPE 1 : Vérification des dimensions
    // ==================================================
    if (framebufferWidth == 0 || framebufferHeight == 0 ||
        rect.width <= 0.0f || rect.height <= 0.0f)
    {
        return {};
    }

    const float canvasWidth =
        static_cast<float>(CanvaDimensions::WIDTH_CANVA);

    const float canvasHeight =
        static_cast<float>(CanvaDimensions::HEIGHT_CANVA);

    // ==================================================
    // ETAPE 2 : Calcul du facteur d'échelle uniforme
    // ==================================================
    const float factor = std::min(
        framebufferWidth / canvasWidth,
        framebufferHeight / canvasHeight
    );

    // ==================================================
    // ETAPE 3 : Centrer le canvas dans le framebuffer
    // ==================================================
    const float offsetX =
        (framebufferWidth - canvasWidth * factor) / 2.0f;

    const float offsetY =
        (framebufferHeight - canvasHeight * factor) / 2.0f;

    // ==================================================
    // ETAPE 4 : Canvas logique vers pixels du framebuffer
    // ==================================================

    // Adapter les dimensions du rectangle
    const float width_fb = rect.width * factor;
    const float height_fb = rect.height * factor;

    // Adapter la position du rectangle
    const float x_fb = rect.x * factor + offsetX;
    const float y_fb = rect.y * factor + offsetY;

    // ==================================================
    // ETAPE 5 : Pixels du framebuffer vers NDC
    // ==================================================

    // Calculer le centre du rectangle en pixels
    const float centerX = x_fb + width_fb / 2.0f;
    const float centerY = y_fb + height_fb / 2.0f;

    // Position du centre en NDC
    const float translateX =
        2.0f * centerX / framebufferWidth - 1.0f;

    const float translateY =
        2.0f * centerY / framebufferHeight - 1.0f;

    // Demi-dimensions en NDC
    const float halfWidth = width_fb / framebufferWidth;
    const float halfHeight = height_fb / framebufferHeight;

    // ==================================================
    // ETAPE 6 : Retourner les paramètres pour le shader
    // ==================================================
    return { halfWidth, halfHeight, translateX, translateY };

    } 