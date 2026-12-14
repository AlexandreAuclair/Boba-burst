// ======================================================
// UI_Font
// ======================================================
// Va représenter une font avec ses caractéristiques et qui sera stockée sous la forme d'une unordered map

#pragma once

#include "Glyph.h"

#include <string>
#include <unordered_map>

class UIFont
{
private:

    // Identifiant de l'atlas dans UIRenderer
    std::string m_textureId;

    // Dimensions de l'atlas PNG
    int m_atlasWidth{};
    int m_atlasHeight{};

    // Taille de référence utilisée pour générer la police
    int m_baseFontSize{};

    // Distance verticale entre deux lignes
    int m_lineHeight{};

    // Ensemble des glyphes de la police
    std::unordered_map<uint32_t, Glyph> m_glyphs;

public:

    // Chargement des informations depuis le fichier FNT
    bool Load(
        const std::string& fntPath,
        const std::string& textureId
    );

    // Récupérer un glyphe
    const Glyph* GetGlyph(uint32_t id) const;

    
    // ==================================================
    // ENSEMBLE DES GETTERS UTILISABLES
    // ==================================================
    inline const std::string& GetTextureId() const{
        return m_textureId;
    }

    inline const int& GetAtlasWidth() const{
        return m_atlasWidth;
    }

    inline const int& GetAtlasHeight() const{
        return m_atlasHeight;
    }

    // Avoir la taille avec laquelle on a importé la font
    inline const int& GetBaseFontSize() const{
        return m_baseFontSize;
    }

    inline const int& GetLineHeight() const{
        return m_lineHeight;
    }
};