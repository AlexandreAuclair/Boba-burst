// UI_MANAGER_H => S'occupe de gérer les différents écrans de l'UI 


#pragma once

#include <memory>
#include <vector>
#include <unordered_map>
#include <optional>
#include <cstdint>

#include "UIInput.h"
#include "UIAction.h"
#include "UILayout.h"

#include "Screens/UIScreen.h"
#include "Elements/UIElement.h"
#include "Fonts/UIFont.h"
#include "Elements/UIRoulette.h"
#include "../EventBus/bb_eventBus.h"
#include "../Events/bb_boiteCollisionEvent.h"
#include "../Events/bb_useObjectEvent.h"
#include "Elements/UIButton.h"

// Forward declaration
class UIText;
class UIRoulette;

class UIManager {
	
public : 

 // Alias représentant une collection d'éléments UI (ça va me servir c'est plus pratique)
    using ElementList =
        std::vector<std::unique_ptr<UIElement>>;

    UIManager() = default;
    ~UIManager() = default;

    // Interdire la copie et le déplacement du manager (Je veux un singleton ^^)
    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;

	// On supprime aussi ça, en complément du constructeur de copie et de l'opérateur d'affectation
    UIManager(UIManager&&) = delete;
    UIManager& operator=(UIManager&&) = delete;

    // Initialiser les ressources CPU et les écrans
    bool Initialize();

    // Ajouter un élément à un écran
    void AddElement(
        UIScreen screen,
        std::unique_ptr<UIElement> element
    );

    // Actualiser le texte du chronomètre
    void SetRaceTime(double elapsedTime);
    
    // Actualiser l'affichage de la vitesse du joueur sur le HUD => Jolt sort vitesse m/s : je dois faire x3.6
    void SetPlayerSpeed(float speedMS);

    // Récupérer les éléments associés à un écran
    const ElementList& GetElements(UIScreen screen) const;

	// Mettre à jour l'écran p/r aux input de l'utilisateur
	UIAction Update(
    UIScreen screen,
    const UIInput& input,
    std::uint32_t framebufferWidth,
    std::uint32_t framebufferHeight
	);

	// Remettre à 0 les interactions d'un bouton
	void ResetInteractions();


    // Fonction pour la roulette
    void StartRoulette(BoiteCollisionEvent& event);

    void UpdateHUD(double dt);

    void ClearRoulette(UseObjectEvent&);

    void SubscribeToEvent(std::unique_ptr<EventBus>& eventBus);

private:

    // Police commune aux éléments textuels
    UIFont m_verdanaFont;

    // Ensemble des écrans et de leurs éléments
    std::unordered_map<UIScreen, ElementList> m_screens;

    bool m_initialized{false};

    // Pointeur non propriétaire vers le chronomètre du HUD
    UIText* m_raceTimerLabel{nullptr};
    // Vers le compteur de vitesse
    UIText* m_speedLabel{nullptr};
    // Vers la roulette 
    UIRoulette* m_rouletteLabel{nullptr};
   
    int m_lastDisplayedSpeed{-1};           //Dernière vitesse affichée

	// Ecran précédent connu (optional car on en a pas forcément au démarrage)
	std::optional<UIScreen> m_lastScreen;

    // Fonctions de construction des écrans
    void CreateMainMenuScreen();
    void CreateOptionsScreen();
    void CreateHUDScreen();
    void CreatePauseScreen();
    void CreateVictoryScreen();
    void CreateGameOverScreen();

	// Fonction utilitaire pour créer un bouton facilement
	void AddButton(UIScreen screen,
    const std::string& id,
    const UIRect& rect,
    const std::string& text,
    UIAction action,
    float fontSize = 64.0f,
    const UIButtonStyle& style = UIButtonStyle{});

    // Fonction utilitaire pour créer un background facilement
    void AddBackground(
    UIScreen screen,
    const std::string& textureId);

};
