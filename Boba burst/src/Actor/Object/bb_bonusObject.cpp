#include "bb_bonusObject.h"
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include "../../Game/PhysicsWorld.h"
#include "src/Utilities/utilities.h"
#include <random>

#include "../../EventBus/bb_eventBus.h"
#include "../../Events/bb_boiteCollisionEvent.h"

#include <string> // à enlever avec les logs

BonusObject::BonusObject(){}
BonusObject::BonusObject(int id_, Transform t_) : Actor(id_, t_){}
BonusObject::~BonusObject(){}

JPH::BodyID BonusObject::InitPhysics(JPH::BodyInterface& bodyInterface){
    // JPH::EMotionType à static 
    JPH::BodyCreationSettings sphere_settings = BodyCreationSettings(new JPH::SphereShape(0.5f), glmToJPH(transform.position), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layers::BONUS_OBJECTS);

    sphere_settings.mIsSensor = true;
    sphere_settings.mUserData = static_cast<JPH::uint64>(id);
    return bodyInterface.CreateAndAddBody(sphere_settings, JPH::EActivation::DontActivate);
}

void BonusObject::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    bodyID = InitPhysics(bodyInterface);
    inputBus->SubscribeToEvent<CollisionEvent>(this, &BonusObject::onCollision);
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
}

void BonusObject::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    
}

void BonusObject::Update(float dt){}
void BonusObject::Render(float dt){}

BonusObjectsType BonusObject::RandomTypeObject() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist(0, BONUS_OBJECTS_TYPE_NUMBER -1 );
    int draw = dist(gen);

    // Verif le chiffre gen ?
    Logger::Log("chiffre sorti (typeObjet): " + std::to_string(draw) + "\n");

    return static_cast<BonusObjectsType>(draw);
}

void BonusObject::onCollision(CollisionEvent &event) {

    if ( event.acteur1 != this->id && event.acteur2 != this->id ) return ;


    // ----------------------- OLD -------------------------
    // traitement des différents effets (par ex boost etc avec un switch case)

    // switch (type) {
    //     case BonusObjectsType::BOOST : 
    //     // Identifier l'acteur et sa position --> lui donner une impulsion dans le sens de marche 

    //         break; 
    //     case BonusObjectsType::MIEL : 
    //     // Priorité 0 - 

    //         break; 
    //     case BonusObjectsType::STAR : 

    //         break; 
    //     case BonusObjectsType::CHOCOLAT : 

    //         break; 
    // }

    // ------------------------------------------------------- 

    // Collision avec boite mystère -> Génère un type d'objet bonus aléatoirement 
    BonusObjectsType type = BonusObjectsType::BOOST ;//RandomTypeObject();
    int idJoueur;

    if ( event.acteur1 != this->id)  {
        idJoueur = event.acteur1;
    } else {
        idJoueur = event.acteur2;
    }

    busPtr->get()->EmitEvent<BoiteCollisionEvent>(idJoueur, type);
    Logger::Log("Le joueur a ramassé un objet : " + print(type));
}
