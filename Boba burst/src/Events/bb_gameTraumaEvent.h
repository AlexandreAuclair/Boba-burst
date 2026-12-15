#pragma once
#include "../EventBus/bb_event.h"

class GameTraumaEvent : public Event
{
public:
    GameTraumaEvent(float inboundTrauma)
    {
        trauma = inboundTrauma;
    }

    float trauma;
};