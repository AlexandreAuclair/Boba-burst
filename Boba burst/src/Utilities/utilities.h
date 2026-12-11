#pragma once

#include "../DataStruct/bb_mesh.h"
#include <Jolt/Jolt.h>
#include <glm/glm.hpp>
#include <cassert>

#include <glm/gtc/quaternion.hpp>
#include <Jolt/Math/Quat.h>
#include <Jolt/Geometry/IndexedTriangle.h>

JPH::Array<JPH::Vec3> MeshToJoltVertices(const Mesh& m);

JPH::Vec3 glmToJPH(glm::vec3 v);

JPH::Quat glmEulerToJPHQuat(const glm::vec3& eulerDegrees);

glm::vec3 JPHQuatToGlmEuler(const JPH::Quat& quat);

JPH::IndexedTriangleList MeshToJoltTriangles(const Mesh& m);

JPH::VertexList MeshToJoltVertexList(const Mesh& m);