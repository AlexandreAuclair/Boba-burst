// ======================================================
// UI COLOR
// ======================================================
// Représente une image à afficher dans l'interface

#pragma once

#include <stdint.h>

// Classe qui servira à spécifier la couleur du texte affiché
class UIColor {
    private : 
    uint8_t m_rouge{255};
    uint8_t m_vert{255};
    uint8_t m_bleu{255};
    uint8_t m_alpha{255};

    public : 
    UIColor() = default;
    UIColor(uint8_t rouge, uint8_t vert, uint8_t bleu, uint8_t alpha = 255) : m_rouge{rouge}, m_vert{vert}, m_bleu{bleu}, m_alpha{alpha}{}

    // GETTER si on a besoin
    uint8_t GetRed() const { return m_rouge; }
    uint8_t GetGreen() const { return m_vert; }
    uint8_t GetBlue() const { return m_bleu; }
    uint8_t GetAlpha() const { return m_alpha; }
};