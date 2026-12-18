#include "bb_gameState.h"

GameStateMachine::GameStateMachine() : currentState(GameState::Menu) {}

GameState GameStateMachine::GetCurrentState() const
{
    return currentState;
}

// ==================================================
// DEMARRAGE DE LA PARTIE
// ==================================================
void GameStateMachine::TriggerPlay()
{
    if (currentState == GameState::Menu)
    {
        ChangeState(GameState::Playing);
    }
}

// ==================================================
// OPTIONS
// ==================================================
void GameStateMachine::TriggerOption()
{
    if (currentState == GameState::Menu || currentState == GameState::Pause)
    {
        m_previousState = currentState; // Mémoriser l'état depuis lequel on ouvre les options

        ChangeState(GameState::Option);
    }
}

void GameStateMachine::TriggerBack()
{
    if (currentState == GameState::Option)
    {

        // Revenir à l'état qu'on avait enregistré car ça peut être depuis le menu ou le jeu ^^
        ChangeState(m_previousState);
    }
}

// ==================================================
// FERMETURE DU JEU
// ==================================================

void GameStateMachine::TriggerQuit()
{
    if (currentState != GameState::Quitting)
    {
        ChangeState(GameState::Quitting);
    }
}

// ==================================================
// METTRE EN PAUSE ET REPRISE
// ==================================================
void GameStateMachine::TriggerPause()
{
    if (currentState == GameState::Playing)
    {
        ChangeState(GameState::Pause);
    }
}

void GameStateMachine::TriggerResume()
{
    if (currentState == GameState::Pause)
    {
        ChangeState(GameState::Playing);
    }
}

// ==================================================
// FIN DE PARTIE ET REDEMARRAGE
// ==================================================
void GameStateMachine::TriggerGameOver()
{
    if (currentState == GameState::Playing)
    {
        ChangeState(GameState::GameOver);
    }
}

void GameStateMachine::TriggerRestart()
{
    if (currentState == GameState::GameOver)
    {
        ChangeState(GameState::Playing);
    }
}

// ==================================================
// RETOUR AU MENU PRINCIPAL
// ==================================================
void GameStateMachine::TriggerBackToMenu()
{
    // On peut revenir au menu principal de ces 4 endroits
    if (currentState == GameState::Option ||
        currentState == GameState::Pause ||
        currentState == GameState::GameOver ||
        currentState == GameState::Playing)
    {
        ChangeState(GameState::Menu);
    }
}