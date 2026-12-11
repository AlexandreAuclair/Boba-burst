#pragma once
#include "../EventBus/bb_event.h"
#include "../Actor/Object/ObjectTypes.h"

class BoiteCollisionEvent : public Event {
	public:
		/// @brief Crée un event suite à la collision avec boite mystère : quel joueur drop un objet et quel genre d'objet. 
		/// @param _idJoueur id du joueur droppant l'objet
		/// @param _typeObject type de l'objet droppé
		BoiteCollisionEvent(int _idJoueur, BonusObjectsType _typeObject) : idJoueur{_idJoueur}, typeObject{_typeObject} {

		}

		int idJoueur; BonusObjectsType typeObject;
};