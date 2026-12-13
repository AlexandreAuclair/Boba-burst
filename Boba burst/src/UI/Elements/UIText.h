// ======================================================
// UI TEXT
// ======================================================
// Représente une image à afficher dans l'interface
// 

#pragma once


// Sert afin de pouvoir hériter
#include "UIElement.h"


class UIText : public UIElement {


    public : 

    // ==================================================
    // CONSTRUCTION
    // ==================================================
    UIText();


    // ==================================================
    // MEMBRES SPECIFIQUES A UNE IMAGE
    // ==================================================
    
    int m_nbCaracteres{};    // Nb de caractères de la chaîne (servira au moment de créer N quads et d'échantillonner les caractères dessus)
    
    Color m_color;          // Couleur du texte pour affichage

    std::string m_text;

};