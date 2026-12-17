
#include "miniaudio.h"
#include "AudioManager.h"
#include "../Logger/Logger.h"
#include <algorithm>

// ============================================================================
// Construction et initialisation
// ============================================================================


AudioManager::AudioManager(){
    Logger::Log("AudioManager constructor called!");
    Initialize();
}

AudioManager::~AudioManager(){
    Logger::Log("AudioManager destructor called!");
    Shutdown();
}


// ============================================================================
// Initialisation
// ============================================================================

bool AudioManager::Initialize(){
    if(m_initialized){
        Logger::Log("Moteur déjà initialise");
        return true;
    }
   
    // Initialisation du moteur (mise en route en gros)
    if(ma_engine_init(nullptr, &m_engine) != MA_SUCCESS){
        Logger::Err("Echec initialisation moteur audio");
        return false;
    }

    // Collection temporaire des adresses des groupes
    ma_sound_group* groups[] = {
        &m_musicGroup,
        &m_sfxGroup,
        &m_uiGroup
    };

    // Initialisation des trois groupes
    for (int i = 0; i < 3; ++i) {

        if (ma_sound_group_init(&m_engine,
            MA_SOUND_FLAG_NO_SPATIALIZATION,
            nullptr,
            groups[i]
            ) 
            != MA_SUCCESS) {

            // Libération des groupes déjà initialisés
            for (int j = i - 1; j >= 0; --j) {
                ma_sound_group_uninit(groups[j]);
            }

            // On éteint le moteur si on y arrive pas
            ma_engine_uninit(&m_engine);


            Logger::Err("Echec initialisation groupe audio");
            return false;
        }
    }

    // Tout s'est bien passé, le moteur est initialisé et on peut commencer à s'en servir
    m_initialized = true; 
    Logger::Log("Moteur audio initialisé");
    return true;     
}

void AudioManager::Shutdown(){
    // Close guard pour eviter double desinitialisation
    if(!m_initialized){
        return;
    }

    // 1. Libérer la musique
    StopMusic();

    // 2. Désinitialiser tous les effets sonores (destruction ressources internes du son)
    for(auto& sound : m_sounds){
        ma_sound_uninit(&(sound.second));
    }

    // Libération des ressources
    m_sounds.clear();

    // 3. Désinitialiser les groupes
    ma_sound_group_uninit(&m_uiGroup);
    ma_sound_group_uninit(&m_sfxGroup);
    ma_sound_group_uninit(&m_musicGroup);

    // 4. Désinitialiser le moteur
    ma_engine_uninit(&m_engine);

    m_initialized = false;
}


bool AudioManager::LoadSound(const std::string& id, const std::string& path, SoundCategory category) {

    if (!m_initialized)
        return false;

    // Création du son directement dans la map (uniquement si clé pas déjà présente)
    // Retourne pair<iterator, bool> , bool indique si insertion a réussi (false si clé existe déjà)
    auto [it, inserted] = m_sounds.try_emplace(id);

    // Identifiant déjà utilisé
    if (!inserted)
        return false;

    // Choix du groupe audio
    ma_sound_group* group = (category == SoundCategory::UI) ? &m_uiGroup: &m_sfxGroup;

    // Initialisation du son
    ma_result result = ma_sound_init_from_file(
        &m_engine,
        path.c_str(),
        MA_SOUND_FLAG_DECODE |
        MA_SOUND_FLAG_NO_SPATIALIZATION,
        group,
        nullptr,
        &it->second
    );

    if (result != MA_SUCCESS) {

        // Supprime élément si on a pas réussi à charger le son
        m_sounds.erase(it);

        Logger::Err("Echec chargement du son");
        return false;
    }

    return true;
}


void AudioManager::UnloadSound(const std::string& id){
    
    // Tester si le son est chargé avant de le supprimer
    // renvoie m_sounds.end() s'il n'existe pas dans l'unordered map
    auto it = m_sounds.find(id);

    if(it == m_sounds.end()){
        return;
    }

    ma_sound_uninit(&(it->second));
    m_sounds.erase(it);
}


bool AudioManager::PlayASound(const std::string& id){
    // Tester si moteur initialisé
    if (!m_initialized){
        return false;
    }

    // Tester qu'on a le son
    auto it = m_sounds.find(id);

    if(it == m_sounds.end()){
        Logger::Err("Son introuvable");
        return false;
    }

    // Récupérer adresse vers son de l'id
    ma_sound* sound = &(it->second);

    // Rejouer bruit collision si problème
    // Stop son, revenir au départ PUIS on le joue ^^ 
    // MA_SUCCESS vérifie que l'opération a réussi

    // Arrêter une éventuelle lecture précédente
    if (ma_sound_stop(sound) != MA_SUCCESS){
        return false;
    }

    // Revenir au début du son
    if (ma_sound_seek_to_pcm_frame(sound, 0) != MA_SUCCESS)
        return false;
    

     // Démarrer la lecture
    return ma_sound_start(sound) == MA_SUCCESS;
}


bool AudioManager::StopSound(const std::string& id){

    if (!m_initialized){
        return false;
    }

    // Trouver le son via l'ID
    auto it = m_sounds.find(id);
    
    if(it == m_sounds.end()){
        return false;
    }

    // On essaye d'arrêter le son
    return ma_sound_stop(&(it->second)) == MA_SUCCESS;
}



bool AudioManager::PlayMusic(const std::string& pathfile, bool loop){
    
    // Si moteur pas en route, sert à rien d'essayer
    if(!m_initialized){
        return false;
    }

    // On arrête une musique précédente s'il y en a déjà une qui joue
    StopMusic();

     // Initialisation du son
    ma_result result = ma_sound_init_from_file(
        &m_engine,
        pathfile.c_str(),
        MA_SOUND_FLAG_STREAM |                      // On le fait en STREAM p/r à la mémoire
        MA_SOUND_FLAG_NO_SPATIALIZATION,
        &m_musicGroup,                              // On le rattache au musique groupe
        nullptr,
        &m_music                                    //
    );

    if(result != MA_SUCCESS){
        Logger::Err("Erreur dans le chargement de la musique");
        return false;
    }

    // La musique a réussi à être chargée
    m_musicLoaded = true;

    // Configuration musique en boucle en fct du paramètre
    ma_sound_set_looping(&m_music, loop);

    // Démarrer la musique
    if(ma_sound_start(&m_music) != MA_SUCCESS){
        StopMusic();
        return false;
    }

    return true;

}


void AudioManager::StopMusic(){

    // Test si moteur initialisé, sinon cela ne sert à rien
    if (!m_initialized & !m_musicLoaded){
        return;
    }

    // Arrêter la musique jouée actuellement
    ma_sound_stop(&m_music);
    ma_sound_uninit(&m_music);

    m_musicLoaded = false;
}


// Gestion des volumes des groupes de musique
// La gestion du master impacte celle de tous les groupes
// Si vous mettez le master à 30% et SFX à 50%, vous aurez le groupe SFX qui sera à 15% du volume max (0.5 * 0.3 du master)

void AudioManager::SetMasterVolume(float volume){
    if(m_initialized){
        ma_engine_set_volume(&m_engine, std::clamp(volume, 0.0f, 1.0f));
    }
}


void AudioManager::SetMusicVolume(float volume){
    if(m_initialized){
    ma_sound_group_set_volume(&m_musicGroup, std::clamp(volume, 0.0f, 1.0f));
    }
}


void AudioManager::SetSFXVolume(float volume){
    if(m_initialized){
        ma_sound_group_set_volume(&m_sfxGroup, std::clamp(volume,0.0f, 1.0f));
    }
}


void AudioManager::SetUIVolume(float volume){
    if(m_initialized){
        ma_sound_group_set_volume(&m_uiGroup, std::clamp(volume, 0.0f, 1.0f));
    }
}

#include <iostream>
using namespace std;

///////////////////////////////
///////////////////////////////

void AudioManager::RegisterEvents(EventBus& m_eventBus){
    Logger::Log("Abonnement au bus fait");
    cout << "Adresse du bus reçu " << &m_eventBus << endl;

    m_eventBus.SubscribeToEvent<KeyPressedEvent>(this, &AudioManager::LaunchsfxSound);
}

void AudioManager::LaunchsfxSound(KeyPressedEvent& event){
    //Logger::Log("LaunchsfxSound called!");
    
    if(event.keyId != GLFW_KEY_SPACE){
        return;
    }
    
    //Logger::Log("SPACE pressed!");

    PlayASound("click");
}