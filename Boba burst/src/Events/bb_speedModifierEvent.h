#pragma once
#include "../EventBus/bb_event.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

class SpeedModifierEvent : public Event
{
public:
    SpeedModifierEvent() {};
    /// @brief Événement étant appeler lorsque le menu pause est ouver ou fermer
    /// @param status Est-ce que le nouvel état est une Pause ou un Résumer
    SpeedModifierEvent(JPH::BodyID body, float m)
    {
        bodyID = body;
        multiplier = m;
    };
    JPH::BodyID bodyID;
    float multiplier;
    
};