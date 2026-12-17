#include "bb_billboard.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include "../../Game/PhysicsWorld.h"
#include "src/Utilities/utilities.h"
#include "../../Game/bb_gameManager.h"

Billboard::Billboard(int id_, Transform t_) : Actor(id_, t_) {}

Billboard::~Billboard() {}

JPH::BodyID Billboard::InitPhysics(JPH::BodyInterface &bodyInterface)
{
    JPH::BodyCreationSettings sphere_settings = BodyCreationSettings(new JPH::BoxShape(JPH::RVec3(transform.scale.x, transform.scale.y, transform.scale.z)), glmToJPH(transform.position), glmEulerToJPHQuat(transform.rotation), JPH::EMotionType::Static, Layers::NON_MOVING);

    sphere_settings.mIsSensor = false;
    sphere_settings.mUserData = static_cast<JPH::uint64>(id);
    return bodyInterface.CreateAndAddBody(sphere_settings, JPH::EActivation::DontActivate);
}

void Billboard::UpdateFromPhysics(const JPH::BodyInterface &bodyInterface)
{
    auto pos = bodyInterface.GetPosition(this->bodyID);
    this->transform.position = glm::vec3(pos.GetX(), (pos.GetY()), pos.GetZ());
}

void Billboard::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface &bodyInterface)
{
    bodyID = InitPhysics(bodyInterface);
}

void Billboard::Update(float dt) {}

void Billboard::Render(float dt) {}

void Billboard::onCollision(CollisionEvent &event) {}
