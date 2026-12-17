// ======================================================
// UI ELEMENT
// ======================================================
// Classe abstraite qui sert de base à l'ensemble des éléments UI à dessiner
// 
// UIImage, UIText, UIButton, ... dérivent de cette classe

#pragma once

#include "../UILayout.h"

#include <vulkan/vulkan.hpp>
#include <string>


// Forward déclaration
class UIRenderer;

class UIElement {

    // ==================================================
    // MEMBRES COMMUNS A TOUS LES ELEMENTS UI
    // ==================================================
    
    private : 
    // Identifiant unique servant à identifier l'élement UI
    std::string m_identifiant; 

    // Stocker position & dimensions de l'élément UI dans canva logique
    UIRect m_rect;

    // Visibilité de l'élément
    bool m_isDisplayed; 


    public : 

    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================

    // Constructeur 
    UIElement(std::string id, const UIRect& rect) : m_identifiant{id}, m_rect{rect}, m_isDisplayed{true}{}

    // Destructeur virtuel
    virtual ~UIElement() = default;

    
    // ==================================================
    // AFFICHAGE => Fonction virtuelle pure qui sera spécialisée par les classes dérivées pour dire comment on dessine l'élément X
    // ==================================================
    virtual void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const = 0;


    // ==================================================
    // GETTER & SETTER GEOMETRIE AU GLOBAL
    // ==================================================
    inline const UIRect& GetRect() const {
        return m_rect;
    }

    // Modifier géométrie au complet
    inline void SetRect(const UIRect& other){
        m_rect = other;
    }

    // ==================================================
    // SETTER SIZE ELEMENT
    // ==================================================
    inline void SetSize(float p_width, float p_height){
        m_rect.height = p_height;
        m_rect.width = p_width;
    }

    // ==================================================
    // SETTER POSITON ELEMENT
    // ==================================================
    inline void SetPosition(float new_x, float new_y){
        m_rect.x = new_x;
        m_rect.y = new_y;
    }

    // ==================================================
    // GETTER & SETTER VISIBILITE DE L'ELEMENT
    // ==================================================
    inline void SetVisible(bool isVisible){
        m_isDisplayed = isVisible;
    }

    inline bool IsVisible() const{
        return m_isDisplayed;
    }
};