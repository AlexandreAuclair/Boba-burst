#pragma once 

/// @brief Un event qui signale la fin de collision entre 2 acteurs (on donne leurs ids)
struct CollisionEndEvent : public Event {
    int acteur1, acteur2;
    CollisionEndEvent(int a1, int a2) : acteur1(a1), acteur2(a2) {}
};