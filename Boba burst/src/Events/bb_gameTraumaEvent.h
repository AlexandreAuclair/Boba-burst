#pragma once
#include "../EventBus/bb_event.h"

class GameTraumaEvent : public Event
{
public:
    GameTraumaEvent(int inboundTrauma)
    {
        trauma = inboundTrauma;
    }

    float trauma;
};