#ifndef BB_GAME_H
#define BB_GAME_H

//==========================================================================
//      include externe
//==========================================================================
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <algorithm>
#include <unordered_map>


//==========================================================================
//      include interne
//==========================================================================
#include "bb_camera.h"
#include "bb_gameState.h"
#include "../LevelLoader/bb_levelLoader.h"
#include "../VulkanContext/bb_vulkanContext.h"
#include "../VulkanRenderer/bb_vulkanRenderer.h"
#include "../EventBus/bb_eventBus.h"
#include "../Actor/Character/bb_player.h"
#include "bb_gameManager.h"
#include "../Events/bb_onCollisionEvent.h"
#include "../UI/UIManager.h"
#include "../Audio/AudioManager.h"

//==========================================================================
//      Constante
//==========================================================================
const int FPS = 60;
const int MILLISECS_PER_FRAME = 1000 / FPS;
const int SCREEN_WIDTH = 1600;
const int SCREEN_HEIGHT = 900;

class Game {
    Game();
    ~Game();

public:
    static Game& get() {
        static Game singleton;
        return singleton;
    }
    bool Initialize();
    void Run();
    void Destroy();

private:
    void Setup();
    void ProcessInput();
    void Update(double dt);
    void Render(double dt);
    void HandlePauseEvent(KeyPressedEvent &event);
    void RestartGame();

    // Actualiser les infos affichées pendant la course
    void UpdateHUD(double dt);
private:

    //  Booleen etat
    bool isRunning;
    bool isDebug;
    
    // Il faut le mettre à jour dans le Update !!! 
    double temps_course{0.0};           // Temps écoulé depuis le début de la course en secondes

    // Fenetre GLFW
    GLFWwindow* window;
    
    float millisecsPreviousFrame = 0;
    
    GameStateMachine stateMachine;
    
    LevelLoader levelLoader;
    
    VulkanContext context;
    
    std::unique_ptr<VulkanRenderer> renderer;
    
    std::shared_ptr<Scene> scene;

    // UI Manager pour zones interactives menu
    UIManager m_uiManager;

    ////////////////// 
    // Gérer l'UI

    // Me donne l'UI Screen à afficher en fonction de l'état de la state Machine
    UIScreen GetActiveUIScreen();

    // Connecter les boutons à la logique de jeu
    void HandleUIAction(UIAction action);
    //////////////////

    // Remettre le timer et la vitesse à 0 pour prochaine course
    void ResetHUD();

    // Audio Manager (référence car c'est un singleton)
    AudioManager& m_audioManager;

    // Booléen indiquant si touche vient d'être pressee (pour eviter multi-action) => pourra etre change plus tard par fonction du controller
    bool tabWasPressed;

    std::unique_ptr<EventBus> gameEventBus;
    std::unique_ptr<PhysicsWorld> m_physicsWorld;
};

#endif
