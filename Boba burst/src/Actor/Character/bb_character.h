#pragma once

#include "../bb_actor.h"
#include <GLFW/glfw3.h>
#include "../../DataStruct/bb_effects.h"
#include "src/Events/bb_enteredCaramelEvent.h"
#include "src/Events/bb_exitCaramelEvent.h"
#include "src/Events/bb_dashEvent.h"

class Character : public Actor
{
public:
    Character();
    Character(int id_, Transform t_) : Actor(id_,t_) {}
    ~Character();

protected:
    JPH::BodyID InitPhysics(JPH::BodyInterface &bodyInterface) override;
    void UpdateFromPhysics(const JPH::BodyInterface &bodyInterface) override;
    void onCollision(CollisionEvent &event) override;

public:
    void Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) override;
    void SetFollowTarget(Actor *tr) { followTarget = tr;}
    void Update(float dt) override;
    void Render(float dt) override;
    float vitesse{0.0f};                // Vitesse en m/s

    float GetVitesse() const;

    // ==== Gestion des effets  ===========

    void AddEffect(std::unique_ptr<Effect> e) ;
    void NotifySourceLeft(int id);
    void UpdateEffects(float dt);

    // ========= Stats ==================

    const CharacterStats& GetStats() const { return stats; }
    bool IsInvincible() const { return stats.invincible; }   
private:
    CharacterStats stats; // par ex :   multiplicateur de vitesse ou invincibilité
    float lastSentMultiplier;

    // =========== EVENTS =================

public :
    void onEnteredCaramelEvent(EnteredCaramelEvent &event);
    void onExitCaramelEvent(ExitCaramelEvent &event);
    void onDashEvent(DashEvent &event);

    // ====================================

private:
    Actor *followTarget;
    // std::vector<std::unique_ptr<Effect>> effects; // dans le cpp
};