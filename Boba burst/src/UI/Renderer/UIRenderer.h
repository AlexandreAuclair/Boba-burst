// ======================================================
// UI RENDERER
// ======================================================
// Responsable du rendu graphique 2D des interfaces avec Vulkan.
//
// Responsabilités principales :
// - Créer et configurer le pipeline graphique UI
// - Charger et stocker les textures en mémoire GPU
// - Gérer les Descriptor Sets associés aux textures
// - Convertir la géométrie des éléments UI en NDC
//   grâce à UILayout
// - Dessiner les textures aux positions et dimensions
//   souhaitées à l'aide des Push Constants
//
// Le renderer gère le COMMENT dessiner, tandis que
// UIManager et UIElement détermineront QUOI dessiner
// et OÙ le dessiner
// ======================================================



#pragma once

#include "../../VulkanContext/bb_vulkanContext.h"
#include "../PauseMenuGeometry.h"
#include "../UILayout.h"
#include "../Fonts/UIFont.h"
#include "../UIColor.h"
#include "../Elements/UIButton.h"

#include <memory>
#include <cstdint>
#include <string>
#include <unordered_map>


// ======================================================
// TYPES ASSOCIES AU RENDU UI
// ======================================================

// Ecran UI actif (architecture temporaire)
enum class UIScreen {
    Default,		// Mode par défaut avec l'UI classique en jeu		
    Pause,			// Mode pause du jeu
    Victory			// Mode victoire
};



// ======================================================
// UI RENDERER
// Responsable du rendu graphique 2D avec Vulkan
// ======================================================
class UIRenderer {

public :
		
	// ==================================================
    // CONSTRUCTION
    // ==================================================

	UIRenderer(VulkanContext& context, vk::RenderPass renderpass);
	

	// ==================================================
    // RENDU UI
    // ==================================================

	/// @brief Préparer le rendu UI et orchestrer le dessin des éléments
	/// @param commandBuffer  Command buffer utilisé pour le rendu
	/// @param extent Dimensions du framebuffer
    /// @param screen Ecran UI actif
    /// @param input Input du joueur qu'on pourra traiter
	void Draw(vk::CommandBuffer commandBuffer, vk::Extent2D extent, UIScreen screen, const UIInput& input);


	// ==================================================
    // COMPATIBILITE AVEC L'ANCIENNE UI (TEMPORAIRE)
    // ==================================================
	/// @brief Renvoie les demi-dimensions du menu en NDC [-1.0, 1.0]
	UIPushConstants GetPauseMenuSize(uint32_t framebufferWidth,uint32_t framebufferHeight) const;


    // ==================================================
    // DESSIN DES ELEMENTS UI
    // ==================================================

    /// @brief Dessine un rectangle texturé dans le canvas logique
    /// @param commandBuffer Command buffer utilisé pour le rendu
    /// @param extent Dimensions du framebuffer
    /// @param rect Position et dimensions logiques du rectangle
    /// @param textureId Identifiant de la texture à afficher
    /// @param uvRect Coordonnées UV de la texture à échantillonner (UVmin -> UVmax)
    /// @param color Couleur du fond de l'image (blanc par défaut)
    void DrawImage(
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent,
        const UIRect& rect,
        const std::string& textureId,
        const UVRect& uvRect = UVRect{},
        const UIColor& color = UIColor{}
    );


private : 

  	// ==================================================
    // STRUCTURES INTERNES
    // ==================================================

	/// @brief Regroupe les ressources Vulkan associées à une texture
    struct VulkanTexture
    {
        // ATTENTION : l'ordre de déclaration des ressources
        // est important pour leur destruction (RAII)

        // Mémoire GPU associée à l'image.
        vk::UniqueDeviceMemory m_uiImageMemory;

        // Image stockée en mémoire GPU.
        vk::UniqueImage m_uiImage;

        // Vue permettant d'accéder à l'image.
        vk::UniqueImageView m_uiImageView;

        // Définit la manière d'échantillonner la texture.
        vk::UniqueSampler m_uiSampler;

        // Descriptor Set donnant accès à la texture dans le shader.
        // Sa durée de vie est gérée par le Descriptor Pool.
        vk::DescriptorSet m_descriptorSet{};

        // Dimensions originales de la texture en pixels.
        uint32_t width = 0;
        uint32_t height = 0;
    };

	// ==================================================
    // CREATION DES RESSOURCES VULKAN
    // ==================================================

	// Creer pipeline graphique dédié au rendu 2D
	void CreateUIPipeline(vk::RenderPass renderPass);

	// Définit les ressources attendues par les shaders
	void CreateUIDescriptorSetLayout();

	// Crée une réserve de Descriptor Sets pour les textures UI
    void CreateUIDescriptorPool(uint32_t maxTextures);

	// Alloue et configure le Descriptor Set d'une texture
    void AllocateDescriptorSet(VulkanTexture& texture);


	// ==================================================
    // GESTION DES TEXTURES
    // ==================================================

    /// @brief Charge une image et crée ses ressources Vulkan
    VulkanTexture CreateTexture(const std::string& path);

    /// @brief Charge, configure et stocke une texture
    /// @param id Identifiant unique de la texture
    /// @param path Chemin du fichier image
    void LoadTexture(
        const std::string& id,
        const std::string& path
    );

    // ==================================================
    // CONTEXTE VULKAN
    // ==================================================

    // Référence non propriétaire vers le contexte Vulkan.
    VulkanContext& m_context;


    // ==================================================
    // RESSOURCES DU PIPELINE UI
    // ==================================================

    vk::UniqueDescriptorSetLayout m_uiDescriptorSetLayout;

    vk::UniquePipelineLayout m_ui_pipelineLayout;
    vk::UniquePipeline m_ui_pipeline;

    vk::UniqueDescriptorPool m_uiDescriptorPool;


    // ==================================================
    // STOCKAGE DES TEXTURES UI
    // ==================================================

    // Clé   : identifiant unique de la texture.
    // Valeur : ensemble des ressources Vulkan de la texture.
    std::unordered_map<std::string, VulkanTexture> m_textures;


    // ==================================================
    // STOCKAGE DE MA POLICE
    // ==================================================
    UIFont m_verdanaFont;

    // Bouton de test (pas vocation à rester là)
    std::unique_ptr<UIButton> m_testButton;

};
	


	