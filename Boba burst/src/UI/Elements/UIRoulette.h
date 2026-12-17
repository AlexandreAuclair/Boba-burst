// ======================================================
// UI ROULETTE
// ======================================================
// Représente la roulette d'objets bonus du joueur
//
// - Anime une succession de textures via leurs IDs
// - Affiche l'objet obtenu après l'animation
// - Conserve mon objet affichév jusqu'à l'utilisation
////////////////////////////////////////////////////////////


#pragma once 

#include "UIElement.h"
#include "UIImage.h"

#include <string>
#include <vector>
#include <cstddef>


enum class RouletteState {
    SPINNING, 
    SHOWING_ITEM,
    NONE
};

class UIRoulette : public UIElement {

    // ==================================================
    // MEMBRES PROPRES A LA ROULETTE
    // ==================================================
    
    private : 
    
    // Image actuellement affichée
    UIImage m_icon; 

    // Vector des IDs des textures (bonus) où je vais avoir l'animation
    std::vector<std::string> m_textureIds;  
    
    //Etat de la roulette (dans quel état elle est actuellement pour qu'on l'affiche bien)
    RouletteState m_state{RouletteState::NONE};

    // ID de la texture à afficher
    std::string m_resultTextureId;

    // Temps passé qui va servir à l'animation
    double m_elapsedTime{0.0};

    // On va se servir de l'index et d'un modulo pour afficher les images en boucle
    size_t m_currentIndex{0};

    // A ajuster pour les valeurs // Animation
    static constexpr double ANIMATION_DURATION = 1.5;
    static constexpr double FRAME_DURATION = 0.08;

    public : 

    // ==================================================
    // CONSTRUCTION & DESTRUCTION
    // ==================================================

    // Constructeur 
    UIRoulette(std::string id, const UIRect& rect, const std::vector<std::string>& textureIds) : UIElement(id, rect), m_icon{id + "_icon", rect, ""}, m_textureIds{textureIds}{}

    // Destructeur
    ~UIRoulette() = default;

    // ==================================================
    // GERER ANIMATION ROULETTE
    // ==================================================

    // Lancer animation roulette avec résultat déjà connu
    void Start(const std::string& resultTextureId);

    // Faire avancer l'animation de la roulette
    void Update(double dt);

    // Vider la roulette après utilisation objet
    void Clear();

    // ==================================================
    // SPECIALISATION DE LA METHODE DRAW POUR LA ROULETTE
    // ==================================================
    void Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const override;
};