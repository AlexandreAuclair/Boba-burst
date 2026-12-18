#include "bb_game.h"

#include <cstdint>
#include <iostream>
#include <memory>

#include <filesystem>
#include <iostream>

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
    gameEventBus(std::make_unique<EventBus>()),
    m_audioManager{AudioManager::GetInstance()}             // Test audio Manager
{
    Logger::Init("log.txt");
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
    window = glfwCreateWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Boba Burst", nullptr, nullptr);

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
    // Autoriser le mouvement brut pour la caméra lorsque le curseur est capturé.
    if (glfwRawMouseMotionSupported())
    {
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }

    // Test audioManager load de son
    ////////////////////////////////
    
    // Sorte de sécurité qui sortira au premier close guard (voir si j'enlève)
    if (!m_audioManager.Initialize())
    {
    Logger::Err("Failed to initialize AudioManager.");
    return false;
    }

    // Précharger effets sononores

    bool res2 = m_audioManager.LoadSound(
        "congrats",
        "assets/audio/sfx/its-almost-scary-how-good-i-am.mp3",
        AudioManager::SoundCategory::SFX
    );

    bool res3 = m_audioManager.LoadSound(
        "dash",
        "assets/audio/sfx/dash.wav",
        AudioManager::SoundCategory::SFX
    );

    bool res4 = m_audioManager.LoadSound(
        "bonk",
        "assets/audio/sfx/bonk8bit.wav",
        AudioManager::SoundCategory::SFX
    );

    bool res5 = m_audioManager.LoadSound(
        "boost",
        "assets/audio/sfx/boost8bit.wav",
        AudioManager::SoundCategory::SFX
    );

    bool res6 = m_audioManager.LoadSound(
        "dropLiquid",
        "assets/audio/sfx/drop-in-liquid.wav",
        AudioManager::SoundCategory::SFX
    );

    if(!res2 || !res3 || !res4 || !res5 || !res6 ){
        Logger::Err("Failed to load audio assets.");
        m_audioManager.Shutdown();
        return false;
    }

    // Configuration des volumes
    m_audioManager.SetMasterVolume(0.8f);
    m_audioManager.SetMusicVolume(0.3f);

    //Lancer de la musique
   if(!m_audioManager.PlayMusic("assets/audio/music/menu_music.mp3")){
    Logger::Err("Problème pour jouer la musique");
    m_audioManager.Shutdown();
    return false;
   }
   
   // Tout s'est bien passé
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

    // Test AudioManager
    m_audioManager.Shutdown();

    if (window)
    {
        glfwDestroyWindow(window);
        window = nullptr;
    }

    glfwTerminate();
    // Logger::Shutdown();              // On tue le logger avant d'appeler le destructeur qui s'en sert (pas logique)
}

// ============================================================================
// Préparation de la scène et des abonnements aux événements
// ============================================================================

void Game::Setup() {
    // Créer le bus d'événements et le monde physique
    gameEventBus->Reset();
    m_physicsWorld = std::make_unique<PhysicsWorld>(gameEventBus);
    m_uiManager.SubscribeToEvent(gameEventBus);
    // Appeler le level Loader
    if(!levelLoader.LoadLevel("level3.json")){
        Logger::Err("Could not load level1.json");
        isRunning = false;
        return;
    }
    Logger::Log("level successfully loaded");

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

    // On s'abonne au bus pour recevoir des evenements
    m_audioManager.RegisterEvents(*gameEventBus);
    //gameEventBus->SubscribeToEvent<KeyPressedEvent>(&m_audioManager, &AudioManager::LaunchsfxSound);
    ////////////////////////////////////////////

    //GameManager::get().players.back()->Init(gameEventBus, window, m_physicsWorld->GetBodyInterface());
    gameEventBus->SubscribeToEvent<KeyPressedEvent>(this, &Game::HandlePauseEvent);
    GameManager::get().characters.front()->SetFollowTarget(GameManager::get().players.front().get());
    for (auto& p : GameManager::get().players) {
        p->SetControlManager(InputManager(gameEventBus, window));
    }

    Logger::Log("Setup : actorsById.size() = " + std::to_string(GameManager::get().actorsById.size()));
    auto& gm = GameManager::get();
    for (auto &a : GameManager::get().actorsById) {
        a.second->Init(gameEventBus, m_physicsWorld->GetBodyInterface());
    }
    
    // ======================== 11/12/26 ======
    // Enregistrement des corps dont PhysicsWorld doit suivre le repère de piste
    for (auto& p : GameManager::get().players) {
        m_physicsWorld->TrackBody(p->GetBodyID());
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
                // Sécurité pour remettre timer à 0 quand on lance la course
                ResetHUD();

                //Lancer de la musique
                if(!m_audioManager.PlayMusic("assets/audio/music/gameplay_music.mp3")){
                    Logger::Err("Problème pour jouer la musique");
                    m_audioManager.Shutdown();
                }

                // Lancer machine à état vers Playing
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

            if(!m_audioManager.PlayMusic("assets/audio/music/menu_music.mp3")){
                Logger::Err("Problème pour jouer la musique");
                m_audioManager.Shutdown();
                }

            stateMachine.TriggerBackToMenu();

            ResetHUD();
            RestartGame();

            break;


        // ==================================================
        // RECOMMENCER LA PARTIE
        // ==================================================

        case UIAction::RESTART:

            std::cout << "Action : RESTART\n";

            // Essai pour recommencer
            ResetHUD();
            RestartGame();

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
        m_physicsWorld->UpdateEvent(gameEventBus);

        auto& gm = GameManager::get();
        for (auto &a : GameManager::get().actorsById) {
            a.second->UpdateFromPhysics(m_physicsWorld->GetBodyInterface());
            a.second->Update(dt);
            // ==== Traitement des effets (au niveau du character) ===
            if (auto* c = dynamic_cast<Character*>(a.second))  {  // joueurs (et bots en théorie..)
                c->UpdateEffects(dt);  
            }
        }
        
        // Vérifier si un joueur est passé sous le Y de l'objet goal
        if (gm.goal && !gm.players.empty())
        {
            const float goalY = gm.goal->GetTransform().position.y + (gm.goal->mesh->localBounds.min.y * gm.goal->GetTransform().scale.y);
            for (const auto& p : gm.players)
            {
                if (p && p->GetTransform().position.y < goalY)
                {
                    RestartGame();
                    break;
                }
                std::vector<CameraObstacle> obstacles;
                auto addActors = [&](const auto &actors)
                {
                    for (const auto &actor : actors)
                    {
                        if (!actor || !actor->mesh)
                            continue;

                        const glm::vec3 &bMin = actor->mesh->localBounds.min;
                        const glm::vec3 &bMax = actor->mesh->localBounds.max;
                        const glm::vec3 scale = actor->GetTransform().scale;

                        glm::vec3 localCenter = 0.5f * (bMin + bMax);
                        glm::vec3 worldCenter = actor->GetTransform().position + (localCenter * scale);
                        glm::vec3 worldSize = glm::abs((bMax - bMin) * scale);
                        float radius = 0.5f * glm::max(worldSize.x, glm::max(worldSize.y, worldSize.z));

                        obstacles.push_back({worldCenter, radius});
                    }
                };

                // 1. Obstacles / objets -> rétraction de distance vers le joueur
                addActors(gm.obstacles);
                p->cam.CheckForCollisionWithLevel(obstacles);

                std::vector<CameraObstacle> tunnelObstacles;
                auto itPaille = gm.actorsById.find(11);
                if (itPaille != gm.actorsById.end() && itPaille->second && itPaille->second->mesh)
                {
                    const auto& paille = itPaille->second;
                    const auto& tr = paille->GetTransform();

                    glm::mat4 worldMat(1.0f);
                    worldMat = glm::translate(worldMat, tr.position);
                    worldMat = glm::rotate(worldMat, glm::radians(tr.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
                    worldMat = glm::rotate(worldMat, glm::radians(tr.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
                    worldMat = glm::rotate(worldMat, glm::radians(tr.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
                    worldMat = glm::scale(worldMat, tr.scale);

                    AABB worldBounds = AABB::TransformBounds(paille->mesh->localBounds, worldMat);
                    glm::vec3 worldCenter = 0.5f * (worldBounds.min + worldBounds.max);
                    glm::vec3 worldSize = worldBounds.max - worldBounds.min;
                    float radius = 0.5f * glm::max(worldSize.x, glm::max(worldSize.y, worldSize.z));

                    tunnelObstacles.push_back({worldCenter, radius});
                }

                p->cam.AdjustAngleForTrack(tunnelObstacles, static_cast<float>(dt));

            }
        }
        
        // Actualiser le HUD une fois tous les acteurs mis à jour
        UpdateHUD(dt);
        break;
    }

    case GameState::Pause:
        // Ne pas avancer la physique ni le gameplay pendant la pause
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

void Game::UpdateHUD(double dt){

    // Si c'est pas le HUD, on ne met pas à jour
    if(GetActiveUIScreen() != UIScreen::HUD){
        return;
    }            
    auto& gm = GameManager::get();

    // ==================================================
    // 1. ACTUALISER CHRONOMETRE
    // ==================================================

    temps_course += dt;

    m_uiManager.SetRaceTime(temps_course);

    // ==================================================
    // 2. VITESSE DU JOUEUR
    // ==================================================

    if (!gm.players.empty() && gm.players.front())
    {
        const auto& player = gm.players.front();

        m_uiManager.SetPlayerSpeed(player->vitesse);
    }

    // ==================================================
    // 3. ANIMATION DE LA ROULETTE (Je complète ma fonction juste après ^^ => Faut pas oublier Ugo ^^)
    // ==================================================

    m_uiManager.UpdateHUD(dt);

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
    stateMachine.TriggerResume();

    gameEventBus->EmitEvent<PauseEvent>(false);
    GameManager::get().FreeThisBitch();

    gameEventBus->Reset();
    m_physicsWorld = std::make_unique<PhysicsWorld>(gameEventBus);
    m_uiManager.SubscribeToEvent(gameEventBus);
    // Appeler le level Loader
    if (!levelLoader.LoadLevel("level3Restart.json")) {
        Logger::Err("Could not load level3Restart.json");
        isRunning = false;
        return;
    }
    GameManager::get().goal->goalWasReach = false;
    GameManager::get().characters.front()->SetFollowTarget(GameManager::get().players.front().get());
    for (auto& p : GameManager::get().players) {
        p->SetControlManager(InputManager(gameEventBus, window));
    }
    for (auto& a : GameManager::get().actorsById) {
        a.second->Init(gameEventBus, m_physicsWorld->GetBodyInterface());
    }
    gameEventBus->SubscribeToEvent<KeyPressedEvent>(this, &Game::HandlePauseEvent);
    // Enregistrement des corps dont PhysicsWorld doit suivre le repère de piste
    for (auto& p : GameManager::get().players) {
        m_physicsWorld->TrackBody(p->GetBodyID());
    }
    Logger::Log("Allo");
}


// Fonction pour reset tout le HUD =>  A appeler au restart d'une game
void Game::ResetHUD(){
    
    // Remettre temps à 0 et le texte aussi
    temps_course = 0.0;
    m_uiManager.SetRaceTime(0.0);

    // Remettre affichage vitesse joueur à 0
    m_uiManager.SetPlayerSpeed(0.0);
    UseObjectEvent event = {3,BonusObjectsType::BOOST};

    m_uiManager.ClearRoulette(event);
}