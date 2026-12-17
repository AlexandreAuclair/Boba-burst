#include "bb_bot.h"
#include "../../Utilities/utilities.h"

Bot::Bot(){}
Bot::Bot(int id_, Transform t_) : Character(id_,t_){}
Bot::~Bot(){}

void Bot::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    Character::Init(inputBus, bodyInterface);
    bodyID = InitPhysics(bodyInterface);
    busPtr = &inputBus;

}

JPH::BodyID Bot::InitPhysics(JPH::BodyInterface& bodyInterface){
    JPH::BodyCreationSettings sphere_settings = BodyCreationSettings(new JPH::SphereShape(0.5f), glmToJPH(transform.position), glmEulerToJPHQuat(transform.rotation), JPH::EMotionType::Dynamic, Layers::PLAYER);

    sphere_settings.mUserData = static_cast<JPH::uint64>(id);
    return bodyInterface.CreateAndAddBody(sphere_settings, JPH::EActivation::Activate);
}

void Bot::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    auto pos = bodyInterface.GetPosition(this->bodyID);
    this->transform.position = glm::vec3(pos.GetX(), (pos.GetY()), pos.GetZ());

    auto rot = bodyInterface.GetRotation(this->bodyID);
    this->transform.rotation = JPHQuatToGlmEuler(rot);

    // Pour Ugo
    auto vitesse = bodyInterface.GetLinearVelocity(this->bodyID);
    this->vitesse = vitesse.Length();
}

void Bot::Update(float dt) {}
void Bot::Render(float dt) {}

void Bot::onCollision(CollisionEvent &event) {
    if (event.acteur1 != this->id && event.acteur2 != this->id) return;
    Logger::Log("Bot of id " + std::to_string(this->id) + " collisionned.");
}