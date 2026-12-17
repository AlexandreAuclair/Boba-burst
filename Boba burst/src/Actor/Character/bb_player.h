#pragma once

#include "bb_character.h"

#include "bb_inputManager.h"
#include "../../EventBus/bb_eventBus.h"
#include "../../Game/bb_camera.h"
#include "../Object/ObjectTypes.h"
#include "../../Events/bb_boiteCollisionEvent.h" // peut-être à inclure ailleurs je retrouvais plus où vous avez include les KeyPressedEvent lol
#include "../../Events/bb_useObjectEvent.h"      // idem
#include "../../Events/bb_gameTraumaEvent.h"


#include <optional>

class Player : public Character
{
public:
    Player();
    Player(int id_, Transform t_, Camera cam_);
    ~Player();

    void UpdateFromPhysics(const JPH::BodyInterface &bodyInterface) override final;

private:
    JPH::BodyID InitPhysics(JPH::BodyInterface &bodyInterface) override final;

    /// @brief Accuser de réception d'un événement de la touche flèche gauche. Inputs vers Update
    bool leftKeyPressThisFrame = false;
    /// @brief Accuser de réception d'un événement de la touche flèche gauche. Inputs vers Update
    bool RightKeyPressThisFrame = false;
    void HandlePauseEvent(PauseEvent &event);
    /// @brief Killswitch quand le joueur ne doit pas déagir aux événements d'entrée
    bool isIgnoringInputs = false;

    /// @brief Traitement de l'evenement collision avec boite, qui fournit le nouvel objet qui pourrait être stocké
    /// @param event Evenement à traiter
    void TraiterBoite(BoiteCollisionEvent &event);

    /// @brief Callback à appeler quand on utilise un objet (== quand on appuie sur la touche espace)
    void UseObject();

    /// @brief Reçois l'événement pour ajouter du trauma à la suite d'un impacte par le joueur. Trauma = Camera shake.
    /// @param event Valeur float de trauma à ajouter.
    void HandleTraumaEvent(GameTraumaEvent &event);

public:
    void SetControlManager(const InputManager &inputM) { controlManager = inputM; }
    void Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface &bodyInterface) override final;
    void Input(KeyPressedEvent &event);
    void Update(float dt) override final;
    void Render(float dt) override final;
    void onCollision(CollisionEvent& event) override;

    InputManager controlManager;
    //std::unique_ptr<EventBus> *busPtr;
    Camera cam;
    std::optional<BonusObjectsType> bonusObject;
    // bool estInvincible = false; // finalement je stockerai ailleurs ces stats
    // Pour Ugo
    //float vitesse ; // norme de la vitesse, à update avec updateFromPhysics. EN m/s !!! Déclaré dans Character
    float trauma{0.0f};
    float traumaDecay{0.5f};
};
