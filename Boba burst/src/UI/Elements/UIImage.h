// ======================================================
// UI IMAGE
// ======================================================
// Représente une image à afficher dans l'interface


#pragma once


// Héritage
#include "UIElement.h"

//Couleur (servira pour les boutons)
#include "../UIColor.h"

class UIImage : public UIElement {

    // ==================================================
    // MEMBRE SPECIFIQUE A UNE IMAGE
    // ==================================================
    
    private : 

    // Clé qui servira à savoir quelle texture on possède (toutes les textures sont dans l'unordered map dans UIRenderer)
    std::string m_texture_ID;

    // Couleur du background de l'image
    UIColor m_color{};

    public : 

    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================
    UIImage(const std::string& id, const UIRect& rect, const std::string& textureID, const UIColor& color = UIColor{}) : UIElement(id, rect), m_texture_ID{textureID}, m_color{color}{}

    // A vérifier car pas à l'aise avec les destructeurs
    ~UIImage() override = default;

    // ==================================================
    // SETTER & GETTER DE LA TEXTURE
    // ==================================================
    inline const std::string& GetTexture() const {
        return m_texture_ID;
    }

    inline void SetTexture(const std::string& texture_id){
        m_texture_ID = texture_id;
    }


    // ==================================================
    // SETTER & GETTER DE LA COULEUR
    // ==================================================
    void SetColor(const UIColor& color)
    {
        m_color = color;
    }

    const UIColor& GetColor() const
    {
        return m_color;
    }

    // ==================================================
    // SPECIALISATION DE LA METHODE DRAW POUR UNE IMAGE
    // ==================================================
    void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const override;
};