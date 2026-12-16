#pragma once
#include "../EventBus/bb_event.h"

class ExitCaramelEvent : public Event {
	public:
		ExitCaramelEvent(int _j, int _z) : joueur{_j}, zone{_z} {

		}

		int joueur, zone;
};