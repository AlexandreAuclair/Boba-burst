#include "PhysicsWorld.h"
#include <string>
#include <cmath>

PhysicsWorld::PhysicsWorld(std::unique_ptr<EventBus> &bus)
{
	RegisterDefaultAllocator();

	// Will Recieve requests from player to move physical object
	bus->SubscribeToEvent<GameMovementEvent>(this, &PhysicsWorld::HandleMovementEvent);
    bus->SubscribeToEvent<SpeedModifierEvent>(this, &PhysicsWorld::onSpeedModifierEvent); // speedMod

	// Create a factory, this class is responsible for creating instances of classes based on their name or hash and is mainly used for deserialization of saved data.
	// It is not directly used in this example but still required.
	Factory::sInstance = new Factory();

	// Register all physics types with the factory and install their collision handlers with the CollisionDispatch class.
	// If you have your own custom shape types you probably need to register their handlers with the CollisionDispatch before calling this function.
	// If you implement your own default material (PhysicsMaterial::sDefault) make sure to initialize it before this function or else this function will create one for you.
	RegisterTypes();

	mTempAllocator = new TempAllocatorImpl(32 * 1024 * 1024);

	// We need a job system that will execute physics jobs on multiple threads. Typically
	// you would implement the JobSystem interface yourself and let Jolt Physics run on top
	// of your own job scheduler. JobSystemThreadPool is an example implementation.
	//
	// JobSystemThreadPool job_system(cMaxPhysicsJobs, cMaxPhysicsBarriers, thread::hardware_concurrency() - 1);
	mJobSystem = new JobSystemThreadPool(cMaxPhysicsJobs, cMaxPhysicsBarriers, thread::hardware_concurrency() - 1); // declaree ailleurs

	physics_system.Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints, broad_phase_layer_interface, object_vs_broadphase_layer_filter, object_vs_object_layer_filter);

	physics_system.SetBodyActivationListener(&body_activation_listener);

	physics_system.SetContactListener(&contact_listener);


	// impulseLeftValue = JPH::Vec3(0.1f, 0.0f, 0.0f);
	// impulseRightValue = JPH::Vec3(-0.1f, 0.0f, 0.0f);

	// impulseRotLeftValue = JPH::Vec3(0.0f, 0.0f, -1.0f);
	// impulseRotRightValue = JPH::Vec3(0.0f, 0.0f, 1.0f);

	lateralStrength = 0.4f; //0.1f;
	rollStrength = 0.2f; //0.1f;
	airControl = 0.3f;                
	forwardFollowRate = 2.0f;     

    referenceSpeed = 10.0f;      
    brakeRate      = 8.0f;    
    
    boostAcceleration = 20.0f;

};

bool PhysicsWorld::Update(float dt)
{

if (dt != 0)
    {
        JPH::BodyInterface &bodyInterface = physics_system.GetBodyInterface();

        // 1. Rafraîchir le repère de chaque corps suivi (avant de traiter les impulsions)
        for (JPH::BodyID id : trackedBodies)
        {
            SurfaceFrame& f = surfaceFrames[id.GetIndexAndSequenceNumber()];
            auto n = GetTrackNormalUnder(id, 0.5f);
            if (!n) { f.grounded = false; continue; }     // hors piste : on garde up et forward

            f.grounded = true;
            f.up = *n;

            JPH::Vec3 dir = bodyInterface.GetLinearVelocity(id);
            dir -= f.up * dir.Dot(f.up);
            if (dir.LengthSq() > 1.0f && dir.Dot(f.forward) > 0.0f)
            {
                float k = 1.0f - std::exp(-forwardFollowRate * dt);
                f.forward = (f.forward * (1.0f - k) + dir.Normalized() * k).Normalized();
            }
            f.forward -= f.up * f.forward.Dot(f.up);
            f.forward = f.forward.Normalized();
        }

        // 2. Traiter les demandes de mouvement
        for (size_t i = 0; i < movementRequestsQueue.size(); i++)
        {
            ImpulsionRequest currentMod = movementRequestsQueue[i];

            const SurfaceFrame& f = surfaceFrames[currentMod.mBodyID.GetIndexAndSequenceNumber()];
            float control = f.grounded ? 1.0f : airControl;
            JPH::Vec3 right   = f.forward.Cross(f.up);
            JPH::Vec3 lateral = right     * ( currentMod.side * lateralStrength * control);
            JPH::Vec3 roll    = f.forward * (-currentMod.side * rollStrength    * control);

            JPH::Vec3 newSpeed = bodyInterface.GetLinearVelocity(currentMod.mBodyID)  + lateral;
            JPH::Vec3 newRot   = bodyInterface.GetAngularVelocity(currentMod.mBodyID) + roll;
            bodyInterface.SetLinearAndAngularVelocity(currentMod.mBodyID, newSpeed, newRot);
        }
        movementRequestsQueue.clear();

        // 3. Plafonner la vitesse des corps ralentis (après les impulsions, avant le step)
        for (JPH::BodyID id : trackedBodies)
        {
            //Logger::Warn("Entered physics world - STEP 3");
            JPH::uint32 key = id.GetIndexAndSequenceNumber();
            auto it = speedMultiplier.find(id.GetIndexAndSequenceNumber());
            if (it == speedMultiplier.end() || it->second == 1.0f) continue;   // pas de ralentissement actif
            float m = it->second;

            Logger::Warn("Physics world - STEP 3 | A");
            Logger::Log("multiplier read : " + std::to_string(m));
            if (m > 1.0f) {   // boost : poussée le long de l'avant tant que l'effet dure
                    bodyInterface.AddLinearVelocity(id, surfaceFrames[key].forward * ((m - 1.0f) * boostAcceleration * dt));
                    continue;
            }
            Logger::Warn("Physics world - STEP 3 | B");

            JPH::Vec3 v = bodyInterface.GetLinearVelocity(id);
            float speed = v.Length();
            float cap   = referenceSpeed * it->second;
            if (speed <= cap) continue;

            Logger::Warn("Physics world - STEP 3 | C");

            //float newSpeed = cap;
            float newSpeed = speed - (speed - cap) * (1.0f - std::exp(-brakeRate * dt));   // glisse vers le plafond
            float ratio    = newSpeed / speed;                                              // speed > cap >= 0, donc pas de division par zéro
            bodyInterface.SetLinearAndAngularVelocity(id, v * ratio, bodyInterface.GetAngularVelocity(id) * ratio);
        }

        // 4. Faire avancer la simulation
        const int cCollisionSteps = 1;
        physics_system.Update(dt, cCollisionSteps, mTempAllocator, mJobSystem);
    }
    return true;

}

void PhysicsWorld::UpdateEvent(std::unique_ptr<EventBus>& bus){
	std::vector<ContactEvent> events;
	{
		std::lock_guard<std::mutex> lock(mutexContacts);
		events.swap(contactsQueue);
	}
	for (auto &c : events)
    // logger : debug à enlever 15/12/2026
        Logger::Log(std::string(c.isEnd ? "SORTIE : " : "ENTREE : ") + std::to_string(c.acteur1) + " / " + std::to_string(c.acteur2));

		if (c.isEnd) {
            bus->EmitEvent<CollisionEndEvent>(c.acteur1, c.acteur2);
        } else { 
            bus->EmitEvent<CollisionEvent>(c.acteur1, c.acteur2);
        }
}

std::optional<JPH::Vec3> PhysicsWorld::GetTrackNormalUnder(JPH::BodyID id, float radius)
{
    JPH::BodyInterface& bi = physics_system.GetBodyInterface();
    JPH::RRayCast ray{ bi.GetCenterOfMassPosition(id), JPH::Vec3(0.0f, -(radius + 0.5f), 0.0f) };
    JPH::RayCastResult hit;
    JPH::SpecifiedObjectLayerFilter trackOnly(Layers::NON_MOVING);

    if (!physics_system.GetNarrowPhaseQuery().CastRay(ray, hit, {}, trackOnly, {})) return std::nullopt;

    JPH::BodyLockRead lock(physics_system.GetBodyLockInterface(), hit.mBodyID);
    if (!lock.Succeeded()) return std::nullopt;

    JPH::Vec3 n = lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, ray.GetPointOnRay(hit.mFraction));
    if (n.Dot(ray.mDirection) > 0.0f) n = -n;      // oriente la normale vers la boule, quel que soit l'ordre des sommets du mesh
    return n;
}


void PhysicsWorld::HandleMovementEvent(GameMovementEvent &event)
{
	ImpulsionRequest i;
	i.mBodyID = event.bodyID;
	// i.modsVec3 = (event.isLeftInput == true ? impulseLeftValue : impulseRightValue);
	// i.modsRotVec3 = (event.isLeftInput == true ? impulseRotLeftValue : impulseRotRightValue);
	i.side = event.isLeftInput ? +1.0f : -1.0f;
	std::lock_guard<std::mutex> lock(mutexMovem);
	movementRequestsQueue.push_back(i);
};

// =========== Gestion Requêtes de speedModifier ====== 
void PhysicsWorld::onSpeedModifierEvent(SpeedModifierEvent& event) {
    Logger::Warn("RECU : SPEEDMODEVENT");
    speedMultiplier[event.bodyID.GetIndexAndSequenceNumber()] = event.multiplier;
}