#pragma once 
#include <string>

enum BonusObjectsType {

	STAR = 0,
	BOOST = 1,
	MIEL = 2,
	CHOCOLAT = 3,
	BONUS_OBJECTS_TYPE_NUMBER = 4

};

enum TrackObjectsType {

	CARAMEL = 0,
	SPEED_RAMP = 1,
	TRACK_OBJECTS_TYPE_NUMBER = 2

};

static std::string print(BonusObjectsType bo) {
	switch (bo) {
		case STAR : 
		return "star"s;

		case BOOST : 
		return "boost"s;

		case MIEL :
		return "miel"s;

		case CHOCOLAT :
		return "chocolat"s;
		
		default :
		return "erreur : object inexistant"s;
	}
}