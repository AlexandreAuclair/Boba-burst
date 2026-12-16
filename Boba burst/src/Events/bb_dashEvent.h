#pragma once
#include "../EventBus/bb_event.h"

class DashEvent : public Event {
	public:
		DashEvent(int joueurID) : joueur{joueurID} {}

		int joueur;
};