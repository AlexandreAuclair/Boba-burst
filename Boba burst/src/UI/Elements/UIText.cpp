// ======================================================
// UI TEXT - Implémentation CPP
// ======================================================
// Représente du texte à afficher dans l'interface

#include "UIText.h"
#include "../Fonts/UIFont.h"
#include "../Renderer/UIRenderer.h"

void UIText::Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const 
        {
            // Etape 0 : Vérifier que les conditions sont réunies pour afficher
            if(!IsVisible() || m_text == nullptr)
            return; 

            // Etape 1 : Calculer facteur échelle
            float factor = m_fontSize/m_font.GetBaseFontSize();

            // Etape 2 : Initialiser le curseur d'écriture (logiquement ça devrait être au début de la zone d'affichage)
            int cursorX = GetRect().x; 
            int cursorY = GetRect().y;

            // Etape 3 : Parcourir les caractères (Récupérer code ASCII pour unordered_map)*
            for(unsigned char caractere : m_text){
                // Etape 3.1 Récupérer le glyphe depuis la font
                Glyph * glyph = GetGlyph(caractere);

                // Check de si le glyph existe, sinon on passe au suivant
                if(!glyph){
                    continue;
                }

                // Etape 3.2 Calculer UIRect du caractère
                UIRect glyphRect{cursorX + (glyph->xOffset * factor), cursorY + (glyph->yOffset * factor), glyph->width * factor, glyph->height * factor};

                // Etape 3.3 Calculer le UVRect du caractère 
                UVRect glyphUV{(glyph->x / m_font.GetAtlasWidth()), (glyph->y / m_font.GetAtlasHeight()), (glyph->x + glyph->width / m_font.GetAtlasWidth()), (glyph->y + glyph->height / m_font.GetAtlasHeight())}

                // Etape 3.4 Appeler DrawImage
                DrawImage

                // Etape 3.5 Avancer le curseur
            }

            UIRect glyphRect {curso}
        }