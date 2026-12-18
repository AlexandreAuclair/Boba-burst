// ======================================================
// UI BUTTON
// ======================================================
// Représente un bouton qui possède un texte et une image à associer
//
// Hérite des propriétés communes de UIElement
// Représente un bouton interactif composé d'une image
// de fond et d'un texte
//
// Gère les états du bouton et la détection des clics
// ======================================================

#pragma once

#include "UIElement.h"
#include "UIImage.h"
#include "UIText.h"
#include "../UIAction.h"


// Etats dans lequel peut être mon bouton
enum class UIButtonState {
    NORMAL,
    HOVERED,
    PRESSED,
    DISABLED
};


// ======================================================
// STYLE GRAPHIQUE DU BOUTON
// ======================================================
// Regroupe les couleurs associées aux différents états
// du bouton ainsi que la couleur de son texte

struct UIButtonStyle
{
    UIColor normal{53, 109, 168};
    UIColor hovered{81, 143, 206};
    UIColor pressed{33, 76, 128};
    UIColor disabled{100, 100, 100};

    UIColor text{255, 255, 255};
};

class UIButton : public UIElement {

    // ==================================================
    // MEMBRES SPECIFIQUES A UN BOUTON
    // ==================================================

    private : 

    // Composants graphiques du bouton
    UIText m_label;                 //Texte associe au bouton avec sa couleur
    UIImage m_background;           // Fond associe au bouton avec ses dimensions et sa couleur
                 
    // Etat courant du bouton
    UIButtonState m_state{UIButtonState::NORMAL};

    // Action associée au bouton
    UIAction m_action{UIAction::NONE};

    // Booléen indiquant si le bouton est actif
    bool m_enabled{true};

    // Booléen indiquant qu'on a commencé une pression de bouton (front montant)
    bool m_pressedInside{false};

    // Ensemble des couleurs utilisées par le bouton
    UIButtonStyle m_style{};

    
    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================
    
    public : 

    /// @brief Constructeur de bouton avec un texte associé
    /// @param id Identifiant unique de l'élément d'UI pour l'identifier
    /// @param rect Position et dimensions logiques
    /// @param textureID Identifiant de la texture
    /// @param text Texte
    /// @param font Police
    /// @param fontSize Taille du texte
    UIButton(const std::string& id, 
        const UIRect& rect,
        const std::string& textureID, 
        const std::string& text, 
        const UIFont& font, 
        float fontSize) : 
        UIElement(id, rect), m_background(id + "_background", rect, textureID), m_label(id + "_label", rect, text, font, fontSize){
            UpdateLayout();
            UpdateAppearance();
    }

    // A vérifier car pas à l'aise avec les destructeurs
    ~UIButton() override = default;

    // ==================================================
    // METHODES POUR METTRE A JOUR LA DISPOSITION / COULEUR DU BOUTON
    // ==================================================
    
    // Repositionner l'image et centrer le texte (à appeler si le texte change p.ex pour que ça refasse le placement)
    void UpdateLayout();

    // Adapter la couleur selon l'état courant
    void UpdateAppearance();


    // ==================================================
    // GESTION DU BOUTON
    // ==================================================

    // Setter bouton actif ou non
    void SetEnabled(bool enabled) {
        m_enabled = enabled;
        m_pressedInside = false;

        m_state = m_enabled
            ? UIButtonState::NORMAL
            : UIButtonState::DISABLED;

        UpdateAppearance();
    };

    // Getter bouton actif ou non
    bool IsEnabled() const
    {
        return m_enabled;
    }

    // Getter état
    UIButtonState GetState() const
    {
        return m_state;
    }

    // Changer le texte dans le bouton
    void SetText(const std::string& text){
        m_label.SetText(text);
        
        // Mettre à jour la dispositon p/r au nouveau texte
        UpdateLayout();
    };


    // Setter action du bouton
    void SetAction(UIAction action)
    {
        m_action = action;
    }

    // Getter action du bouton
    UIAction GetAction() const
    {
        return m_action;
    }

    // Appeler pour supprimer l'interaction après l'avoir rendu inactif 
    void CancelInteraction();


    // Modifier l'ensemble des couleurs du bouton
    void SetStyle(const UIButtonStyle& style)
    {
        m_style = style;

        // Actualiser immédiatement l'apparence du bouton
        UpdateAppearance();
    }

    void SetTextColor(const UIColor& color)
    {
        m_style.text = color;
        m_label.SetColor(color);
    }

    // ==================================================
    // GESTION DES INTERACTIONS
    // ==================================================

    // Savoir si la souris est sur le bouton
    bool Contains(float mouseX, float mouseY) const;

    // Retourne true lorsqu'un clic est validé
    bool Update(
        float mouseX,
        float mouseY,
        bool leftDown,
        bool leftPressed
    );


    // ==================================================
    // SPECIALISATION DE LA METHODE DRAW POUR UN BOUTON
    // ==================================================
    void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const override;

};