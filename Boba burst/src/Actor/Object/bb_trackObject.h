#pragma once

#include "../bb_actor.h"
#include "../../DataStruct/bb_section.h"
#include <GLFW/glfw3.h>
#include "./ObjectTypes.h"

class TrackObject : public Actor{
public:
    TrackObject();
    TrackObject(int id_, Transform t_, TrackObjectsType type_);
    ~TrackObject();

private:
    JPH::BodyID InitPhysics(JPH::BodyInterface& bodyInterface) override final;
    void UpdateFromPhysics(const JPH::BodyInterface& bodyInterface) override final;
public:
    void Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) override final;
    void Update(float dt) override final;
    void Render(float dt) override final;
    void onCollision(CollisionEvent &event) override;
    void onCollisionEnd(CollisionEndEvent &event) ;

private:
    int nbSections;
    std::unique_ptr<Section> sections;

    TrackObjectsType type;
};