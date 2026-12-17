// ======================================================
// Glyph
// ======================================================
// Représentation graphique d'un symbole qui va être affiché dans l'UI

#pragma once

#include <cstdint>

// Informations nécessaires au dessin d'un caractère (On va récupérer le tout dans le fichier FNT)
struct Glyph
{
    uint32_t id{};

    // Position dans l'atlas (pixels)
    int x{};
    int y{};

    // Dimensions dans l'atlas (pixels)
    int width{};
    int height{};

    // Décalage par rapport au curseur d'écriture (info dans fichier FNT visiblement => tous les caractères n'ont pas les mêmes)
    int xOffset{};
    int yOffset{};

    // Déplacement horizontal après le caractère => déplacement pour prochain caractère
    int xAdvance{};
};