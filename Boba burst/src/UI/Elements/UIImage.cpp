// ======================================================
// UI IMAGE - CPP 
// ======================================================
// Représente une image à afficher dans l'interface

#include "UIImage.h"
#include "../Renderer/UIRenderer.h"

void UIImage::Draw(
    UIRenderer& renderer,
    vk::CommandBuffer commandBuffer,
    vk::Extent2D extent) const {
        
        // ETAPE 1 : Vérifier si l'élément est visible
        if(!IsVisible()){
            return;
        }
        
        // ETAPE 2 : Demander au renderer de dessiner l'image avec ses dimensions et sa couleur
        renderer.DrawImage(commandBuffer, extent, GetRect(), m_texture_ID, {}, m_color);
    }