#include "utilities.h"

JPH::Array<JPH::Vec3> MeshToJoltVertices(const Mesh& m)
{
    JPH::Array<JPH::Vec3> verticesJolt;
    verticesJolt.reserve(m.sommets.size());

    for (const auto& s : m.sommets)
    {
        verticesJolt.push_back(
            JPH::Vec3(
                s.position.x,
                s.position.y,
                s.position.z
            )
        );
    }

    return verticesJolt;
}

JPH::Vec3 glmToJPH(glm::vec3 v)
{
    return JPH::Vec3(v.x, v.y, v.z);
}

JPH::Quat glmEulerToJPHQuat(const glm::vec3& eulerDegrees)
{
    glm::vec3 rad = glm::radians(eulerDegrees);

    glm::quat qz = glm::angleAxis(rad.z, glm::vec3(0.0f, 0.0f, 1.0f));
    glm::quat qy = glm::angleAxis(rad.y, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::quat qx = glm::angleAxis(rad.x, glm::vec3(1.0f, 0.0f, 0.0f));

    glm::quat q = glm::normalize(qx * qy * qz);

    return JPH::Quat(q.x, q.y, q.z, q.w);
}

glm::vec3 JPHQuatToGlmEuler(const JPH::Quat& quat)
{
    glm::quat q(
        quat.GetW(),
        -quat.GetX(),
        quat.GetY(),
        -quat.GetZ()
    );

    q = glm::normalize(q);

    glm::vec3 rad = glm::eulerAngles(q);

    return glm::degrees(rad);
}

JPH::IndexedTriangleList MeshToJoltTriangles(const Mesh& m)
{
    const std::vector<uint32_t>& indices = m.indexes;

    assert(indices.size() % 3 == 0);

    JPH::IndexedTriangleList indicesJolt;
    indicesJolt.reserve(indices.size() / 3);

    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        indicesJolt.emplace_back(
            indices[i],
            indices[i + 1],
            indices[i + 2]
        );
    }

    assert(indices.size() / 3 == indicesJolt.size());

    return indicesJolt;
}

JPH::VertexList MeshToJoltVertexList(const Mesh& m)
{
    JPH::VertexList verticesJolt;
    verticesJolt.reserve(m.sommets.size());

    for (const auto& s : m.sommets)
    {
        verticesJolt.push_back(
            JPH::Float3(
                s.position.x,
                s.position.y,
                s.position.z
            )
        );
    }

    return verticesJolt;
}