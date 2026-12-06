#include "obstacles.hpp"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

// Model matrix that transforms the Rod mesh
glm::mat4 rodModel(const glm::vec3& from, const glm::vec3& to, float radius) {
	glm::vec3 dir = to - from;
	float length = glm::length(dir);
	glm::vec3 y = dir / length;
	glm::vec3 x = glm::normalize(glm::cross(std::abs(y.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), y));
	glm::vec3 z = glm::cross(x, y);
	glm::mat4 m(1.0f);
	m[0] = glm::vec4(x * radius, 0.0f);   // rod's width
	m[1] = glm::vec4(y * length, 0.0f);   // rod's length
	m[2] = glm::vec4(z * radius, 0.0f);
	m[3] = glm::vec4(from, 1.0f);         // starts at 'from'
	return m;
}

// c0, c1 = near end; c2, c3 = far end
glm::mat4 plankModel(const glm::vec3& c0, const glm::vec3& c1, const glm::vec3& c2, const glm::vec3& c3, float thickness) {
	glm::vec3 along = ((c2 + c3) - (c0 + c1)) * 0.5f; // near end to far end
	glm::vec3 across = ((c1 + c3) - (c0 + c2)) * 0.5f;
	glm::vec3 up = glm::normalize(glm::cross(across, along));
	glm::vec3 center = (c0 + c1 + c2 + c3) * 0.25f - up * (thickness * 0.5f); // top face on the corners
	glm::mat4 m(1.0f);
	m[0] = glm::vec4(along, 0.0f);
	m[1] = glm::vec4(up * thickness, 0.0f);
	m[2] = glm::vec4(across, 0.0f);
	m[3] = glm::vec4(center, 1.0f);
	return m;
}

Pendulum::Pendulum(PBDSolver& solver, const glm::mat4& site, float rodLength, float startAngle) {
	Particle p;
	p.pos = p.prevPos = glm::vec3(site * glm::vec4(1.0f, 0.32f + rodLength, 0.0f, 1.0f));
	p.velocity = glm::vec3(0.0f);
	p.radius = 0.05f;
	p.invMass = 0.0f;
	pivot = solver.particles.size();
	solver.particles.push_back(p);

	Particle b;
	glm::vec3 bobLocal = glm::vec3(1.0f + rodLength * std::sin(startAngle),
		0.32f + rodLength - rodLength * std::cos(startAngle), 0.0f);
	b.pos = b.prevPos = glm::vec3(site * glm::vec4(bobLocal, 1.0f));
	b.velocity = glm::vec3(0.0f);
	b.radius = 0.25f;
	b.invMass = 0.0001f;
	bob = solver.particles.size();
	solver.particles.push_back(b);

	solver.addDistanceConstraint(pivot, bob);
}

void Pendulum::draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* rodMesh, Mesh* bobMesh) const {
	const Particle& pivotP = solver.particles[pivot];
	const Particle& bobP = solver.particles[bob];
	scene.push_back({ bobMesh, glm::scale(glm::translate(glm::mat4(1.0f), bobP.pos), glm::vec3(bobP.radius)) });
	scene.push_back({ rodMesh, rodModel(bobP.pos, pivotP.pos, 0.03f) });
}

Seesaw::Seesaw(PBDSolver& solver, const glm::mat4& site, int group) {
	const float plankStart = 0.1f;   // along the fork, clear of the backstop
	const float plankEnd = 0.9f;
	const float plankWidth = 1.2f;
	const float cornerRadius = 0.05f;
	const float lift = 0.05f;          // plank sits above its hinge, so it falls to one side and stays there
	constexpr float restTilt = glm::radians(8.0f);   // angle it settles at once tipped (low edge on the floor)
	const float hingeHeight = cornerRadius + plankWidth * 0.5f * std::sin(restTilt) - lift * std::cos(restTilt);

	auto toWorld = [&](const glm::vec3& local) { return glm::vec3(site * glm::vec4(local, 1.0f)); };

	// Point on the plank's top surface when flat
	// (x = along the track, u = across the plank from -width/2 to +width/2)
	auto plankPoint = [&](float x, float u) {
		return glm::vec3(x, hingeHeight + lift, u);
	};

	Particle p;
	p.velocity = glm::vec3(0.0f);
	p.group = group;

	// Corners: 0/1 near end, 2/3 far end; 0/2 on the -z side, 1/3 on the +z side
	glm::vec3 cornerLocal[4] = {
		plankPoint(plankStart, -plankWidth * 0.5f),
		plankPoint(plankStart,  plankWidth * 0.5f),
		plankPoint(plankEnd,   -plankWidth * 0.5f),
		plankPoint(plankEnd,    plankWidth * 0.5f) };
	for (int k = 0; k < 4; k++) {
		p.pos = p.prevPos = toWorld(cornerLocal[k]);
		p.radius = cornerRadius;
		p.invMass = 2.0f;
		corner[k] = solver.particles.size();
		solver.particles.push_back(p);
	}

	// Hinge: two pinned points on the pivot axis, just past each end of the plank
	glm::vec3 hingeLocal[2] = { { plankStart - 0.15f, hingeHeight, 0.0f }, { plankEnd + 0.1f, hingeHeight, 0.0f } };
	for (int k = 0; k < 2; k++) {
		p.pos = p.prevPos = toWorld(hingeLocal[k]);
		p.radius = 0.02f;
		p.invMass = 0.0f;
		hinge[k] = solver.particles.size();
		solver.particles.push_back(p);
	}

	// Stops on the axle under the plank so a heavy pile of marbles can't push plank down through its hinge
	const float stopX[3] = { 0.3f, 0.5f, 0.7f };
	for (int k = 0; k < 3; k++) {
		p.pos = p.prevPos = toWorld(glm::vec3(stopX[k], hingeHeight, 0.0f));
		p.radius = lift - 0.005f; // particle ends just short of the plank's surface
		p.invMass = 0.0f;
		p.group = 0; // not part of the plank so the plank can collide with it
		stop[k] = solver.particles.size();
		solver.particles.push_back(p);
	}

	// Rigid plank (edges + diagonals), attached to both hinge points
	int plankPairs[6][2] = { {0,1}, {2,3}, {0,2}, {1,3}, {0,3}, {1,2} };
	for (int k = 0; k < 6; k++) {
		solver.addDistanceConstraint(corner[plankPairs[k][0]], corner[plankPairs[k][1]]);
	}
	for (int k = 0; k < 4; k++) {
		solver.addDistanceConstraint(corner[k], hinge[0]);
		solver.addDistanceConstraint(corner[k], hinge[1]);
	}

	// Plank surface for collisions
	solver.dynamicTriangles.push_back({ corner[0], corner[2], corner[3], group });
	solver.dynamicTriangles.push_back({ corner[0], corner[3], corner[1], group });
}

void Seesaw::draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* boxMesh) const {
	scene.push_back({ boxMesh, plankModel(
		solver.particles[corner[0]].pos, solver.particles[corner[1]].pos,
		solver.particles[corner[2]].pos, solver.particles[corner[3]].pos, 0.04f) });
}

PaddleWheel::PaddleWheel(PBDSolver& solver, const glm::mat4& site, int group) {
	const glm::vec3 axle(1.1f, -0.8f, 0.0f);   // wheel center, in chute coordinates
	const float rootRadius = 0.15f;            // paddles start a little out from the axle
	const float tipRadius = 0.5f;
	const float halfWidth = 0.45f;             // paddles stop just short of the chute walls

	auto toWorld = [&](const glm::vec3& local) { return glm::vec3(site * glm::vec4(local, 1.0f)); };

	Particle p;
	p.velocity = glm::vec3(0.0f);
	p.radius = 0.05f;
	p.invMass = 10.0f;
	p.group = group;

	// Paddles evenly spaced around the axle, each with a root and tip particle on both sides
	for (int i = 0; i < numPaddles; i++) {
		float angle = i * 6.2832f / numPaddles;
		glm::vec3 dir(std::cos(angle), std::sin(angle), 0.0f);
		for (int s = 0; s < 2; s++) {
			glm::vec3 side(0.0f, 0.0f, (s == 0) ? -halfWidth : halfWidth);

			p.pos = p.prevPos = toWorld(axle + dir * rootRadius + side);
			root[i][s] = solver.particles.size();
			solver.particles.push_back(p);

			p.pos = p.prevPos = toWorld(axle + dir * tipRadius + side);
			tip[i][s] = solver.particles.size();
			solver.particles.push_back(p);
		}
	}

	// Axle: two pinned points, just past each side of the paddles
	for (int s = 0; s < 2; s++) {
		glm::vec3 side(0.0f, 0.0f, (s == 0) ? -halfWidth - 0.05f : halfWidth + 0.05f);
		p.pos = p.prevPos = toWorld(axle + side);
		p.radius = 0.02f;
		p.invMass = 0.0f;
		hinge[s] = solver.particles.size();
		solver.particles.push_back(p);
	}

	for (int i = 0; i < numPaddles; i++) {
		int next = (i + 1) % numPaddles;

		// Rigid paddle (edges + diagonals)
		solver.addDistanceConstraint(root[i][0], root[i][1]);
		solver.addDistanceConstraint(tip[i][0], tip[i][1]);
		solver.addDistanceConstraint(root[i][0], tip[i][0]);
		solver.addDistanceConstraint(root[i][1], tip[i][1]);
		solver.addDistanceConstraint(root[i][0], tip[i][1]);
		solver.addDistanceConstraint(root[i][1], tip[i][0]);

		// Neighbouring paddles stay the same angle apart
		solver.addDistanceConstraint(tip[i][0], tip[next][0]);
		solver.addDistanceConstraint(tip[i][1], tip[next][1]);

		// Every particle tied to both axle points, so it can only spin around the axle
		for (int s = 0; s < 2; s++) {
			solver.addDistanceConstraint(root[i][s], hinge[0]);
			solver.addDistanceConstraint(root[i][s], hinge[1]);
			solver.addDistanceConstraint(tip[i][s], hinge[0]);
			solver.addDistanceConstraint(tip[i][s], hinge[1]);
		}

		// Paddle surface for collisions
		solver.dynamicTriangles.push_back({ root[i][0], tip[i][0], tip[i][1], group });
		solver.dynamicTriangles.push_back({ root[i][0], tip[i][1], root[i][1], group });
	}
}

void PaddleWheel::draw(const PBDSolver& solver, std::vector<RenderObject>& scene, Mesh* boxMesh, Mesh* rodMesh) const {
	for (int i = 0; i < numPaddles; i++) {
		scene.push_back({ boxMesh, plankModel(
			solver.particles[root[i][0]].pos, solver.particles[root[i][1]].pos,
			solver.particles[tip[i][0]].pos, solver.particles[tip[i][1]].pos, 0.04f) });
	}
	// Covers paddle roots
	scene.push_back({ rodMesh, rodModel(solver.particles[hinge[0]].pos, solver.particles[hinge[1]].pos, 0.15f) });
}