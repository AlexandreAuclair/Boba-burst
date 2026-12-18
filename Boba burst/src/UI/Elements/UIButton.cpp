#include "UIButton.h"

#include <iostream>

// Spécialisation du dessin pour les boutons, c'est juste dessiner background + label
void UIButton::Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const {

            // Si invisible, on ne fait rien
            if(!IsVisible()){
                return;
            }

            // Dessiner le fond
            m_background.Draw(renderer,commandBuffer,extent);

            // Dessiner le texte
            m_label.Draw(renderer,commandBuffer,extent);
        }

// ======================================================
// UpdateLayout
// ======================================================
// Adapte les composants graphiques aux dimensions
// et à la position du bouton
// Centre automatiquement le texte
// ======================================================
void UIButton::UpdateLayout()
{
    const UIRect& rect = GetRect();

    // L'image de fond occupe toute la surface du bouton
    m_background.SetRect(rect);

    // Récupérer les dimensions du texte.
    const float textWidth = m_label.GetTextWidth();
    const float textHeight = m_label.GetTextHeight();

    // Calculer la position du texte centré
    const float textX =
        rect.x + (rect.width - textWidth) / 2.0f;

    const float textY =
        rect.y + (rect.height - textHeight) / 2.0f;

    m_label.SetRect({
        textX,
        textY,
        textWidth,
        textHeight
    });
}


// ======================================================
// Contains
// ======================================================
// Vérifie si un point appartient au rectangle du bouton
// Les coordonnées doivent être dans le canvas logique !!!
// Rappel : Dimensions 1920x1080 pour le canva logique
// ======================================================
bool UIButton::Contains(float mouseX, float mouseY) const
{
    const UIRect& rect = GetRect();

    return mouseX >= rect.x &&
           mouseX < rect.x + rect.width &&
           mouseY >= rect.y &&
           mouseY < rect.y + rect.height;
}



// ======================================================
// Update
// ======================================================
// Actualise l'état du bouton selon la position de la
// souris et l'état du clic gauche
//
// leftDown    : bouton gauche actuellement maintenu
// leftPressed : nouvel appui détecté pendant cette frame
//
// Retourne true une seule fois lorsqu'un clic est validé
// ======================================================

bool UIButton::Update(
    float mouseX,
    float mouseY,
    bool leftDown,
    bool leftPressed)
{
    // Synchroniser les composants avec le rectangle.
    UpdateLayout();

    // Ignorer les interactions si le bouton est masqué ou désactivé
    if (!IsVisible() || !m_enabled)
    {
        m_pressedInside = false;

        m_state = m_enabled
            ? UIButtonState::NORMAL
            : UIButtonState::DISABLED;

        UpdateAppearance();

        return false;
    }

    // Vérifier si la souris se trouve dans le bouton
    const bool inside = Contains(mouseX, mouseY);

    bool clicked = false;

    // Mémoriser si l'appui a commencé dans le bouton
    if (leftPressed)
    {
        m_pressedInside = inside;
    }

    // Lorsque la souris est relâchée, valider le clic
    // uniquement si l'appui a commencé dans le bouton
    // et que la souris est toujours à l'intérieur
    if (!leftDown)
    {
        clicked = m_pressedInside && inside;

        m_pressedInside = false;
    }

    // Déterminer l'état graphique du bouton
    if (!inside)
    {
        m_state = UIButtonState::NORMAL;
    }
    else if (leftDown && m_pressedInside)
    {
        m_state = UIButtonState::PRESSED;
    }
    else
    {
        m_state = UIButtonState::HOVERED;
    }

    UpdateAppearance();

    return clicked;
}


// ======================================================
// UpdateAppearance
// ======================================================
// Change la couleur du bouton en fonction de son état
void UIButton::UpdateAppearance()
{
    // Appliquer la couleur du texte
    m_label.SetColor(UIColor{255,255,255});

    // Appliquer la couleur du fond.
    switch (m_state)
    {
        case UIButtonState::NORMAL:
            m_background.SetColor(m_style.normal);
            break;

        case UIButtonState::HOVERED:
            m_background.SetColor(m_style.hovered);
            break;

        case UIButtonState::PRESSED:
            m_background.SetColor(m_style.pressed);
            break;

        case UIButtonState::DISABLED:
            m_background.SetColor(m_style.disabled);
            break;
    }
}


// ======================================================
// CancelInteraction
// ======================================================
// Réinitialiser l'interaction qui vient d'arriver avec un bouton quand on change un écran (le prépare pour la prochaine fois)
void UIButton::CancelInteraction()
{
    // Oublier l'appui précédent
    m_pressedInside = false;

    // Restaurer l'état initial du bouton
    m_state = m_enabled
        ? UIButtonState::NORMAL
        : UIButtonState::DISABLED;

    // Restaurer son apparence
    UpdateAppearance();
}