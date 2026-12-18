#include "UIManager.h"
#include "UILayout.h"
#include "Elements/UIImage.h"
#include "Elements/UIText.h"
#include "Elements/UIButton.h"

#include "../Game/bb_gameManager.h"
#include "UIStyles.h"

#include <iostream>
#include <utility>
#include <sstream>
#include <iomanip>
#include <cmath>

// ==================================================
// INITIALISATION
// ==================================================

bool UIManager::Initialize()
{
    // Eviter de construire plusieurs fois les écrans
    if (m_initialized)
        return true;

    // Charger les informations typographiques
    if (!m_verdanaFont.Load(
        "assets/fonts/verdana_police.fnt",
        "verdana"))
    {
        std::cerr << "UIManager : police introuvable\n";
        return false;
    }

    // Construire les différents écrans (ajouter une fonction de création si on veut en avoir plus)
    CreateMainMenuScreen();
    CreateOptionsScreen();
    CreateHUDScreen();
    CreatePauseScreen();
    CreateVictoryScreen();
    CreateGameOverScreen();

    m_initialized = true;

    std::cout << "UIManager initialise !\n";

    return true;
}


// ==================================================
// GESTION DES ELEMENTS
// ==================================================

// Ajouter un élément à un écran spécifique
void UIManager::AddElement(
    UIScreen screen,
    std::unique_ptr<UIElement> element)
{
    if (!element)
        return;

    // Transfert de propriété au manager (move élément car transfert propriété)
    m_screens[screen].push_back(std::move(element));
}


// Permet d'avoir la liste des éléments composant un écran
const UIManager::ElementList&
UIManager::GetElements(UIScreen screen) const
{
    const auto it = m_screens.find(screen);

    // L'écran existe.
    if (it != m_screens.end())
    {
        return it->second;
    }

    // Aucun élément associé à cet écran.
    static const ElementList empty{};

    return empty;
}


// ==================================================
// CONSTRUCTION DES ECRANS
// ==================================================

/// @brief Créer l'écran sur lequel on ouvre le logiciel (l'écran principal)
void UIManager::CreateMainMenuScreen()
{
    // Type de l'écran   
 const UIScreen screen = UIScreen::MainMenu;

    // Etape 1 : Background du menu 
    AddBackground(screen, "bg_main");

    // Titre texte => Remplacer par logo plus tard
    AddElement(
        screen,
        std::make_unique<UIText>(
            "main_title",
            UIRect{710, 80, 500, 150},
            "BOBA BURST",
            m_verdanaFont,
            96.0f
        )
    );

    // Bouton JOUER
    AddButton(
        screen, "play",
        {660, 320, 600, 140},
        "Jouer", UIAction::PLAY, 64.0f, UIStyles::Green
    );

    // Bouton OPTIONS
    AddButton(
        screen, "options",
        {660, 510, 600, 140},
        "Options", UIAction::OPTIONS, 64.0f, UIStyles::Purple
    );

    // Bouton Quitter
    AddButton(
        screen, "quit",
        {660, 700, 600, 140},
        "Quitter", UIAction::QUIT, 64.0f, UIStyles::Red
    );
}

/// @brief Créer l'écran pour les options
void UIManager::CreateOptionsScreen()
{
    const UIScreen screen = UIScreen::Options;

    // Etape 1 : Background du menu 
    AddBackground(screen, "bg_options");


    // Etape 2 : Ajouter les éléments
    AddElement(
        screen,
        std::make_unique<UIText>(
            "options_title",
            UIRect{750, 100, 250, 120},
            "OPTIONS",
            m_verdanaFont,
            96.0f
        )
    );

    // Bouton retour en arrière
    AddButton(
        screen, "back",
        {660, 800, 600, 140},
        "Back", UIAction::BACK, 64.0f, UIStyles::Blue
    );

}

/// @brief Créer le HUD screen du joueur pendant la partie
void UIManager::CreateHUDScreen()
{
    // Chronomètre, vitesse, roulette...
    const UIScreen screen = UIScreen::HUD;

    // ==================================================
    // ROULETTE D'OBJETS
    // ==================================================
    auto timer = std::make_unique<UIText>("timer",
    UIRect{800,5,300,50},
    "Timer : 0:00", 
    m_verdanaFont, 64.0f,
    UIColor{255,0,0});

    // Récupérer l'adresse de l'objet du unique_ptr, on pourra agir dessus plus tard à travers lui
    m_raceTimerLabel = timer.get();

    // Transférer la propriété de l'élément au UIManager
    AddElement(
        UIScreen::HUD,
        std::move(timer)
    );

    // ==================================================
    // VITESSE
    // ==================================================

    auto vitesse = std::make_unique<UIText>("speed",
    UIRect{1400,1000,100,100},
    "Speed : 0 km/h", 
    m_verdanaFont, 64.0f,
    UIColor{255,255,255});

    m_speedLabel = vitesse.get();

    // Transférer la propriété de l'élément au UIManager
    AddElement(
        UIScreen::HUD,
        std::move(vitesse)
    );


    // ==================================================
    // ROULETTE D'OBJETS
    // ==================================================

    auto roulette = std::make_unique<UIRoulette>(
        "item_roulette",
        UIRect{1650, 30, 180, 180},
        std::vector<std::string>{
            "honey",
            "chocolate",
            "star",
            "rocket"
        }
    );

    // Conserver un accès direct à la roulette
    m_rouletteLabel = roulette.get();

    // Transférer sa propriété au UIManager
    AddElement(screen, std::move(roulette));

}


// A chaque fois qu'on fait un addElement, on prend de la place sur le tas
// Lorsque le UIManager sera détruit, ils seront détruit automatiquement (pas de delete manuel à faire)
void UIManager::CreatePauseScreen()
{
    // Type de l'écran   
    const UIScreen screen = UIScreen::Pause;
    
    // Etape 1 : Background du menu 
    AddBackground(screen, "bg_pause");
    
    // Titre UI
    AddElement(
        screen,
        std::make_unique<UIText>(
            "pause_title",
            UIRect{800, 80, 200, 150},
            "PAUSE",
            m_verdanaFont,
            96.0f
        )
    );

    // Mes boutons de l'UI
    AddButton(
        screen, "resume",
        {660, 240, 600, 110},
        "Resume", UIAction::RESUME, 64.0f, UIStyles::Green
    );

    AddButton(
        screen, "restart",
        {660, 380, 600, 110},
        "Restart", UIAction::RESTART, 64.0f, UIStyles::Caramel
    );

    AddButton(
        screen, "options",
        {660, 520, 600, 110},
        "Options", UIAction::OPTIONS, 64.0f, UIStyles::Purple
    );

    AddButton(
        screen, "main_menu",
        {660, 660, 600, 110},
        "Main menu", UIAction::MAIN_MENU, 64.0f, UIStyles::Blue
    );

}


/// @brief Créer le victory screen du joueur
void UIManager::CreateVictoryScreen()
{
    const UIScreen screen = UIScreen::Victory;

    // Etape 1 : Background du menu 
    AddBackground(screen, "bg_victory");

    AddElement(
        screen,
        std::make_unique<UIText>(
            "victory_title",
            UIRect{800, 80, 200, 150},
            "VICTOIRE !",
            m_verdanaFont,
            100.0f
        )
    );

    AddButton(
        screen, "restart",
        {660, 400, 600, 140},
        "Restart", UIAction::RESTART, 64.0f, UIStyles::Caramel
    );

    AddButton(
        screen, "main_menu",
        {660, 590, 600, 140},
        "Main menu", UIAction::MAIN_MENU, 64.0f, UIStyles::Caramel
    );

    AddButton(
        screen, "quit",
        {660, 780, 600, 140},
        "Quit", UIAction::QUIT, 64.0f, UIStyles::Red
    );
}

void UIManager::CreateGameOverScreen()
{
    // A compléter si besoin
}



/// @brief Créer un bouton facilement 
/// @param screen Ecran dans lequel on veut l'ajouter
/// @param id Identifiant de l'élément UI
/// @param rect Dimensions et position
/// @param text Texte dans le bouton
/// @param action Action associée au bouton
/// @param fontSize Taille du texte dans le bouton
void UIManager::AddButton(
    UIScreen screen,
    const std::string& id,
    const UIRect& rect,
    const std::string& text,
    UIAction action,
    float fontSize,
    const UIButtonStyle& style)
{
    auto button = std::make_unique<UIButton>(
        id,
        rect,
        "button_bg",
        text,
        m_verdanaFont,
        fontSize
    );

    button->SetStyle(style);
    button->SetAction(action);

    AddElement(screen, std::move(button));
}

/// @brief Créer un background facilement pour un écran
/// @param screen Ecran dans lequel on veut l'ajouter
/// @param textureId Identifiant de la texture à afficher
void UIManager::AddBackground(UIScreen screen, const std::string& textureId)
{
        AddElement(
        screen,
        std::make_unique<UIImage>(
            "background",
            UIRect{0, 0, 1920, 1080},
            textureId
        )
    );
}

/// @brief Mettre à jour le timer sur l'écran 
/// @param elapsedTime Temps passé dans la course depuis le début
void UIManager::SetRaceTime(double elapsedTime){

        // Sécurité : si on a rien on ne le fait pas
        if(!m_raceTimerLabel){
            return;
        }

        int totalSecondsRace = static_cast<int>(elapsedTime);

        // Récupérer minutes & secondes
        const int minutes = totalSecondsRace / 60;
        const int secondes = totalSecondsRace % 60;
        
        std::ostringstream stream;

        // Construire ma chaîne : forme 00:00
        stream << "Timer : " << std::setfill('0') << std::setw(2) << minutes << ":" << std::setw(2) << secondes;

        // Convertir en string pour affichage
        std::string chronometre = stream.str();

        // Set le texte avec la valeur
        if(m_raceTimerLabel->GetText() != chronometre){
            m_raceTimerLabel->SetText(chronometre);
        }
}

/// @brief Met à jour la vitesse sur le HUD avec la valeur obtenue depuis Jolt
/// @param speedM_S Vitesse en M/s obtenue depuis Jolt
void UIManager::SetPlayerSpeed(float speedM_S){
    
    // Si on a rien, on ne fait rien (sécurité)
    if(!m_speedLabel){
        return;
    }

    // Convertir m/s en km/h => faire X3.6
    const int speedKM_H = static_cast<int>(std::round(speedM_S * 3.6));

    // Si la vitesse ne change pas, autant ne rien réécrire
    if(speedKM_H == m_lastDisplayedSpeed){
        return;
    }

    // On enregistre la valeur
    m_lastDisplayedSpeed = speedKM_H;

    // Mettre à jour le texte affiché
    m_speedLabel->SetText("Speed : " + std::to_string(speedKM_H) + " Km/h");
}

// ==================================================
// Mettre à jour l'UI screen en fct des inputs
// ==================================================
UIAction UIManager::Update(
    UIScreen screen,
    const UIInput& input,
    std::uint32_t framebufferWidth,
    std::uint32_t framebufferHeight)
{
    // ==================================================
    // 1. VERIFIER LES DIMENSIONS
    // ==================================================

    if (input.windowWidth <= 0 ||
        input.windowHeight <= 0 ||
        framebufferWidth == 0 ||
        framebufferHeight == 0)
    {
        ResetInteractions();

        return UIAction::NONE;
    }


    // ==================================================
    // 2. DETECTER UN CHANGEMENT D'ECRAN
    // ==================================================

    if (!m_lastScreen.has_value() ||
        m_lastScreen.value() != screen)
    {
        ResetInteractions();

        m_lastScreen = screen;

        // Ignorer les clics pendant la transition.
        return UIAction::NONE;
    }


    // ==================================================
    // 3. CONVERTIR LES COORDONNEES DE LA SOURIS
    // ==================================================

    const UIPoint mouse = CalculateCanvasMousePosition(
        input,
        framebufferWidth,
        framebufferHeight
    );


    // ==================================================
    // 4. RECUPERER LES ELEMENTS DE L'ECRAN
    // ==================================================

    const auto& elements = GetElements(screen);

    UIAction action = UIAction::NONE;


    // ==================================================
    // 5. ACTUALISER LES BOUTONS
    // ==================================================

    for (const auto& element : elements)
    {
        // Vérifier si l'élément est un bouton (dynamic_cast à vérifier car j'ai du mal à le comprendre)
        auto* button = dynamic_cast<UIButton*>(
            element.get()
        );

        if (!button)
            continue;

        // Actualiser son état et détecter le clic
        if (button->Update(
            mouse.x,
            mouse.y,
            input.leftDown,
            input.leftPressed))
        {
            // Ne retenir qu'une action par frame
            if (action == UIAction::NONE)
                action = button->GetAction();
        }
    }

    return action;
}


//Fonction de sécurité qui garantit que les interactions commencées dans un écran 
// ne se poursuivent pas involontairement lorsqu'on change d'interface !!! 
// Réinitialise l'ensemble des boutons lors d'un changement d'écran
void UIManager::ResetInteractions()
{
    for (auto& [screen, elements] : m_screens)
    {
        for (auto& element : elements)
        {
            auto* button = dynamic_cast<UIButton*>(
                element.get()
            );

            if (button)
                button->CancelInteraction();
        }
    }

    m_lastScreen.reset();
}


void UIManager::StartRoulette(BoiteCollisionEvent& event)
{
    if(!GameManager::get().players.front()->bonusObject.has_value() && event.idJoueur == GameManager::get().players.front()->getId()){
        const std::string id = "rocket";
        if (m_rouletteLabel)
            m_rouletteLabel->Start(id);
    }

    
}


void UIManager::UpdateHUD(double dt)
{
    if (m_rouletteLabel)
        m_rouletteLabel->Update(dt);
}


void UIManager::ClearRoulette(UseObjectEvent& )
{
    if (m_rouletteLabel)
        m_rouletteLabel->Clear();
}

void UIManager::SubscribeToEvent(std::unique_ptr<EventBus>& eventBus){
    eventBus->SubscribeToEvent<BoiteCollisionEvent>(this, &UIManager::StartRoulette);
    eventBus->SubscribeToEvent<UseObjectEvent>(this, &UIManager::ClearRoulette);
}