#include "UIRoulette.h"
#include "../../Game/bb_game.h"


// Lancer l'animation de la roulette
void UIRoulette::Start(const std::string& resultTextureId){

     // Etape 0 : vérifier que la roulette peut fonctionner
    if (m_textureIds.empty() || resultTextureId.empty()){
        return;
    }

    // Etape 1 : Mémoriser le résultat fourni
    m_resultTextureId = resultTextureId;

    // Réinitialiser l'animation pour début propre
    m_elapsedTime = 0.0;
    m_currentIndex = 0;

    // Lancer le son début roulette (rajouter après quand roulette fonctionnelle)

    // Afficher la première texture
    m_icon.SetTexture(m_textureIds[0]);

    // Démarrer l'animation
    m_state = RouletteState::SPINNING;

}


// Mettre à jour l'animation de la roulette
void UIRoulette::Update(double dt){
    
    // Synchroniser l'image avec le rectangle de la roulette
    m_icon.SetRect(GetRect());

    // Aucune animation en cours
    if (m_state != RouletteState::SPINNING)
        return;

    // Accumuler le temps écoulé
    m_elapsedTime += dt;

    // Animation terminée : afficher le résultat
    if (m_elapsedTime >= ANIMATION_DURATION)
    {
        m_icon.SetTexture(m_resultTextureId);

        m_state = RouletteState::SHOWING_ITEM;

        return;
    }

    // Déterminer la texture à afficher selon le temps
    const std::size_t index =
        static_cast<std::size_t>(
            m_elapsedTime / FRAME_DURATION
        ) % m_textureIds.size();

    // Changer la texture uniquement si nécessaire
    if (index != m_currentIndex)
    {
        m_currentIndex = index;

        m_icon.SetTexture(
            m_textureIds[m_currentIndex]
        );
    }
}


// Nettoyer la roulette et la remettre à zéro
void UIRoulette::Clear(){
    m_state = RouletteState::NONE; 
    m_elapsedTime = 0.0;
    m_currentIndex = 0;

    // Enlever l'id de l'image à afficher 
    m_resultTextureId.clear();
}

void UIRoulette::Draw(UIRenderer& renderer,
        vk::CommandBuffer commandBuffer,
        vk::Extent2D extent) const {
            
            // On ne fait rien si on ne doit pas l'afficher
            if(!IsVisible() || m_state == RouletteState::NONE){
                return;
            }

            // On délègue le dessin à image puisque je l'ai déjà
            m_icon.Draw(renderer, commandBuffer, extent);
        }