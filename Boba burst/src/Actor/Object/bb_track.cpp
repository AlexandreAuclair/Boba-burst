#include "bb_track.h"
#include "src/Utilities/utilities.h"

Track::Track() : nbSections(0) {
}

Track::Track(int id_, Transform t_, int nbSections_) : Actor(id_, t_), nbSections(nbSections_){}

Track::~Track(){

}

JPH::BodyID Track::InitPhysics(JPH::BodyInterface& bodyInterface){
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
    
    trackSettings.mUserData = static_cast<JPH::uint64>(id);
    

    return bodyInterface.CreateAndAddBody(trackSettings, JPH::EActivation::DontActivate);

}

void Track::Init(std::unique_ptr<EventBus> &inputBus, JPH::BodyInterface& bodyInterface) {
    bodyID = InitPhysics(bodyInterface);
    busPtr = &inputBus;

    inputBus->SubscribeToEvent<CollisionEvent>(this, &Track::onCollision); // le goal va faire ça aussi
}


void Track::UpdateFromPhysics(const JPH::BodyInterface& bodyInterface){
    auto pos = bodyInterface.GetPosition(this->bodyID);
    this->transform.position = glm::vec3(pos.GetX(), (pos.GetY()), pos.GetZ());

}

void Track::Update(float dt) {
    //check for collision
}

void Track::Render(float dt) {
    // call vulkain to transfer vertex and color data
}

void Track::onCollision(CollisionEvent &event) {
    
}