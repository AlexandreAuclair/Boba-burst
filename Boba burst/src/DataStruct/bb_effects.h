#pragma once 
#include "../Actor/Character/bb_character.h"

struct CharacterStats { float speedMultiplier = 1.0f; bool invincible = false; };   // recalculé à chaque frame

class Effect {
public:
    virtual ~Effect() = default;
    virtual void OnAdded(Character& c)   {}                 // actions ponctuelles
    virtual void OnRemoved(Character& c) {}
    virtual void Update(float dt)        {}                 // fait avancer un minuteur
    virtual void Modify(CharacterStats& s) const {}         // contribution continue
    virtual void OnSourceLeft()          {}                 // la zone qui le maintient a été quittée
    virtual bool Blocks(const Effect& incoming) const { return false; }   // immunités
    virtual bool CanBeRemoved() const = 0;
    int sourceId = -1;                                      // id de la zone source, si elle existe
};

class TimedEffect : public Effect {                          // base de tout effet avec durée
protected: float remaining;
public:
    explicit TimedEffect(float d) : remaining(d) {}
    void Update(float dt) override { remaining -= dt; }
    bool CanBeRemoved() const override { return remaining <= 0.0f; }
};

class SpeedBoostEffect : public TimedEffect {
    float mult;
public:
    SpeedBoostEffect(float duration, float m) : TimedEffect(duration), mult(m) {}
    void Modify(CharacterStats& s) const override { s.speedMultiplier *= mult; }
};

class SlowZoneEffect : public Effect {                       // durée = présence dans la zone
    float mult; bool inside = true;
public:
    SlowZoneEffect(int zoneId, float m) : mult(m) { sourceId = zoneId; }
    void OnSourceLeft() override { inside = false; }
    void Modify(CharacterStats& s) const override { s.speedMultiplier *= mult; }
    bool CanBeRemoved() const override { return !inside; }
};

class InvincibilityEffect : public TimedEffect {
public:
    using TimedEffect::TimedEffect;
    void Modify(CharacterStats& s) const override { s.invincible = true; }
    bool Blocks(const Effect& e) const override { return dynamic_cast<const SlowZoneEffect*>(&e) != nullptr; }
};

class DashEffect : public Effect {                           // instantané
public:
    void OnAdded(Character& c) override { /* émettre l'impulsion le long de l'avant */ }
    bool CanBeRemoved() const override { return true; }      // retiré dès la frame suivante
};