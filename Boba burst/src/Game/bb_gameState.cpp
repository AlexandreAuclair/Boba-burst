#include "bb_gameState.h"

GameStateMachine::GameStateMachine() : currentState(GameState::Menu){}

GameState GameStateMachine::GetCurrentState() const {
    return currentState; 
}


// ==================================================
// DEMARRAGE DE LA PARTIE
// ==================================================
void GameStateMachine::TriggerPlay() {
    if (currentState == GameState::Menu) {
        ChangeState(GameState::Playing);
        Logger::Log("Game state is now playing");
    }
}



// ==================================================
// OPTIONS
// ==================================================
void GameStateMachine::TriggerOption() {
    if (currentState == GameState::Menu || currentState == GameState::Pause) {
        m_previousState = currentState;       // Mémoriser l'état depuis lequel on ouvre les options
        
        ChangeState(GameState::Option);
        Logger::Log("Game state is now Option");
    }
}

void GameStateMachine::TriggerBack(){
    if(currentState == GameState::Option){
        
        // Revenir à l'état qu'on avait enregistré car ça peut être depuis le menu ou le jeu ^^
        ChangeState(m_previousState);
        Logger::Log("Returning to the previous game state");
    }
}


// ==================================================
// FERMETURE DU JEU
// ==================================================

void GameStateMachine::TriggerQuit() {
    if (currentState != GameState::Quitting) {
        ChangeState(GameState::Quitting);
        Logger::Log("Game state is now Qutting");
    }
}


// ==================================================
// METTRE EN PAUSE ET REPRISE
// ==================================================
void GameStateMachine::TriggerPause() {
    if (currentState == GameState::Playing) {
        ChangeState(GameState::Pause);
        Logger::Log("Game state is now Pause");
    }
}

void GameStateMachine::TriggerResume() {
    if (currentState == GameState::Pause) {
        ChangeState(GameState::Playing);
        Logger::Log("Game state is now playing");
    }
}



// ==================================================
// FIN DE PARTIE ET REDEMARRAGE
// ==================================================
void GameStateMachine::TriggerGameOver() {
    if (currentState == GameState::Playing) {
        ChangeState(GameState::GameOver);
        Logger::Log("Game state is now Game Over");
    }
}


void GameStateMachine::TriggerRestart() {
    if (currentState == GameState::GameOver) {
        ChangeState(GameState::Playing);
        Logger::Log("Game state is now playing");
    }
}


// ==================================================
// RETOUR AU MENU PRINCIPAL
// ==================================================
void GameStateMachine::TriggerBackToMenu() {
    // On peut revenir au menu principal de ces 4 endroits
    if (currentState == GameState::Option || 
        currentState == GameState::Pause || 
        currentState == GameState::GameOver ||
        currentState == GameState::Playing) {

        ChangeState(GameState::Menu);
        Logger::Log("Game state is now Menu");
    }
}