#pragma once

#include "bb_track.h"
#include "../../Audio/AudioManager.h"


class Goal : public Track{
public:
    Goal();
    Goal(int id_, Transform t_, int nbSections);
    ~Goal();
    JPH::BodyID InitPhysics(JPH::BodyInterface& bodyInterface) override;
    void onCollision(CollisionEvent &event) override ;
    bool goalWasReach;

    // Pour jouer son de victoire
    AudioManager& m_AudioManager;
};