#pragma once

#include <glm/glm.hpp>
#include "../Game/PhysicsWorld.h"
#include "../EventBus/bb_eventBus.h"
#include "../Events/bb_onCollisionEvent.h"
#include "../Events/bb_collisionEndEvent.h"
#include <memory>
#include <GLFW/glfw3.h>

#include "../DataStruct/bb_mesh.h"
#include "../DataStruct/bb_transform.h"

class Actor{
public:
	Actor() = default;
	Actor(int id_, Transform t_) : id(id_), transform(t_), isVisible(true), isSolid(true){}
	~Actor() = default;
protected:
	// Methode pour creer et enregistrer le corps physique dans Jolt
	virtual JPH::BodyID InitPhysics(JPH::BodyInterface& bodyInterface) = 0;

	
public:
	// Methode appelee a chaque frame pour synchroniser la position de l'acteur avec Jolt
	virtual void UpdateFromPhysics(const JPH::BodyInterface& bodyInterface) = 0;
	virtual void Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) = 0;
	virtual void Update(float dt) = 0;
	virtual void Render(float dt) = 0;
	int getId() { return id;  }

	virtual void onCollision(CollisionEvent &event) = 0;

	Transform GetTransform() const { return transform; }
	bool IsVisible() const { return isVisible; }

public:
	std::shared_ptr<Mesh> mesh;
	std::shared_ptr<Texture> texture;
	bool isBillboard = false;

	JPH::BodyID GetBodyID() { return bodyID; }
	std::unique_ptr<EventBus>* busPtr = nullptr; // 15/12/26 | à modif et/ou placer en protected + tard je suppose. 

protected:
	int id;
	Transform transform;

	bool isVisible;
	bool isSolid;
	JPH::BodyID bodyID;

};
