#pragma once
#include "../EventBus/bb_event.h"

class EnteredCaramelEvent : public Event {
	public:
		EnteredCaramelEvent(int _j, int _z) : joueur{_j}, zone{_z} {

		}

		int joueur, zone;
};