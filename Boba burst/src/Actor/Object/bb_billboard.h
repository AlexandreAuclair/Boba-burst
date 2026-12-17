#pragma once

#include <glm/glm.hpp>
#include "../bb_actor.h"

class Billboard : public Actor
{
public:
    Billboard(int id_, Transform t_);
    ~Billboard();

private:
    JPH::BodyID InitPhysics(JPH::BodyInterface &bodyInterface) override final;

public:
    void UpdateFromPhysics(const JPH::BodyInterface &bodyInterface) override final;
    void Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface &bodyInterface) override final;
    void Update(float dt) override final;
    void Render(float dt) override final;
    void onCollision(CollisionEvent &event) override;
};