#pragma once

#include "pbd.hpp"
#include "mesh.hpp"
#include "render_object.hpp"

#include <vector>
#include <glm/glm.hpp>

// Model matrices that stretch unit meshes between points
glm::mat4 rodModel(const glm::vec3& from, const glm::vec3& to, float radius);
glm::mat4 plankModel(const glm::vec3& c0, const glm::vec3& c1, const glm::vec3& c2, const glm::vec3& c3, float thickness);

// Heavy ball on rod, swinging along track
class Pendulum {
public:
	// site: start of the track piece it hangs over
	Pendulum(PBDSolver& solver, const glm::mat4& site, float rodLength, float startAngle);
	void draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* rodMesh, Mesh* bobMesh) const;

	size_t pivot, bob; // particle indices
};

// Plank at the start of a Fork, tipping marbles into one of two lanes
class Seesaw {
public:
	Seesaw(PBDSolver& solver, const glm::mat4& site, int group);
	void draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* boxMesh) const;
	size_t corner[4];
	size_t hinge[2]; // particle indices
	size_t stop[3]; // pinned particles on the axle
};

// Wheel turned by marbles landing on its paddles, axle across the track
class PaddleWheel {
public:
	// site: start of the Chute piece
	PaddleWheel(PBDSolver& solver, const glm::mat4& site, int group);
	void draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* boxMesh, Mesh* rodMesh) const;

	static constexpr int numPaddles = 6;
	size_t root[numPaddles][2]; // particle indices near the axle, one per side
	size_t tip[numPaddles][2];  // particle indices at the paddle's outer edge
	size_t hinge[2];
};