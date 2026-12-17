// ======================================================
// UI TEXT
// ======================================================
// Représente un texte à afficher dans l'interface
//
// Hérite des propriétés communes de UIElement
// Stocke le texte, sa couleur et sa taille
// Utilise une police bitmap partagée (UIFont)
// Délègue le dessin des caractères à UIRenderer
// ======================================================


#pragma once


// Sert afin de pouvoir hériter
#include "UIElement.h"
#include "../UIColor.h"

// Forward déclaration
class UIFont;

class UIText : public UIElement {

    // ==================================================
    // MEMBRES SPECIFIQUES A UNE IMAGE
    // ==================================================
    
    std::string m_text;       // Ma chaîne à afficher

    UIColor m_color;          // Couleur du texte pour affichage

    const UIFont& m_font;     // Font (p.ex Verdana) utilisée pour le texte

    float m_fontSize;         // Taille de la police dans canva logique

    public : 

    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================
    UIText(const std::string& id, const UIRect& rect, const std::string& text, const UIFont& font, float fontSize, const UIColor& color = UIColor{}) : 
    UIElement(id, rect), m_text{text}, m_color{color}, m_font{font}, m_fontSize{fontSize}{}

    ~UIText() override = default;


    // ==================================================
    // GETTER & SETTER TEXTE
    // ==================================================
    inline void SetText(const std::string& text){
        m_text = text;
    }

    const std::string& GetText() const {
        return m_text;
    }


    // ==================================================
    // GETTER DIMENSIONS DU TEXTE (HEIGHT & WIDTH)
    // ==================================================
    float GetTextWidth() const;
    float GetTextHeight() const;

    // ==================================================
    // GETTER & SETTER COULEUR
    // ==================================================
    const UIColor& GetColor() const {
        return m_color;
    }

    void SetColor(const UIColor& color) {
        m_color = color;
    }

    // ==================================================
    // GETTER & SETTER FONT SIZE
    // ==================================================
    float GetFontSize() const {
        return m_fontSize;
    }

    void SetFontSize(float fontSize) {
        if (fontSize > 0.0f) {
            m_fontSize = fontSize;
        }
    }

    // ==================================================
    // SPECIALISATION DE LA METHODE DRAW POUR UNE IMAGE
    // ==================================================
    void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const override;

};