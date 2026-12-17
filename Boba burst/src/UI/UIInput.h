#pragma once

// Informations relatives aux entrées utilisateur
struct UIInput
{
    double mouseX{};
    double mouseY{};

    int windowWidth{};
    int windowHeight{};

    bool leftDown{};
    bool leftPressed{};
};