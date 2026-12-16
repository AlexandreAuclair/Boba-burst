#include "bb_character.h"
#include "../../Events/bb_speedModifierEvent.h"

std::vector<std::unique_ptr<Effect>> effects;

Character::Character(){

    lastSentMultiplier = 1.0f;
}

Character::~Character(){}

JPH::BodyID Character::InitPhysics(JPH::BodyInterface& bodyInterface){
    return JPH::BodyID(0);
}

void Character::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    
}
void Character::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
        busPtr = &inputBus; // en attendant de faire mieux sowwy alex
}
void Character::Update(float dt){
    if(followTarget)
        transform.position = followTarget->GetTransform().position;
}
void Character::Render(float dt) {}
void Character::onCollision(CollisionEvent &event) {}

void Character::AddEffect(std::unique_ptr<Effect> e) {
    for (auto& x : effects) {
        if (x->Blocks(*e)) return;                                       // immunité (par ex invincible)
        if (e->sourceId != -1 && x->sourceId == e->sourceId) return;     // déjà actif pour cette zone
        if (x->Refresh(*e)) return;      // durée rafraîchie 
    }
    e->OnAdded(*this);
    effects.push_back(std::move(e));
}
void Character::NotifySourceLeft(int id) { for (auto& e : effects) if (e->sourceId == id) e->OnSourceLeft(); }

void Character::UpdateEffects(float dt) {
    for (auto& e : effects) e->Update(dt);
    for (auto it = effects.begin(); it != effects.end(); ) {
        if ((*it)->CanBeRemoved()) { 
            (*it)->OnRemoved(*this);
            it = effects.erase(it); 
        } else ++it;
    }

    stats = CharacterStats{};
    for (auto& e : effects) {
        e->Modify(stats);
    }

    //bool estInvincible = stats.invincible;

    if (stats.speedMultiplier != lastSentMultiplier) { 
        busPtr->get()->EmitEvent<SpeedModifierEvent>(this->bodyID, stats.speedMultiplier); // TO VERIFY
        lastSentMultiplier = stats.speedMultiplier; 
    }
}