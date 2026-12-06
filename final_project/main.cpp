#include "mesh.hpp"
#include "shader.hpp"
#include "framebuffer.hpp"
#include "ubo.hpp"
#include "pbd.hpp"
#include "cubemap.hpp"
#include "render_object.hpp"
#include "obstacles.hpp"

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <SDL3/SDL.h>
#include <fstream>
#include <random>
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#include <GL/glew.h>
#endif
#include <SDL3/SDL_opengl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

constexpr int RESX = 1920;
constexpr int RESY = 1080;

struct TrackPiece {
	Mesh* mesh;
	std::string file;
	glm::mat4 end; // transform from this piece's start to its end (OpenGL coords)
	glm::mat4 offset = glm::mat4(1.0f); // where the mesh sits relative to the piece's start
	float width = 1.2f; // outer width, used to size the backstop in front of it
	float wallHeight = 0.3f; // used to size the backstop in front of it
};

int main(int argc, char** argv)
{
	//Window is created dynamically, so we use a window pointer
	SDL_Window* window = nullptr;
	SDL_GLContext context;//This is our instance of OpenGL, it will be bound to a window

	//This is just us initializing SDL with features we want
	//	In this case, just video support
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		std::cerr << "Failed to initialize SDL: " << SDL_GetError();
		return 1;
	}

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

	//If no failure occurred, then we can build the window
	//	The last argument are boolean flags we will append to in the future
	window = SDL_CreateWindow("Marble Race", RESX, RESY, SDL_WINDOW_OPENGL | SDL_WINDOW_INPUT_FOCUS);
	if (window == nullptr)
	{
		std::cerr << "Failed to create window: " << SDL_GetError();
		SDL_Quit();
		return 2;
	}
	context = SDL_GL_CreateContext(window);
	SDL_GL_SetSwapInterval(1);
#ifdef __APPLE__
	//Not much going on, but the else below is for more than one OS :)
#else
	glewExperimental = true;
	GLenum glewErr = glewInit();
	if (glewErr != GLEW_OK)
	{
		std::cerr << "Glew error: " << glewGetErrorString(glewErr);
		SDL_GL_DestroyContext(context);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 3;
	}
#endif

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
	glClearDepth(1.0f);
	glClearColor(0.5f, 0.5f, 0.5f, 1.0f);

	// This code in block so that mesh and shader destructors run before
	// GL_DestroyContext
	{
		// Make array of texture file paths
		std::vector<std::string> texturePaths1 = {
			"grassDiffuse.bmp",
			"grassNorm.bmp"
		};
		std::vector<std::string> texturePaths2 = {
			"trackOrange.bmp",
			"trackNorm.bmp"
		};

		// Load meshes, textures, and shaders
		Mesh sphereRed("Sphere.txt", { "marbleRed.bmp", "marbleNorm.bmp" });
		Mesh sphereBlue("Sphere.txt", { "marbleBlue.bmp", "marbleNorm.bmp" });
		Mesh sphereGreen("Sphere.txt", { "marbleGreen.bmp", "marbleNorm.bmp" });
		Mesh sphereYellow("Sphere.txt", { "marbleYellow.bmp", "marbleNorm.bmp" });
		Mesh suzanneRed("Suzanne.txt", { "marbleRed.bmp", "marbleNorm.bmp" });
		Mesh suzanneBlue("Suzanne.txt", { "marbleBlue.bmp", "marbleNorm.bmp" });
		Mesh suzanneGreen("Suzanne.txt", { "marbleGreen.bmp", "marbleNorm.bmp" });
		Mesh suzanneYellow("Suzanne.txt", { "marbleYellow.bmp", "marbleNorm.bmp" });
		Mesh bunnyRed("stanfordBunny.txt", { "marbleRed.bmp", "marbleNorm.bmp" });
		Mesh bunnyBlue("stanfordBunny.txt", { "marbleBlue.bmp", "marbleNorm.bmp" });
		Mesh bunnyGreen("stanfordBunny.txt", { "marbleGreen.bmp", "marbleNorm.bmp" });
		Mesh bunnyYellow("stanfordBunny.txt", { "marbleYellow.bmp", "marbleNorm.bmp" });

		// Marble shapes (number keys switch between them)
		std::vector<std::vector<Mesh*>> marbleShapes = {
			{ &sphereRed, &sphereBlue, &sphereGreen, &sphereYellow },
			{ &suzanneRed, &suzanneBlue, &suzanneGreen, &suzanneYellow },
			{ &bunnyRed, &bunnyBlue, &bunnyGreen, &bunnyYellow }
		};
		size_t currentShape = 0;

		Mesh floor("Floor.txt", texturePaths1);
		Mesh straightMesh("Straight.txt", texturePaths2);
		Mesh dropMesh("Drop.txt", texturePaths2);
		Mesh curveLMesh("CurveL.txt", texturePaths2);
		Mesh curveRMesh("CurveR.txt", texturePaths2);
		Mesh funnelMesh("Funnel.txt", texturePaths2);
		Mesh backstopMesh("Backstop.txt", texturePaths2);
		Mesh rodMesh("Rod.txt", texturePaths2);
		Mesh bobMesh("Sphere.txt", texturePaths2);
		Mesh forkMesh("Fork.txt", texturePaths2);
		Mesh boxMesh("Box.txt", texturePaths2);
		Mesh chuteMesh("Chute.txt", texturePaths2);

		glm::mat4 floorModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -2.0f, 0.0f));
		std::vector<RenderObject> scene = {
			{ &floor, glm::scale(floorModel, glm::vec3(480.0f, 1.0f, 480.0f)), 0.0f, 0.0f }
		};

		TrackPiece straight{ &straightMesh, "Straight.txt", glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, 0.0f, 0.0f)) };
		TrackPiece drop{ &dropMesh, "Drop.txt", glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, -0.75f, 0.0f)) };
		TrackPiece curveL{ &curveLMesh, "CurveL.txt",
			glm::rotate(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.0f, -1.5f)), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f)) };
		TrackPiece curveR{ &curveRMesh, "CurveR.txt",
			glm::rotate(glm::translate(glm::mat4(1.0f), glm::vec3(1.5f, 0.0f, 1.5f)), glm::radians(-90.0f), glm::vec3(0.0f, 1.0f, 0.0f)) };
		TrackPiece funnel{ &funnelMesh, "Funnel.txt",
			glm::translate(glm::mat4(1.0f), glm::vec3(1.0f, -2.25f, 0.0f)),    // end: next piece starts under the spout
			glm::translate(glm::mat4(1.0f), glm::vec3(1.4f, -1.75f, 0.0f)) };  // offset: funnel ahead and below
		TrackPiece fork{ &forkMesh, "Fork.txt",
			glm::translate(glm::mat4(1.0f), glm::vec3(2.6f, -0.9f, 0.0f)),   // end: lane floor at the far end (offset + slope)
			glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.3f, 0.0f)) };  // offset: sit lower under the spout
		TrackPiece chute{ &chuteMesh, "Chute.txt", glm::translate(glm::mat4(1.0f), glm::vec3(2.6f, -1.5f, 0.0f)) };
		fork.width = 2.4f;
		fork.wallHeight = 0.6f;

		// Before the branch
		std::vector<TrackPiece> course1 = {
			funnel, drop, straight, curveL, drop, curveL, drop, straight, curveR,
			drop, curveR, drop, curveR, drop, curveR, drop, curveR, drop, curveR,
			straight, funnel, fork
		};
		std::vector<TrackPiece> branchA = { straight, drop, straight, straight };
		std::vector<TrackPiece> branchB = { curveR, curveL, drop, curveL, curveR };
		// After the merge
		std::vector<TrackPiece> course2 = {
			funnel, drop, straight, curveL,
			chute, drop, curveL, drop, curveR, drop, straight, curveR, drop,
			curveR, drop, straight, curveR, straight,
			chute, drop, curveL, drop, straight,
			curveL, drop, straight, curveL, drop, straight,
			curveL, drop, straight, curveL, drop,
			straight, straight, straight, straight
		};

		PBDSolver solver;

		// Place a list of pieces end to end starting at 'cursor'; records each piece's start, returns where it ends
		auto placePieces = [&](const std::vector<TrackPiece>& pieces, glm::mat4 cursor, std::vector<glm::mat4>& starts) {
			for (size_t i = 0; i < pieces.size(); i++) {
				starts.push_back(cursor);
				glm::mat4 model = cursor * pieces[i].offset;
				scene.push_back({ pieces[i].mesh, model });
				solver.addTriangleMesh(pieces[i].file, model);
				cursor = cursor * pieces[i].end;

				// Close the open start of the piece after a funnel
				if (pieces[i].mesh == &funnelMesh && i + 1 < pieces.size()) {
					glm::mat4 backstopModel = cursor * pieces[i + 1].offset *
						glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, pieces[i + 1].wallHeight / 0.3f, pieces[i + 1].width / 1.2f));
					scene.push_back({ &backstopMesh, backstopModel });
					solver.addTriangleMesh("Backstop.txt", backstopModel);
				}
			}
			return cursor;
		};

		const glm::vec3 courseStart(-10.6f, 25.15f, 5.0f);
		std::vector<glm::mat4> starts1, startsA, startsB, starts2;
		placePieces(course1, glm::translate(glm::mat4(1.0f), courseStart), starts1);

		glm::mat4 forkStart = starts1.back();
		glm::mat4 endA = placePieces(branchA, forkStart * glm::translate(glm::mat4(1.0f), glm::vec3(2.6f, -0.9f, -0.6f)), startsA);
		glm::mat4 endB = placePieces(branchB, forkStart * glm::translate(glm::mat4(1.0f), glm::vec3(2.6f, -0.9f, 0.6f)), startsB);

		glm::mat4 mergeStart = endA;
		mergeStart[3] = 0.5f * (endA[3] + endB[3]);

		glm::mat4 courseEnd = placePieces(course2, mergeStart, starts2);

		// Wall at the end
		scene.push_back({ &backstopMesh, courseEnd });
		solver.addTriangleMesh("Backstop.txt", courseEnd);

		// Set up PBD
		Particle marble;
		marble.velocity = glm::vec3(0.0f);
		marble.radius = 0.2f;
		marble.invMass = 1.0f;

		std::mt19937 rng(std::random_device{}());
		std::uniform_real_distribution<float> randomNudge(-0.1f, 0.1f);
		// Marble spawn loop
		const size_t numMarbles = 48;
		const size_t perRing = 12;
		const float ringRadius = 1.1f;
		for (int i = 0; i < numMarbles; i++) {
			size_t layer = i / perRing;
			size_t slot = i % perRing;
			float angle = (slot + 0.5f * (layer % 2)) * 6.2832f / perRing;
			marble.pos = marble.prevPos = glm::vec3(courseStart.x + 1.4f + ringRadius * std::cos(angle),
				courseStart.y + 0.35f + layer * 0.5f,
				courseStart.z + ringRadius * std::sin(angle));
			marble.velocity = glm::vec3(randomNudge(rng), 0.0f, randomNudge(rng));
			solver.particles.push_back(marble);
		}

		// Obstacles: index = position of the track piece in its list
		Pendulum pendulum1(solver, startsA[2], 2.0f, glm::radians(140.0f));
		Pendulum pendulum2(solver, starts2[2], 2.0f, glm::radians(80.0f));
		Pendulum pendulum3(solver, starts2[10], 2.0f, glm::radians(120.0f));
		Pendulum pendulum4(solver, starts2[22], 2.0f, glm::radians(130.0f));
		Pendulum pendulum5(solver, starts2[28], 2.0f, glm::radians(170.0f));
		Seesaw seesaw(solver, starts1[21] * fork.offset, 1);
		PaddleWheel paddleWheel1(solver, starts2[4], 2);
		PaddleWheel paddleWheel2(solver, starts2[18], 3);

		std::vector<Particle> initialParticles = solver.particles; // snapshot for reset

		Mesh screen("Screen.txt", {});

		Shader geometry("geo.vert", "geo.frag", {"albedo", "normal"}, 3);
		Shader shadow("shadow.vert", "shadow.frag", {});
		std::vector<std::string> texture_names = { "color", "gbuff_normal", "position", "shadowMap" };
		Shader lighting("light.vert", "light.frag", texture_names);
		Cubemap skybox({ "skybox/px.bmp", "skybox/nx.bmp", "skybox/py.bmp",
				 "skybox/ny.bmp", "skybox/pz.bmp", "skybox/nz.bmp" });
		
		// Set up camera
		glm::vec3 cameraPos = glm::vec3(22.6f, 26.7f, 23.8f);
		glm::vec3 startDir = glm::normalize(glm::vec3(-0.3f, 13.3f, -6.8f) - cameraPos);
		float yaw = std::atan2(startDir.z, startDir.x);
		float pitch = std::asin(startDir.y);
		const float moveSpeed = 6.0f; // meters per second
		const float turnSpeed = 1.25f; // radians per second
		bool following = false;
		size_t followIndex = 0;
		const float followDistance = 4.0f;

		// Construct view and projection matrices
		glm::mat4 view = glm::lookAt(cameraPos, cameraPos + startDir, glm::vec3(0.0f, 1.0f, 0.0f));
		glm::mat4 projection = glm::perspective(
			glm::radians(45.0f),
			static_cast<float>(RESX) / static_cast<float>(RESY),
			0.1f,
			2000.0f
		);

		// Construct light matrices based on skybox's sun
		glm::vec3 lightDir = glm::vec3(0.44f, -0.4f, -0.8f);
		glm::vec3 lightTarget = glm::vec3(-0.3f, 13.3f, -6.8f);
		glm::mat4 lightView = glm::lookAt(
			lightTarget - 30.0f * lightDir,
			lightTarget,
			glm::vec3(0.0f, 1.0f, 0.0f)
		);
		glm::mat4 lightOrtho = glm::ortho(
			-9.5f, 11.0f,    // left, right
			-16.0f, 8.5f,    // bottom, top
			9.0f, 87.0f      // near, far
		);

		// Set up uniform buffer objects (UBOs)
		// Camera UBO at binding point 0: view at index 0, projection at index 1
		UBO<glm::mat4, 2> matrices(0);
		matrices.updateData(view, 0);
		matrices.updateData(projection, 1);
		matrices.linkToProgram(geometry.getProgram(), "Matrices");

		// Light UBO at binding point 1: lightView at index 0, lightOrtho at index 1
		UBO<glm::mat4, 2> lightMatrices(1);
		lightMatrices.updateData(lightView, 0);
		lightMatrices.updateData(lightOrtho, 1);
		lightMatrices.linkToProgram(shadow.getProgram(), "LightMatrices");
		lightMatrices.linkToProgram(lighting.getProgram(), "LightMatrices");

		// Make FBOs
		Framebuffer gBuffer{ 3, RESX, RESY };
		if (!geometry.canDrawTo(gBuffer)) {
			throw std::runtime_error("Geometry shader outputs don't match the gBuffer");
		}
		Framebuffer sBuffer{ 1, 2048, 2048 };
		if (!shadow.canDrawTo(sBuffer)) {
			throw std::runtime_error("Shadow shader outputs don't match the sBuffer");
		}

		const float PHYSICS_DT = 1.0f / 165.0f;
		float accumulator = 0.0f;
		Uint64 lastTime = SDL_GetTicksNS();

		// SDL event loop
		SDL_Event e;
		float mouseX = 0.0f, mouseY = 0.0f;
		bool quit = false;
		bool unpaused = false;

		// Controls guide
		std::cout << "\n=== Marble Race Controls ===\n"
			<< "  T          start / pause the race\n"
			<< "  Space      reset the race\n"
			<< "  1 / 2 / 3  marble shape: spheres / Suzannes / bunnies\n"
			<< "\n"
			<< "  Camera\n"
			<< "  W A S D    move\n"
			<< "  Q / E      down / up\n"
			<< "  Arrows     look around\n"
			<< "  F          toggle following a marble\n"
			<< "  [ / ]      previous / next marble to follow\n"
			<< "============================\n" << std::endl;

		while (!quit)
		{
			// PBD update
			Uint64 now = SDL_GetTicksNS();
			float frameTime = (now - lastTime) / 1e9f;
			lastTime = now;

			if (unpaused) {
				accumulator += std::min(frameTime, 0.25f);

				while (accumulator >= PHYSICS_DT) {
					solver.step(PHYSICS_DT);
					accumulator -= PHYSICS_DT;
				}
			}

			// Add spheres to the scene for particles
			std::vector<RenderObject> frameScene = scene;
			for (size_t i = 0; i < numMarbles; i++) {
				const Particle& p = solver.particles[i];
				glm::mat4 model = glm::translate(glm::mat4(1.0f), p.pos);
				model = model * glm::mat4_cast(p.orientation);
				model = glm::scale(model, glm::vec3(p.radius));
				frameScene.push_back({ marbleShapes[currentShape][i % 4], model, 1.0f });
			}
			// Draw obstacles
			pendulum1.draw(solver, frameScene, &rodMesh, &bobMesh);
			pendulum2.draw(solver, frameScene, &rodMesh, &bobMesh);
			pendulum3.draw(solver, frameScene, &rodMesh, &bobMesh);
			pendulum4.draw(solver, frameScene, &rodMesh, &bobMesh);
			pendulum5.draw(solver, frameScene, &rodMesh, &bobMesh);
			seesaw.draw(solver, frameScene, &boxMesh);
			paddleWheel1.draw(solver, frameScene, &boxMesh, &rodMesh);
			paddleWheel2.draw(solver, frameScene, &boxMesh, &rodMesh);

			SDL_GetMouseState(&mouseX, &mouseY);
			//std::cout << "mouse coords: " << mouseX << ' ' << mouseY << '\n';
			while (SDL_PollEvent(&e))
			{
				switch (e.type)
				{
				case SDL_EVENT_QUIT: quit = true; break;
				case SDL_EVENT_MOUSE_BUTTON_DOWN:
				{

					break;
				}
				case SDL_EVENT_MOUSE_BUTTON_UP:
				{

					break;
				}
				case SDL_EVENT_KEY_DOWN:
				{
					switch (e.key.key)
					{

					case SDLK_SPACE:
					{
						// Reset particles
						solver.particles = initialParticles;
						// New random nudges
						for (size_t i = 0; i < numMarbles; i++) {
							solver.particles[i].velocity = glm::vec3(randomNudge(rng), 0.0f, randomNudge(rng));
						}
						break;
					}
					case SDLK_T:
					{
						unpaused = !unpaused;
						break;
					}
					case SDLK_1: currentShape = 0; break; // spheres
					case SDLK_2: currentShape = 1; break; // Suzannes
					case SDLK_3: currentShape = 2; break; // bunnies
					case SDLK_F: following = !following; break;
					case SDLK_RIGHTBRACKET: followIndex = (followIndex + 1) % numMarbles; break;
					case SDLK_LEFTBRACKET: followIndex = (followIndex + numMarbles - 1) % numMarbles; break;
					}
					break;
				}
				}
			}

			// Camera: WASD moves along the ground, Q/E down/up, arrow keys look around
			const bool* keys = SDL_GetKeyboardState(nullptr);
			float dt = std::min(frameTime, 0.1f);

			if (keys[SDL_SCANCODE_LEFT])  yaw -= turnSpeed * dt;
			if (keys[SDL_SCANCODE_RIGHT]) yaw += turnSpeed * dt;
			// if following a marble, invert pitch controls
			float pitchDirection = following ? -1.0f : 1.0f;
			if (keys[SDL_SCANCODE_UP])    pitch += pitchDirection * turnSpeed * dt;
			if (keys[SDL_SCANCODE_DOWN])  pitch -= pitchDirection * turnSpeed * dt;
			pitch = glm::clamp(pitch, -1.5f, 1.5f); // stop just short of straight up/down

			glm::vec3 forward(std::cos(pitch) * std::cos(yaw), std::sin(pitch), std::cos(pitch) * std::sin(yaw));
			glm::vec3 flatForward = glm::normalize(glm::vec3(forward.x, 0.0f, forward.z));
			glm::vec3 right = glm::normalize(glm::cross(flatForward, glm::vec3(0.0f, 1.0f, 0.0f)));

			float step = moveSpeed * dt;
			glm::vec3 move(0.0f);
			if (keys[SDL_SCANCODE_W]) move += flatForward;
			if (keys[SDL_SCANCODE_S]) move -= flatForward;
			if (keys[SDL_SCANCODE_D]) move += right;
			if (keys[SDL_SCANCODE_A]) move -= right;
			if (keys[SDL_SCANCODE_E]) move.y += 1.0f;
			if (keys[SDL_SCANCODE_Q]) move.y -= 1.0f;
			if (following) {
				// Orbit marble
				cameraPos = solver.particles[followIndex].pos - forward * followDistance;
			}
			else if (glm::length(move) > 0.0f) {
				cameraPos += glm::normalize(move) * step;
			}

			view = glm::lookAt(cameraPos, cameraPos + forward, glm::vec3(0.0f, 1.0f, 0.0f));
			matrices.updateData(view, 0);

			// Geometry Pass
			gBuffer.bind();
			gBuffer.clear(0.5f, 0.5f, 0.5f);
			glEnable(GL_DEPTH_TEST);
			// Render meshes into GBuffer textures
			for (size_t i = 0; i < frameScene.size(); i++) {
				geometry.setFloat("reflectivity", frameScene[i].reflectivity);
				geometry.setFloat("specular", frameScene[i].specular);
				geometry.draw(*frameScene[i].mesh, frameScene[i].model);
			}

			// Shadow Pass
			sBuffer.bind();
			sBuffer.clear(1.0f, 1.0f, 1.0f);
			glEnable(GL_DEPTH_TEST);
			// Render meshes into sBuffer
			for (size_t i = 0; i < frameScene.size(); i++) {
				shadow.draw(*frameScene[i].mesh, frameScene[i].model);
			}

			// Lighting Pass
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glViewport(0, 0, RESX, RESY);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			glDisable(GL_DEPTH_TEST);

			// Upload lightDir to light.frag
			lighting.setVec3Array("lightDir", 1, glm::value_ptr(lightDir));

			// Fetch GBuffer texture handles from Framebuffer class
			std::vector<GLuint> textures = gBuffer.getTextures();
			textures.push_back(sBuffer.getTextures()[0]);

			// Send sky and camera to lighting pass
			lighting.setMat4("invViewProj", glm::inverse(projection* view));
			lighting.setVec3Array("cameraPos", 1, glm::value_ptr(cameraPos));
			glActiveTexture(GL_TEXTURE4);
			glBindTexture(GL_TEXTURE_CUBE_MAP, skybox.getTexture());
			lighting.setInt("skybox", 4);

			// Draw screen quad
			lighting.drawScreen(screen, textures);

			// Swap buffers
			SDL_GL_SwapWindow(window);
		}
	}

	//Clean up, usual FILO stack manner
	SDL_GL_DestroyContext(context);
	SDL_DestroyWindow(window);
	SDL_Quit();

	return 0;
}
