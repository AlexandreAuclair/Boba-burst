#include "bb_trackObject.h"
#include "src/Utilities/utilities.h"

TrackObject::TrackObject(){}
TrackObject::TrackObject(int id_, Transform t_) : Actor(id_, t_) { }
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


}

void TrackObject::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    
}

void TrackObject::Update(float dt){}
void TrackObject::Render(float dt){}

void TrackObject::onCollision(CollisionEvent &event) {

    Logger::Warn("Collision");

}
