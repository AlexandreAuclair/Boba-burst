#pragma once

#include "Elements/UIButton.h"

namespace UIStyles
{
    // Bouton vert
    inline const UIButtonStyle Green{
        UIColor{46, 170, 100},    // Normal
        UIColor{75, 205, 130},    // Survol
        UIColor{30, 125, 75},     // Pression
        UIColor{120, 120, 120},   // Désactivé
        UIColor{255, 255, 255}    // Texte
    };

    // Bouton rouge
    inline const UIButtonStyle Red{
        UIColor{210, 60, 80},
        UIColor{245, 90, 110},
        UIColor{165, 35, 55},
        UIColor{120, 120, 120},
        UIColor{255, 255, 255}
    };

    // Bouton violet
    inline const UIButtonStyle Purple{
        UIColor{135, 75, 195},
        UIColor{170, 105, 230},
        UIColor{100, 45, 155},
        UIColor{120, 120, 120},
        UIColor{255, 255, 255}
    };

    // Bouton caramel
    inline const UIButtonStyle Caramel{
        UIColor{235, 155, 65},
        UIColor{255, 190, 100},
        UIColor{195, 115, 35},
        UIColor{120, 120, 120},
        UIColor{65, 30, 15}
    };

    // Bouton bleu par défaut
    inline const UIButtonStyle Blue{};
}