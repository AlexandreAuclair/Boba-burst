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


float Character::GetVitesse() const {return vitesse;}

void Character::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    busPtr = &inputBus; // en attendant de faire mieux sowwy alex

    // Traitement effets 
    // suscribe à EnteredCaramelEvent - ExitCaramelEvent - DashEvent
    inputBus->SubscribeToEvent<EnteredCaramelEvent>(this, &Character::onEnteredCaramelEvent);
    inputBus->SubscribeToEvent<ExitCaramelEvent>(this, &Character::onExitCaramelEvent);
    inputBus->SubscribeToEvent<DashEvent>(this, &Character::onDashEvent);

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

    void Character::onEnteredCaramelEvent(EnteredCaramelEvent &event) {
        if (event.joueur != this->id) return ;
        AddEffect(std::make_unique<SlowZoneEffect>(event.zone, 0.6f));
    }
    void Character::onExitCaramelEvent(ExitCaramelEvent &event) {
        if (event.joueur != this->id) return ;
        NotifySourceLeft(event.zone);
    }
    void Character::onDashEvent(DashEvent &event) {
        //AddEffect(std::make_unique<DashEffect>()); // TODO : implem DashEffect ou récupérer l'event ailleurs
        AddEffect(std::make_unique<SpeedBoostEffect>(0.5f, 10.0f)); // en placeholder, à remplacer par DashEffect

    }