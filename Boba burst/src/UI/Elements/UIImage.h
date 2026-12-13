// ======================================================
// UI IMAGE
// ======================================================
// Représente une image à afficher dans l'interface


#pragma once


// Héritage
#include "UIElement.h"


class UIImage : public UIElement {

    // ==================================================
    // MEMBRE SPECIFIQUE A UNE IMAGE
    // ==================================================
    
    private : 

    // Clé qui servira à savoir quelle texture on possède (toutes les textures sont dans l'unordered map dans UIRenderer)
    std::string m_texture_ID;

    public : 

    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================
    UIImage(const std::string& id, const UIRect& rect, const std::string& textureID) : UIElement(id, rect), m_texture_ID{textureID}{}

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
    // SPECIALISATION DE LA METHODE DRAW POUR UNE IMAGE
    // ==================================================
    void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const override;
};