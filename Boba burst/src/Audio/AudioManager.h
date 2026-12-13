/////////////////////////////////////////:
// Classe AudioManager responsable du chargement, du stockage, de la lecture et de la liberation des ressources audio
// La classe dépend de miniaudio qui est la bibliothèque audio importee dans le projet
/////////////////////////////////////////:

#pragma once

// Include du miniaudio pour avoir accès à l'API
#include  "miniaudio.h"
#include <string>
#include <unordered_map>

// Test appui touche lance son SFX
#include "../EventBus/bb_eventBus.h"
#include "../Actor/Character/bb_inputManager.h"

// Doit suivre le patter Singleton car il n'y a qu'un audio manager dans le projet en entier
class AudioManager{

    public :

    // Permet de préciser la catégorie du son qu'on joue ou charge (type lié à la classe et nécessaire à son utilisation externe)
    enum class SoundCategory {
        SFX,
        UI
    };

    private :

    // Constructeur privé
    AudioManager();               
    ~AudioManager();

    // Moteur audio
    ma_engine m_engine{};        //Gère l'ensemble de l'audio
    bool m_initialized{false};

    // Groupes audio en fonction de leur type
    ma_sound_group m_musicGroup{};             // Musiques
    ma_sound_group m_sfxGroup{};               // Effets spéciaux (p.ex quand on active le boost de vitesse ==> faire que celui-ci en premier pour tester)
    ma_sound_group m_uiGroup{};                // Son pour l'UI (p.ex quand on clique sur un bouton de l'UI)

    // Collection des effets sonores préchargés (on les a en mémoire)
    // Identifiant associé à chaque son préchargé
    // "Collision" => associé au son de collision
    // "boost" => associé au son de boost
    // "click" => associé au click de bouton pour l'UI par exemple
    std::unordered_map<std::string, ma_sound> m_sounds;


    // Musique actuellement chargée
    // Instance de lecture audio => Permet de manipuler nos fichiers audio / on va s'en servir pour lire les fichiers
    // On peut contrôler source audio associée, démarrage / arrêt, lecture en boucle ou non, le volume, ...
    ma_sound m_music{};
    bool m_musicLoaded{false};      // booléen indiquant si on a une musique chargée et prête pour m_music          

    public :

    // Singleton
    AudioManager(const AudioManager&) = delete; 
    AudioManager& operator=(const AudioManager&) = delete;

    /// @brief Getter vers le manager audio
    /// @return  Référence vers le manager audio
    static AudioManager& GetInstance() noexcept{
        // Instanciation au premier appel seulement
        static AudioManager manager;     
        return manager;
    }
    

    // Gestion du moteur

    /// @brief Alloue des ressources pour miniaudio
    /// @return Bool indiquant la reussite de l'allocation des ressources 
    /// @note Si déjà initialisé, renvoie true quand même (contrat)
    bool Initialize();

    /// @brief Libère ressources utilisees par miniaudio
    void Shutdown();

    // Gestion des effets sonores

    /// @brief Préchargement d'un son
    /// @return Booléen indiquant si le son a bien été chargé
    bool LoadSound(const std::string& id, const std::string& pathfile, SoundCategory category = SoundCategory::SFX);

    /// @brief Libère le son chargé
    void UnloadSound(const std::string& id);

    /// @brief Lance la lecture d'un son (en test)
    /// @param id identifiant du son dans l'unordered map
    bool PlayASound(const std::string& id);

    /// @brief Arrête le son 
    bool StopSound(const std::string& id);


    // Gestion de la musique 

    /// @brief Lance lecture musique en boucle
    bool PlayMusic(const std::string& pathfile, bool loop = true);

    /// @brief Arrête la musique
    void StopMusic();


    // Gestion des volumes
    
    /// @brief Gerer volume d'une catégorie de son
    /// @param volume Nouveau volume pour la catégorie
    void SetMasterVolume(float volume);
    void SetMusicVolume(float volume);
    void SetSFXVolume(float volume);
    void SetUIVolume(float volume);


    // Test pour lancer son depuis touche clavier (touche S)
    void RegisterEvents(EventBus& eventBus);
    void LaunchsfxSound(KeyPressedEvent& event);

};