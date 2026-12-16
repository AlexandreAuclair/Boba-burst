#include "bb_game.h"

#include <cstdint>
#include <iostream>
#include <memory>

#include "../Logger/Logger.h"
#include "../Scenes/bb_gameScene.h"
#include "../UI/UIManager.h"

// ============================================================================
// Construction et initialisation
// ============================================================================

Game::Game()
    : isRunning(true),
    isDebug(false),
    window(nullptr),
    gameEventBus(std::make_unique<EventBus>())
{
    Logger::Log("Game constructor called!");
}

Game::~Game()
{
    Logger::Log("Game destructor called!");
}

bool Game::Initialize()
{
    // Initialiser GLFW et vérifier que Vulkan est disponible.
    if (!glfwInit())
    {
        Logger::Err("Failed to initialize GLFW.");
        return false;
    }

    if (!glfwVulkanSupported())
    {
        Logger::Err("Vulkan not supported.");
        return false;
    }

    // Vulkan effectue le rendu : GLFW ne crée pas de contexte OpenGL.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window = glfwCreateWindow(1024, 768, "Boba Burst", nullptr, nullptr);

    if (!window)
    {
        Logger::Err("Failed to create window.");
        return false;
    }

    // Préparer les ressources Vulkan et la surface associée à la fenêtre.
    context.CreateInstance();
	  context.CreateDevice();
    context.window = window;

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    const VkResult result = glfwCreateWindowSurface(
        context.GetInstance(), window, nullptr, &surface);

    if (result != VK_SUCCESS)
    {
        Logger::Err("Failed to create window surface.");
        return false;
    }

    context.SetSurface(surface);
    context.CreateSwapChain();
    renderer = std::make_unique<VulkanRenderer>(context);

    // Initialiser le gestionnaire d'interface
    if (!m_uiManager.Initialize())
    {
        Logger::Err("Failed to initialize UIManager.");

        return false;
    }

    std::cout << "Elements Pause : "
    << m_uiManager.GetElements(UIScreen::Pause).size()
    << '\n';

    std::cout << "Elements HUD : "
    << m_uiManager.GetElements(UIScreen::HUD).size()
    << '\n';

    std::cout << "Elements MainMenu : "
    << m_uiManager.GetElements(UIScreen::MainMenu).size()
    << '\n';

    // Autoriser le mouvement brut pour la caméra lorsque le curseur est capturé.
    if (glfwRawMouseMotionSupported())
    {
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }

   

    return true;
}

// ============================================================================
// Boucle principale et arrêt
// ============================================================================

void Game::Run()
{
    Setup();
    if (!isRunning)
    {
        return; // Le chargement initial a échoué.
    }

    // Initialiser le curseur selon l'état initial, sans attendre un appui sur Échap.
    const int initialCursorMode =
        stateMachine.GetCurrentState() == GameState::Playing
        ? GLFW_CURSOR_DISABLED
        : GLFW_CURSOR_NORMAL;
    glfwSetInputMode(window, GLFW_CURSOR, initialCursorMode);

    double lastTime = glfwGetTime();

    while (isRunning && !glfwWindowShouldClose(window))
    {
        // 1. Récolter une seule fois les événements GLFW de la frame.
        glfwPollEvents();

        // 2. Calculer le temps écoulé depuis la frame précédente (en secondes).
        const double currentTime = glfwGetTime();
        const double dt = currentTime - lastTime;
        lastTime = currentTime;
        millisecsPreviousFrame = static_cast<float>(dt);

        // 3. Entrées -> simulation -> rendu.
        ProcessInput();
        Update(dt);
        Render(dt);
    }
}

void Game::Destroy()
{
    // Attendre la fin des commandes GPU avant de libérer les ressources utilisées.
    context.GetQueue().waitIdle();
    levelLoader.FreeModelAndTextures();

    if (window)
    {
        glfwDestroyWindow(window);
        window = nullptr;
    }

    glfwTerminate();
    Logger::Shutdown();
}

// ============================================================================
// Préparation de la scène et des abonnements aux événements
// ============================================================================

void Game::Setup() {
     // Créer le bus d'événements et le monde physique.
     gameEventBus->Reset();
     m_physicsWorld = std::make_unique<PhysicsWorld>(gameEventBus);
    // Appeler le level Loader
    if(!levelLoader.LoadLevel("level1.json")){
        Logger::Err("Could not load level1.json");
        isRunning = false;
        return;
    }
    Logger::Log("level1.json successfully loaded");

    auto& gameManager = GameManager::get();
    if (gameManager.players.empty() || gameManager.characters.empty())
    {
        Logger::Err("Level has no player or character.");
        isRunning = false;
        return;
    }

    // La scène fournit les éléments 3D à dessiner par VulkanRenderer.
    scene = std::make_shared<GameScene>(context);
    renderer->SetScene(scene);

    //GameManager::get().players.back()->Init(gameEventBus, window, m_physicsWorld->GetBodyInterface());
    gameEventBus->SubscribeToEvent<KeyPressedEvent>(this, &Game::HandlePauseEvent);
    GameManager::get().characters.front()->SetFollowTarget(GameManager::get().players.front().get());
    for (auto& p : GameManager::get().players) {
        p->SetControlManager(InputManager(gameEventBus, window));
    }

    Logger::Log("Setup : actorsById.size() = " + std::to_string(GameManager::get().actorsById.size()));
    auto& gm = GameManager::get();
    Logger::Log("actorsById=" + std::to_string(gm.actorsById.size())
        + " trackObjects=" + std::to_string(gm.trackObjects.size())
        + " bonusObjects=" + std::to_string(gm.bonusObjects.size())
        + " obstacles=" + std::to_string(gm.obstacles.size()));

    for (auto &a : GameManager::get().actorsById) {
        a.second->Init(gameEventBus, m_physicsWorld->GetBodyInterface());
    }
    
}


// Me donne l'UI Screen actif en fct de l'état de la state machine
UIScreen Game::GetActiveUIScreen()
{
    switch (stateMachine.GetCurrentState())
    {
        case GameState::Menu:
            return UIScreen::MainMenu;

        case GameState::Playing:

            if (GameManager::get().goal &&
                GameManager::get().goal->goalWasReach)
            {
                return UIScreen::Victory;
            }

            return UIScreen::HUD;

        case GameState::Pause:
            return UIScreen::Pause;

        case GameState::GameOver:
            return UIScreen::GameOver;

        case GameState::Option:
            return UIScreen::Options;

        case GameState::Quitting:
            return UIScreen::HUD;
    }

    return UIScreen::HUD;
}


// ============================================================================
// Entrées : une seule lecture par frame, puis clics du menu de pause
// ============================================================================

void Game::ProcessInput()
{
    auto& players = GameManager::get().players;

    if (players.empty())
    {
        return;
    }

    // Si l'état est de quitter, on ne fait rien
    if (stateMachine.GetCurrentState() == GameState::Quitting)
    {
        return;
    }


    // ==================================================
    // 1. ACTUALISER LES ENTREES
    // ==================================================

    const GameState previousState = stateMachine.GetCurrentState();

    const UIScreen previousScreen = GetActiveUIScreen();

    if (previousState == GameState::Playing &&
        previousScreen == UIScreen::HUD)
    {
        // Entrées des joueurs pendant la course
        for (auto& player : players)
        {
            player->controlManager.CheckInput();            // Garde la trace de si on avait eu plusieurs joueurs
        }
    }
    else
    {
        // Un seul contrôleur pour naviguer dans l'UI
        players.back()->controlManager.CheckInput();
    }


    // ==================================================
    // 2. DETERMINER L'ECRAN ACTIF
    // ==================================================

    const UIScreen screen = GetActiveUIScreen();

    // Curseur capturé uniquement pendant la course
    glfwSetInputMode(
        window,
        GLFW_CURSOR,
        screen == UIScreen::HUD
            ? GLFW_CURSOR_DISABLED
            : GLFW_CURSOR_NORMAL
    );

    // Ne pas interpréter de clic pendant une transition
    if (previousState != stateMachine.GetCurrentState() ||
        previousScreen != screen)
    {
        m_uiManager.ResetInteractions();
        return;
    }

    if (stateMachine.GetCurrentState() ==
        GameState::Quitting)
    {
        return;
    }

    if (players.empty())
        return;


    // ==================================================
    // 3. CONSTRUIRE LES ENTREES UI
    // ==================================================

    auto& inputManager =
        players.back()->controlManager;

    UIInput input{};

    inputManager.GetMousePosition(
        input.mouseX,
        input.mouseY
    );

    inputManager.GetWindowSize(
        input.windowWidth,
        input.windowHeight
    );

    input.leftDown =
        inputManager.IsLeftMouseDown();

    input.leftPressed =
        inputManager.WasLeftMouseClicked();


    // ==================================================
    // 4. RECUPERER LES DIMENSIONS DU RENDU
    // ==================================================

    const auto extent = context.GetSurfaceExtents();


    // ==================================================
    // 5. ACTUALISER L'INTERFACE
    // ==================================================

    const UIAction action = m_uiManager.Update(
        screen,
        input,
        extent.width,
        extent.height
    );


    // ==================================================
    // 6. EXECUTER L'ACTION
    // ==================================================

    // Si on a une action, on fait qqch
    if (action != UIAction::NONE)
    {
        HandleUIAction(action);
    }
}


// ============================================================================
// Gérer les actions qui sont induites par les boutons
// ============================================================================
void Game::HandleUIAction(UIAction action)
{
    const GameState previousState =
        stateMachine.GetCurrentState();

    switch (action)
    {
        // ==================================================
        // LANCER LA PARTIE
        // ==================================================

        case UIAction::PLAY:

            std::cout << "Action : PLAY\n";

            if (previousState == GameState::Menu)
            {
                stateMachine.TriggerPlay();

                gameEventBus->EmitEvent<PauseEvent>(false);
            }

            break;


        // ==================================================
        // REPRENDRE LA PARTIE
        // ==================================================

        case UIAction::RESUME:

            std::cout << "Action : RESUME\n";

            if (previousState == GameState::Pause)
            {
                stateMachine.TriggerResume();

                gameEventBus->EmitEvent<PauseEvent>(false);
            }

            break;


        // ==================================================
        // OUVRIR LES OPTIONS
        // ==================================================

        case UIAction::OPTIONS:

            std::cout << "Action : OPTIONS\n";

            stateMachine.TriggerOption();

            break;


        // ==================================================
        // RETOUR DEPUIS LES OPTIONS
        // ==================================================

        case UIAction::BACK:

            std::cout << "Action : BACK\n";

            stateMachine.TriggerBack();

            break;


        // ==================================================
        // RETOUR AU MENU PRINCIPAL
        // ==================================================

        case UIAction::MAIN_MENU:

            std::cout << "Action : MAIN_MENU\n";

            stateMachine.TriggerBackToMenu();

            break;


        // ==================================================
        // RECOMMENCER LA PARTIE
        // ==================================================

        case UIAction::RESTART:

            std::cout << "Action : RESTART\n";

            // A compléter après vérification de RestartGame().

            break;


        // ==================================================
        // QUITTER LE JEU
        // ==================================================

        case UIAction::QUIT:

            std::cout << "Action : QUIT\n";

            stateMachine.TriggerQuit();

            glfwSetWindowShouldClose(window, GLFW_TRUE);

            break;


        case UIAction::NONE:
            break;
    }


    // ==================================================
    // TRAITEMENTS COMMUNS AUX CHANGEMENTS D'ETAT
    // ==================================================

    if (previousState != stateMachine.GetCurrentState())
    {
        // Annuler les interactions de l'ancien écran.
        m_uiManager.ResetInteractions();

        // Adapter le curseur au nouvel écran.
        if (stateMachine.GetCurrentState() != GameState::Quitting)
        {
            glfwSetInputMode(
                window,
                GLFW_CURSOR,
                GetActiveUIScreen() == UIScreen::HUD
                    ? GLFW_CURSOR_DISABLED
                    : GLFW_CURSOR_NORMAL
            );
        }
    }
}

// ============================================================================
// Mise à jour du jeu
// ============================================================================

void Game::Update(double dt)
{
    switch (stateMachine.GetCurrentState())
    {
    case GameState::Menu:
        break;

    case GameState::Playing:
    {
        // Vérification : La course est terminée => arrêter la simulation
        if (GetActiveUIScreen() == UIScreen::Victory)
        {
            break;
        }

        // Seul cet état fait avancer la simulation et les objets du jeu.
        scene->Update(dt);
        m_physicsWorld->Update(millisecsPreviousFrame);

        for(auto& track : GameManager::get().tracks){
            track->UpdateFromPhysics(m_physicsWorld->GetBodyInterface());
        }
        for(auto& obstacle : GameManager::get().obstacles){
            obstacle->UpdateFromPhysics(m_physicsWorld->GetBodyInterface());
        }
        for(auto& player : GameManager::get().players)
        {
            player->UpdateFromPhysics(m_physicsWorld->GetBodyInterface());
            player->Update(millisecsPreviousFrame);
        }

        for (auto& character : GameManager::get().characters)
        {
            character->Update(millisecsPreviousFrame);
        }
        break;
    }

    case GameState::Pause:
        // Ne pas avancer la physique ni le gameplay pendant la pause.
        break;

    case GameState::GameOver:
        break;

    case GameState::Option:
        break;

    case GameState::Quitting:
        isRunning = false;
        break;
    }
}

// ============================================================================
// Rendu : afficher la scène avec l'UI adaptée ^^ - Ado <3
// ============================================================================
void Game::Render(double /*dt*/)
{
     if (stateMachine.GetCurrentState() ==
        GameState::Quitting)
    {
        return;
    }

    // Récupérer l'écran UI actif
    const UIScreen screen = GetActiveUIScreen();

    // Récupérer les éléments constituant l'UI screen
    const auto& elements = m_uiManager.GetElements(screen);

    // Dessiner les éléments du UI screen
    renderer->Draw(elements);
}

// ============================================================================
// Événement de pause (logique conservée : touche Échap uniquement)
// ============================================================================

/// @brief Avec Échap, reprendre le jeu s'il est en pause, sinon déclencher la pause.
/// @param event Événement clavier reçu depuis l'EventBus.
void Game::HandlePauseEvent(KeyPressedEvent& event)
{
    if (event.keyId != GLFW_KEY_ESCAPE)
    {
        return;
    }

      switch (stateMachine.GetCurrentState())
    {
        case GameState::Playing:

            // Ne pas ouvrir la pause après la victoire
            if (GetActiveUIScreen() == UIScreen::HUD)
            {
                stateMachine.TriggerPause();
                gameEventBus->EmitEvent<PauseEvent>(true);
            }

            break;

        case GameState::Pause:

            stateMachine.TriggerResume();
            gameEventBus->EmitEvent<PauseEvent>(false);

            break;

        case GameState::Option:

            stateMachine.TriggerBack();

            break;

        default:
            break;
    }
}

void Game::RestartGame()
{
    gameEventBus->Reset();
    m_physicsWorld = std::make_unique<PhysicsWorld>(gameEventBus);
    // Appeler le level Loader
    if (!levelLoader.LoadLevel("level1Restart.json")) {
        Logger::Err("Could not load level1Restart.json");
        isRunning = false;
        return;
    }
    Logger::Log("level1.json successfully loaded");
    GameManager::get().goal->goalWasReach = false;
    GameManager::get().characters.front()->SetFollowTarget(GameManager::get().players.front().get());
    for (auto& p : GameManager::get().players) {
        p->SetControlManager(InputManager(gameEventBus, window));
    }
    for (auto& a : GameManager::get().actorsById) {
        a.second->Init(gameEventBus, m_physicsWorld->GetBodyInterface());
    }
    gameEventBus->SubscribeToEvent<KeyPressedEvent>(this, &Game::HandlePauseEvent);
}
