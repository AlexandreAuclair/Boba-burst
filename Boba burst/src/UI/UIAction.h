#pragma once

// Classe action associée aux boutons => Action qu'ils pourront activer

enum class UIAction {
	NONE,
	PLAY,						// Lancer le jeu
	RESUME,						// Continuer la partie (menu pause)
	RESTART,					// Recommencer la partie
	OPTIONS,					// Ouvrir l'UI des options
	BACK,						// Retour en arrière
	MAIN_MENU,					// Afficher UI Main menu (à préciser)
	QUIT						// Quitter le jeu
};
