#pragma once
#include "../EventBus/bb_event.h"
#include "../Actor/Object/ObjectTypes.h"

class UseObjectEvent : public Event {
	public:
		/// @brief Crée un event quand un joueur utilise un objet : quel joueur utilise quel objet 
		/// @param _idJoueur id du joueur 
		/// @param _typeObject type de l'objet 
		UseObjectEvent(int _idJoueur, BonusObjectsType _typeObject) : idJoueur{_idJoueur}, typeObject{_typeObject} {

		}

		int idJoueur; BonusObjectsType typeObject;
};