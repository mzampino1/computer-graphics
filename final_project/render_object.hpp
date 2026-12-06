#pragma once

#include "mesh.hpp"
#include <glm/glm.hpp>

struct RenderObject {
	Mesh* mesh;
	glm::mat4 model;
	float reflectivity = 0.0f;
	float specular = 1.0f; // Blinn-Phong
};