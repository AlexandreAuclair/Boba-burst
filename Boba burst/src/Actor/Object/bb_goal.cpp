#include "bb_goal.h"
#include "src/Utilities/utilities.h"
#include "../Character/bb_player.h"
#include "../../Events/bb_winEvent.h"
#include "src/Game/bb_gameManager.h"


Goal::Goal() : Track(), m_AudioManager{AudioManager::GetInstance()}{}
Goal::Goal(int id_, Transform t_, int nbSections_) : Track(id_, t_, nbSections_), goalWasReach(false), m_AudioManager{ AudioManager::GetInstance() } {}
Goal::~Goal() {}

JPH::BodyID Goal::InitPhysics(JPH::BodyInterface& bodyInterface)  {
    JPH::MeshShapeSettings mesh_settings(MeshToJoltVertexList(*mesh), MeshToJoltTriangles(*mesh));
    JPH::ShapeSettings::ShapeResult result = mesh_settings.Create();


    if (result.HasError())
    {
        // Handle error: result.GetError().c_str()
        Logger::Err("probleme de création de la shape");
        throw;
    }

    JPH::RefConst<JPH::Shape> track_shape = result.Get();
    JPH::RefConst<JPH::Shape> finalShape = track_shape;

    // Évite d'envelopper inutilement si l'échelle est déjà (1, 1, 1)
    if (transform.scale != glm::vec3(1.0f))
    {
        JPH::ScaledShapeSettings scaledSettings(track_shape, glmToJPH(transform.scale));
        JPH::ShapeSettings::ShapeResult scaledResult = scaledSettings.Create();
        if (scaledResult.HasError())
        {
            Logger::Err("probleme de création de la shape");
            throw;
        }
        finalShape = scaledResult.Get();
    }

    JPH::BodyCreationSettings trackSettings = BodyCreationSettings(finalShape, glmToJPH(transform.position), glmEulerToJPHQuat(transform.rotation), JPH::EMotionType::Static, Layers::NON_MOVING);
    trackSettings.mIsSensor = true;
    trackSettings.mUserData = static_cast<JPH::uint64>(id);
    

    return bodyInterface.CreateAndAddBody(trackSettings, JPH::EActivation::DontActivate);
}


void Goal::onCollision(CollisionEvent &event) {
    
    if (event.acteur1 != id && event.acteur2 != id) return;
    int otherId = (event.acteur1 == id) ? event.acteur2 : event.acteur1;

    auto& actors = GameManager::get().actorsById;
    auto it = actors.find(otherId);
    if (it == actors.end()) return;

    if (auto* p = dynamic_cast<Player*>(it->second))     // les bots sont sur le layer PLAYER aussi
        busPtr->get()->EmitEvent<WinEvent>(p->getId());
    goalWasReach = true;

    // Jouer le son de victoire
    m_AudioManager.PlayASound("congrats");

}