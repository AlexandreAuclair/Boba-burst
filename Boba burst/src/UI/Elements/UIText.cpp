// ======================================================
// UI TEXT - Implémentation CPP
// ======================================================
// Représente du texte à afficher dans l'interface

#include "UIText.h"
#include "../Fonts/UIFont.h"
#include "../Renderer/UIRenderer.h"
#include "../Fonts/Glyph.h"


// Un peu plus dur, je dois combiner les xAdvance (contient déjà les widths) des lettres pour chaque lettre
float UIText::GetTextWidth() const {

     if (m_font.GetBaseFontSize() <= 0)
        return 0.0f;

    const float factor =
        m_fontSize / m_font.GetBaseFontSize();

    float width = 0.0f;

    // Faire le cast pour avoir le code ASCII
    for (unsigned char caractere : m_text){
        const Glyph* glyph = m_font.GetGlyph(caractere);

        if(glyph){
            width += glyph->xAdvance*factor;
        }
    }

    return width;
}

// La hauteur est facile, on prend la hauteur de ligne qui est donnee dans le fichier
float UIText::GetTextHeight() const {
    
    if (m_font.GetBaseFontSize() <= 0)
        return 0.0f;

    const float factor =
        m_fontSize / m_font.GetBaseFontSize();

    return m_font.GetLineHeight() * factor;
}

void UIText::Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const 
        {
            // Etape 0 : Vérifier que les conditions sont réunies pour afficher qqch
            if(!IsVisible() || 
            m_text.empty() || 
            m_font.GetBaseFontSize() <= 0 ||
            m_font.GetAtlasWidth() <= 0 ||
            m_font.GetAtlasHeight() <= 0){
                return;
            }

            // Etape 1 : Calculer facteur échelle
            const float factor = m_fontSize/m_font.GetBaseFontSize();

            // Etape 1.5 : Récupérer infos utiles dans la boucle
            const float atlasWidth = static_cast<float>(m_font.GetAtlasWidth());
            const float atlasHeight =static_cast<float>(m_font.GetAtlasHeight());

            // Etape 2 : Initialiser le curseur d'écriture (logiquement ça devrait être au début de la zone d'affichage)
            float cursorX = GetRect().x; 
            const float cursorY = GetRect().y;          // const car on écrit sur une seule ligne (voir si ça évoluera)

            // Etape 3 : Parcourir les caractères (Récupérer code ASCII pour unordered_map)*
            for(unsigned char caractere : m_text){
                // Etape 3.1 Récupérer le glyphe depuis la font
                const Glyph * glyph = m_font.GetGlyph(caractere);

                // Check de si le glyph existe, sinon on passe au suivant
                if(!glyph){
                    continue;
                }

                // Si le glyph est visible (pas un espace par exemple), on dessine
                if(glyph->width > 0 && glyph->height > 0){

                // Etape 3.2 Calculer UIRect du caractère (x, y, width, height)
                UIRect glyphRect{
                    cursorX + (glyph->xOffset * factor), 
                    cursorY + (glyph->yOffset * factor), 
                    glyph->width * factor, 
                    glyph->height * factor};

                // Etape 3.3 Calculer le UVRect du caractère 
                // UMin, VMin, UMax, VMax
                UVRect glyphUV{(glyph->x / atlasWidth), 
                    (glyph->y / atlasHeight), 
                    ((glyph->x + glyph->width) / atlasWidth), 
                    ((glyph->y + glyph->height) / atlasHeight)};

                // Etape 3.4 Appeler DrawImage
                renderer.DrawImage(commandBuffer, extent, glyphRect, m_font.GetTextureId(), glyphUV, m_color);
                }

                // Etape 3.5 Avancer le curseur même si le caractère ne nécessite pas qu'on dessine (espace)
                cursorX+=(glyph->xAdvance*factor);                
            }

        }