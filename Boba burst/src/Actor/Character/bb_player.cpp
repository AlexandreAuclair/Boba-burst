#include "bb_player.h"
#include "../../Utilities/utilities.h"
#include "../../Game/bb_gameManager.h"
#include "../../Audio/AudioManager.h"

Player::Player() {}
Player::Player(int id_, Transform t_, Camera cam_) : Character(id_, t_)
{
    cam = Camera(cam_);
}

void Player::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    Character::Init(inputBus, bodyInterface);
    inputBus->SubscribeToEvent<KeyPressedEvent>(this, &Player::Input);
    inputBus->SubscribeToEvent<PauseEvent>(this, &Player::HandlePauseEvent);
    inputBus->SubscribeToEvent<GameTraumaEvent>(this, &Player::HandleTraumaEvent);
    inputBus->SubscribeToEvent<CollisionEvent>(this, &Player::onCollision);

    // Traitement objet
    inputBus->SubscribeToEvent<BoiteCollisionEvent>(this, &Player::TraiterBoite);

   
    bodyID = InitPhysics(bodyInterface);

    // Logger::Log("Actor id=" + std::to_string(id)
    //     + " invalide=" + std::to_string(bodyID.IsInvalid())
    //     + " ajoute=" + std::to_string(!bodyID.IsInvalid() && bodyInterface.IsAdded(bodyID))
    //     + " layer=" + std::to_string(!bodyID.IsInvalid() ? bodyInterface.GetObjectLayer(bodyID) : -1)
    //     + " actif=" + std::to_string(!bodyID.IsInvalid() && bodyInterface.IsActive(bodyID))
    //     + " pos=" + (bodyID.IsInvalid() ? std::string("-") :
    //         std::to_string(bodyInterface.GetCenterOfMassPosition(bodyID).GetX()) + ","
    //         + std::to_string(bodyInterface.GetCenterOfMassPosition(bodyID).GetY()) + ","
    //         + std::to_string(bodyInterface.GetCenterOfMassPosition(bodyID).GetZ())));

    busPtr = &inputBus;

    JPH::AABox b = bodyInterface.GetTransformedShape(bodyID).GetWorldSpaceBounds();
    Logger::Log("id=" + std::to_string(id) + " Y min/max = " + std::to_string(b.mMin.GetY()) + " / " + std::to_string(b.mMax.GetY()));
}

Player::~Player() {}

JPH::BodyID Player::InitPhysics(JPH::BodyInterface &bodyInterface)
{ // glmToJPH(transform.position)
    JPH::BodyCreationSettings sphere_settings = BodyCreationSettings(new JPH::SphereShape(0.5f), glmToJPH(transform.position), glmEulerToJPHQuat(transform.rotation), JPH::EMotionType::Dynamic, Layers::PLAYER);

    sphere_settings.mUserData = static_cast<JPH::uint64>(id);
    return bodyInterface.CreateAndAddBody(sphere_settings, JPH::EActivation::Activate);
}

void Player::UpdateFromPhysics(const JPH::BodyInterface &bodyInterface)
{
    auto pos = bodyInterface.GetPosition(this->bodyID);
    this->transform.position = glm::vec3(pos.GetX(), (pos.GetY()), pos.GetZ());

    auto rot = bodyInterface.GetRotation(this->bodyID);
    this->transform.rotation = JPHQuatToGlmEuler(rot);

    // Pour Ugo
    auto vitesse = bodyInterface.GetLinearVelocity(this->bodyID);
    this->vitesse = vitesse.Length();
    //Logger::Log("Vitesse du joueur : " + std::to_string(vitesse.Length()));
}

/// @brief Réception de l'événement de pause. Détermine si le joueur doit ignorer les entrées ou non.
/// @param event PauseEvent avec True ou False
void Player::HandlePauseEvent(PauseEvent &event)
{
    isIgnoringInputs = event.isPaused;
}

/// @brief Réception des événements d'entrée. S'il s'agit d'un entrée pour déplacer le joueur, on garde la commande en mémoire pour l'Update
/// @param event KeyPressedEvent avec la touche a traité
void Player::Input(KeyPressedEvent &event)
{
    // Ignore toute les entrées quand nous ne voulons pas que le joueur réagisse
    if (isIgnoringInputs)
    {
        return;
    }

    // Logger::Log("RECIVED KEYPRESS EVENT!");
    // Logger::Log("-------- ");
    // Logger::Log("REGISTERED KEY: " + std::to_string(event.keyId));

    if (event.keyId == GLFW_KEY_LEFT)
    {
        busPtr->get()->EmitEvent<GameMovementEvent>(this->bodyID, true, false);
        //Logger::Log("Left key pressed");
    }
    if (event.keyId == GLFW_KEY_RIGHT)
    {
        busPtr->get()->EmitEvent<GameMovementEvent>(this->bodyID, false, true);
        //Logger::Log("Right key pressed");
    }
    if (event.keyId == GLFW_MOUSE_BUTTON_LEFT)
    {
        //Logger::Log("MOUSE X POS: " + std::to_string(event.mouseXPos));
        //Logger::Log("MOUSE Y POS: " + std::to_string(event.mouseYPos));
    }

    if (event.keyId == GLFW_KEY_TAB)
    {
        cam.ToggleMode();
    }

    if (event.keyId == GLFW_KEY_SPACE)
    {
        busPtr->get()->EmitEvent<GameTraumaEvent>(1.0f);
        UseObject();
        Logger::Log("Space key pressed");
    }

    // DEBUG : simule les multiplicateurs de vitesse ( A RETIRER ) =========================================
    if (event.keyId == GLFW_KEY_B)  { // boost
        busPtr->get()->EmitEvent<SpeedModifierEvent>(this->bodyID, 1.5f);   Logger::Log("B key pressed");
    }
    if (event.keyId == GLFW_KEY_N){ 
        busPtr->get()->EmitEvent<SpeedModifierEvent>(this->bodyID, 0.5f);
        Logger::Log("N key pressed");// ralentissement
    }

    if (event.keyId == GLFW_KEY_M){ 
        busPtr->get()->EmitEvent<SpeedModifierEvent>(this->bodyID, 1.0f);  
        Logger::Log("M key pressed");
    } // retour à la normale

    //Logger::Log("-------- ");
}

void Player::TraiterBoite(BoiteCollisionEvent &event)
{
    // 2 traitements possibles :
    // A) on a déjà un objet : alors on ignore le nouvel objet
    // B) sinon : on stocke le nouvel objet (jusqu'à utilisation)

    if (bonusObject.has_value())
        return; // A)

    if (event.idJoueur != this->id)
        return; // on n'est pas le joueur concerné

    bonusObject = event.typeObject; // B)
}
// A FINIR IMPLEM - TODO
// traitement logique puis envoi de l'event
void Player::UseObject()
{
    if (!bonusObject)
        return; // le joueur n'a pas d'objet à utiliser

    // ----------- Update logique ------------
    switch (bonusObject.value()) {
        case BonusObjectsType::BOOST :        // TODO
        // Identifier sa position du joueur --> lui donner une impulsion dans le sens de marche 
            Logger::Log("boost utilisé");
            AddEffect(std::make_unique<SpeedBoostEffect>(3.0f, 1.5f));
                AudioManager::GetInstance().PlayASound("boost");
            break; 
        case BonusObjectsType::MIEL :        // TODO
        // Priorité 0 - à ne pas faire si pas bots :(
        // idée : créer une bodyConstraint avec les joueurs/bots avec lesquels on collisionne
        Logger::Log("miel utilisé");
            break; 
        case BonusObjectsType::STAR : 
            // Effet invincibilité : si joueurs/bots --> stun. Si obstacle : yeet obstacle ? ne pas être ralenti par trackObjets ?  
            //estInvincible = true; // penser à retirer l'effet au bout d'un moment (?)
            // TO MODIFY
            Logger::Log("étoile utilisée");
            break; 
        case BonusObjectsType::CHOCOLAT : 
            Logger::Log("chocolat utilisé");
            break; 
    }

    // -------------------------------------

    // Envoi de l'event d'utilisation pour UI (et autre?)
    busPtr->get()->EmitEvent<UseObjectEvent>(this->id, bonusObject.value());
    Logger::Warn("Le joueur a émis : UseObjectEvent");

    // enlever l'objet de l'inventaire du joueur
    bonusObject.reset();

    if (bonusObject.has_value())
    {
        Logger::Warn("L'objet n'a pas été vidé correctement");
    }
}

void Player::HandleTraumaEvent(GameTraumaEvent &event)
{
    trauma = std::clamp(
        trauma + event.trauma,
        0.0f,
        1.0f);
}

/// @brief Mise à jours de la position du joueur avec deltaTime selon la touche enregistrer dans Input
/// @param dt deltaTime
void Player::Update(float dt)
{
    if (!isIgnoringInputs)
    {
        const double deltaX = controlManager.GetMouseDeltaX();
        const double deltaY = controlManager.GetMouseDeltaY();
        if (deltaX != 0 || deltaY != 0)
        {
            cam.ProcessMouseMovement(deltaX, deltaY);
        }
        cam.Update(GetTransform().position, dt);
    }

    // enlève progrssivemnet du trauma pour réduire le screenshake
    trauma = std::max(
        0.0f,
        trauma - traumaDecay * dt);
}
void Player::Render(float dt) {}

void Player::onCollision(CollisionEvent &event)
{
    if (event.acteur1 != this->id && event.acteur2 != this->id)
        return;
}
