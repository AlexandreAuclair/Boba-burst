#include "bb_trackObject.h"
#include "src/Utilities/utilities.h"
#include "src/Events/bb_enteredCaramelEvent.h"
#include "src/Events/bb_exitCaramelEvent.h"
#include "src/Events/bb_dashEvent.h"
#include "../../Audio/AudioManager.h"

TrackObject::TrackObject(){}
TrackObject::TrackObject(int id_, Transform t_, TrackObjectsType type_) : Actor(id_, t_), type{type_} { }
TrackObject::~TrackObject(){}

JPH::BodyID TrackObject::InitPhysics(JPH::BodyInterface& bodyInterface){
    JPH::BodyCreationSettings sphere_settings = BodyCreationSettings(new JPH::BoxShape(JPH::RVec3(0.5f, 0.5f, 0.5f)), glmToJPH(transform.position), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layers::BONUS_OBJECTS);

    sphere_settings.mIsSensor = true;
    sphere_settings.mUserData = static_cast<JPH::uint64>(id);
    sphere_settings.mIsSensor = true;
    return bodyInterface.CreateAndAddBody(sphere_settings, JPH::EActivation::DontActivate);

}

void TrackObject::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    bodyID = InitPhysics(bodyInterface);
    inputBus->SubscribeToEvent<CollisionEvent>(this, &TrackObject::onCollision);
    inputBus->SubscribeToEvent<CollisionEndEvent>(this, &TrackObject::onCollisionEnd);
    busPtr = &inputBus;
}

void TrackObject::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    
}

void TrackObject::Update(float dt){}
void TrackObject::Render(float dt){}

void TrackObject::onCollision(CollisionEvent &event) {

    if ( event.acteur1 != this->id && event.acteur2 != this->id ) return ;
    Logger::Warn("Collision with Track Object");
    int joueur, trackObject;
    if (event.acteur1 != this->id) {
        joueur = event.acteur1 ; trackObject = event.acteur2; 
    } else {
        joueur = event.acteur2 ; trackObject = event.acteur1; 
    }

    switch (type) {
        case CARAMEL :
            busPtr->get()->EmitEvent<EnteredCaramelEvent>(joueur, trackObject);
        break;
        case SPEED_RAMP :
            busPtr->get()->EmitEvent<DashEvent>(joueur); // Garder ça pour après le merge, je le réglerai svp
            AudioManager::GetInstance().PlayASound("dash");
        break;
        default : 
           Logger::Warn("Type de trackObject non pris en charge");
        break;
    }

}

void TrackObject::onCollisionEnd(CollisionEndEvent &event){
    if ( event.acteur1 != this->id && event.acteur2 != this->id ) return ;
   // Logger::Warn("End of collision with Track Object");

    int joueur, trackObject;
    if (event.acteur1 != this->id) {
        joueur = event.acteur1 ; trackObject = event.acteur2; 
    } else {
        joueur = event.acteur2 ; trackObject = event.acteur1; 
    }

        switch (type) {
        case CARAMEL :
            busPtr->get()->EmitEvent<ExitCaramelEvent>(joueur, trackObject);
        break;
        case SPEED_RAMP :
            return; // pas de comportement spécifique en sortie de rampe
        default : 
            Logger::Warn("Type de trackObject non pris en charge");
        break;
    }
}