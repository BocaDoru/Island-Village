//
//  main.cpp
//  OpenGL Advances Lighting
//
//  Created by CGIS on 28/11/16.
//  Copyright � 2016 CGIS. All rights reserved.
//

#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Shader.hpp"
#include "Model3D.hpp"
#include "Camera.hpp"
#include "SkyBox.hpp"
#include "Terrain.hpp"

#include <iostream>
#include <cstdlib>
#include <ctime>
#include <algorithm>

int glWindowWidth = 1900;
int glWindowHeight = 1050;
int retina_width, retina_height;
GLFWwindow* glWindow = NULL;

const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;

glm::mat4 model;
GLuint modelLoc;
glm::mat4 view;
GLuint viewLoc;
glm::mat4 projection;
GLuint projectionLoc;
glm::mat3 normalMatrix;
GLuint normalMatrixLoc;
glm::mat4 lightRotation;

glm::vec3 lightDir;
GLuint lightDirLoc;
glm::vec3 lightColor;
GLuint lightColorLoc;

gps::Camera myCamera(
				glm::vec3(0.0f, 30.0f, 2.0f), 
				glm::vec3(0.0f, 0.0f, 0.0f),
				glm::vec3(0.0f, 1.0f, 0.0f));
float cameraSpeed = 0.1f;

bool pressedKeys[1024];
float angleY = 0.0f;
GLfloat lightAngle;

gps::Mesh* proceduralGround;
GLuint textureSandID;
GLuint textureGrassID;
GLuint textureRockID;
GLuint textureSnowID;

GLuint textureWaterID;

gps::Model3D lightCube;
gps::Model3D screenQuad;

gps::Shader myCustomShader;
gps::Shader lightShader;
gps::Shader screenQuadShader;
gps::Shader depthMapShader;

GLuint shadowMapFBO;
GLuint depthMapTexture;

bool showDepthMap;
bool fogEnabled = false;

bool wireframeView = false;
bool pointsView = false;

gps::SkyBox mySkyBox;
gps::Shader skyboxShader;

gps::TerrainConfig config;

struct HouseType {
	gps::Model3D* model;
	GLuint textureID;
	float radius;
	int chance;
};

struct HouseInstance {
	glm::mat4 matrix;
	int typeIndex;
};

std::vector<HouseType> houseTypes;
std::vector<HouseInstance> village;

struct TreeType {
	gps::Model3D* model;
	GLuint textureID;
};

struct TreeInstance {
	glm::mat4 matrix;
	int typeIndex;
};

std::vector<TreeType> treeTypes;
std::vector<TreeInstance> forest;

gps::Model3D millBody;
gps::Model3D millBlades;
GLuint millTexture;

struct WindmillInstance {
	glm::mat4 matrix;
	float rotationAngle;
};

std::vector<WindmillInstance> windmills;

bool presentationMode = false;
float presentationAngle = 0.0f;

float dayTime = 0.0f;
float daySpeed = 0.5f;

gps::Model3D bonfireModel; 
GLuint bonfireTextureID;

std::vector<glm::vec3> bonfirePositions;

const int MAX_BONFIRES = 10;

GLenum glCheckError_(const char *file, int line) {
	GLenum errorCode;
	while ((errorCode = glGetError()) != GL_NO_ERROR)
	{
		std::string error;
		switch (errorCode)
		{
		case GL_INVALID_ENUM:                  error = "INVALID_ENUM"; break;
		case GL_INVALID_VALUE:                 error = "INVALID_VALUE"; break;
		case GL_INVALID_OPERATION:             error = "INVALID_OPERATION"; break;
		case GL_OUT_OF_MEMORY:                 error = "OUT_OF_MEMORY"; break;
		case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
		}
		std::cout << error << " | " << file << " (" << line << ")" << std::endl;
	}
	return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

glm::vec3 getCameraPos(glm::mat4 viewMatrix) {
	glm::mat4 inverseView = glm::inverse(viewMatrix);

	return glm::vec3(inverseView[3]);
}

void windowResizeCallback(GLFWwindow* window, int width, int height) {
	fprintf(stdout, "window resized to width: %d , and height: %d\n", width, height);
	glWindowWidth = width;
	glWindowHeight = height;

	glfwGetFramebufferSize(window, &retina_width, &retina_height);

	glViewport(0, 0, retina_width, retina_height);

	if (retina_height > 0) {
		projection = glm::perspective(glm::radians(45.0f), (float)retina_width / (float)retina_height, 0.1f, 1000.0f);

		myCustomShader.useShaderProgram();
		glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

		lightShader.useShaderProgram();
		glUniformMatrix4fv(glGetUniformLocation(lightShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
	}
}

bool checkCollision(glm::vec3 playerPos) {
	float playerRadius = 0.1f;

	for (const auto& house : village) {
		glm::vec3 housePos = glm::vec3(house.matrix[3]);
		float collisionDist = houseTypes[house.typeIndex].radius * 0.5f + playerRadius;

		if (glm::distance(glm::vec2(playerPos.x, playerPos.z), glm::vec2(housePos.x, housePos.z)) < collisionDist) {
			return true;
		}
	}

	for (const auto& mill : windmills) {
		glm::vec3 millPos = glm::vec3(mill.matrix[3]);
		if (glm::distance(glm::vec2(playerPos.x, playerPos.z), glm::vec2(millPos.x, millPos.z)) < 1.0f) {
			return true;
		}
	}

	for (const auto& fire : bonfirePositions) {
		if (glm::distance(glm::vec2(playerPos.x, playerPos.z), glm::vec2(fire.x, fire.z)) < 1.0f) {
			return true;
		}
	}

	for (const auto& tree : forest) {
		glm::vec3 treePos = glm::vec3(tree.matrix[3]);
		if (glm::distance(glm::vec2(playerPos.x, playerPos.z), glm::vec2(treePos.x, treePos.z)) < 1.0f) {
			return true;
		}
	}

	if (abs(playerPos.x) > 125.0f || abs(playerPos.z) > 125.0f) return true;

	return false;
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GL_TRUE);

	if (key == GLFW_KEY_M && action == GLFW_PRESS)
		showDepthMap = !showDepthMap;

	if (key == GLFW_KEY_F && action == GLFW_PRESS)
		fogEnabled = !fogEnabled;

	if (key == GLFW_KEY_Z && action == GLFW_PRESS) {
		wireframeView = !wireframeView;

		if (wireframeView) {
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		}
		else {
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		}
	}

	if (key == GLFW_KEY_X && action == GLFW_PRESS) {
		pointsView = !pointsView;

		if (pointsView)
			glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
		else
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}

	if (key == GLFW_KEY_P && action == GLFW_PRESS)
		presentationMode = !presentationMode;

	if (key >= 0 && key < 1024)
	{
		if (action == GLFW_PRESS)
			pressedKeys[key] = true;
		else if (action == GLFW_RELEASE)
			pressedKeys[key] = false;
	}
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
	static bool firstMouse = true;
	static float lastX = glWindowWidth / 2.0f;
	static float lastY = glWindowHeight / 2.0f;
	static float sensitivity = 0.25f;

	if (firstMouse) {
		lastX = xpos;
		lastY = ypos;
		firstMouse = false;
	}

	float xoffset = lastX - xpos;

	float yoffset = lastY - ypos;

	lastX = xpos;
	lastY = ypos;

	xoffset *= sensitivity;
	yoffset *= sensitivity;

	myCamera.rotate(yoffset, xoffset);
}

void processMovement()
{
	if (pressedKeys[GLFW_KEY_Q]) {
		angleY -= 1.0f;		
	}

	if (pressedKeys[GLFW_KEY_E]) {
		angleY += 1.0f;		
	}

	if (pressedKeys[GLFW_KEY_J]) {
		lightAngle -= 1.0f;		
	}

	if (pressedKeys[GLFW_KEY_L]) {
		lightAngle += 1.0f;
	}
	glm::vec3 oldPos = getCameraPos(myCamera.getViewMatrix());

	if (pressedKeys[GLFW_KEY_W]) {
		myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
		glm::vec3 newPos = getCameraPos(myCamera.getViewMatrix());
		if (checkCollision(newPos)) {
			myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
		}
	}

	if (pressedKeys[GLFW_KEY_S]) {
		myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
		glm::vec3 newPos = getCameraPos(myCamera.getViewMatrix());
		if (checkCollision(newPos)) {
			myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
		}
	}

	if (pressedKeys[GLFW_KEY_A]) {
		myCamera.move(gps::MOVE_LEFT, cameraSpeed);
		glm::vec3 newPos = getCameraPos(myCamera.getViewMatrix());
		if (checkCollision(newPos)) {
			myCamera.move(gps::MOVE_RIGHT, cameraSpeed);
		}
	}

	if (pressedKeys[GLFW_KEY_D]) {
		myCamera.move(gps::MOVE_RIGHT, cameraSpeed);
		glm::vec3 newPos = getCameraPos(myCamera.getViewMatrix());
		if (checkCollision(newPos)) {
			myCamera.move(gps::MOVE_LEFT, cameraSpeed);
		}
	}
}

bool initOpenGLWindow()
{
	if (!glfwInit()) {
		fprintf(stderr, "ERROR: could not start GLFW3\n");
		return false;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    
    
    //window scaling for HiDPI displays
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);

    //for sRBG framebuffer
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);

    //for antialising
    glfwWindowHint(GLFW_SAMPLES, 4);

	glWindow = glfwCreateWindow(glWindowWidth, glWindowHeight, "OpenGL Shader Example", NULL, NULL);
	if (!glWindow) {
		fprintf(stderr, "ERROR: could not open window with GLFW3\n");
		glfwTerminate();
		return false;
	}

	glfwSetWindowSizeCallback(glWindow, windowResizeCallback);
	glfwSetKeyCallback(glWindow, keyboardCallback);
	glfwSetCursorPosCallback(glWindow, mouseCallback);

	glfwMakeContextCurrent(glWindow);

	glfwSwapInterval(1);

#if not defined (__APPLE__)
    // start GLEW extension handler
    glewExperimental = GL_TRUE;
    glewInit();
#endif

	// get version info
	const GLubyte* renderer = glGetString(GL_RENDERER); // get renderer string
	const GLubyte* version = glGetString(GL_VERSION); // version as a string
	printf("Renderer: %s\n", renderer);
	printf("OpenGL version supported %s\n", version);

	//for RETINA display
	glfwGetFramebufferSize(glWindow, &retina_width, &retina_height);

	return true;
}

void initOpenGLState()
{
	glClearColor(0.3f, 0.3f, 0.3f, 1.0f);
	glViewport(0, 0, retina_width, retina_height);

	glEnable(GL_DEPTH_TEST); // enable depth-testing
	glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
	glEnable(GL_CULL_FACE); // cull face
	glCullFace(GL_BACK); // cull back face
	glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_FRAMEBUFFER_SRGB);
}

void loadTreeModel(std::string objPath, std::string texPath) {
	TreeType newType;

	newType.model = new gps::Model3D();
	newType.model->LoadModel(objPath);

	gps::Model3D tempLoader;
	newType.textureID = tempLoader.ReadTextureFromFile(texPath.c_str());

	treeTypes.push_back(newType);
}

void loadHouseModel(std::string objPath, std::string texPath, float collisionRadius, int chance) {
	HouseType newType;
	newType.model = new gps::Model3D();
	newType.model->LoadModel(objPath);

	gps::Model3D tempLoader;
	newType.textureID = tempLoader.ReadTextureFromFile(texPath.c_str());
	newType.radius = collisionRadius;
	newType.chance = chance;

	houseTypes.push_back(newType);
}

bool isSpotValid(float x, float z, float radius, float& outY) {
	float h = gps::getHeight(x, z, config);

	if (h < config.oceanFloor + 1.0f || h > 20.0f) return false;

	float h1 = gps::getHeight(x + radius, z, config);
	float h2 = gps::getHeight(x - radius, z, config);
	float h3 = gps::getHeight(x, z + radius, config);
	float h4 = gps::getHeight(x, z - radius, config);

	float maxDiff = 0.0f;
	maxDiff = std::max(maxDiff, std::abs(h - h1));
	maxDiff = std::max(maxDiff, std::abs(h - h2));
	maxDiff = std::max(maxDiff, std::abs(h - h3));
	maxDiff = std::max(maxDiff, std::abs(h - h4));

	if (maxDiff > 0.8f) return false;

	outY = h;
	return true;
}

bool analyzeSector(glm::vec2 center, float scanRadius) {
	int samples = 10;
	float totalSlope = 0.0f;
	float avgHeight = 0.0f;
	int waterHits = 0;

	for (int i = 0; i < samples; i++) {
		float rX = center.x + ((rand() % (int)scanRadius) - (scanRadius / 2.0f));
		float rZ = center.y + ((rand() % (int)scanRadius) - (scanRadius / 2.0f));

		float h = gps::getHeight(rX, rZ, config);

		if (h < 0.5f) waterHits++;

		float hNeighbor = gps::getHeight(rX + 2.0f, rZ, config);
		totalSlope += std::abs(h - hNeighbor);

		avgHeight += h;
	}

	if (waterHits > 3) return false;

	if (totalSlope > 5.0f) return false;

	if ((avgHeight / samples) > 25.0f) return false;

	return true;
}

void generateVillage(int targetHouseCount, glm::vec2 center, float radius) {
	int attempts = 0;

	WindmillInstance mill;
	for (int i = 0; i < 50; i++) {

		float rX = center.x + ((rand() % (int)radius) - (radius / 2.0f));
		float rZ = center.y + ((rand() % (int)radius) - (radius / 2.0f));

		float y = 0;
		if (!isSpotValid(rX, rZ, 5.0f, y)) continue;

		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, glm::vec3(rX, y - 1.0f, rZ));

		float randomRot = (float)(rand() % 360);
		model = glm::rotate(model, glm::radians(randomRot), glm::vec3(0, 1, 0));

		mill.matrix = model;
		mill.rotationAngle = randomRot;
		windmills.push_back(mill);

		HouseInstance collisionDummy;
		collisionDummy.matrix = model;
		collisionDummy.typeIndex = 0;
		village.push_back(collisionDummy);

		break;
	}

	glm::vec3 millPos = glm::vec3(mill.matrix[3]);
	glm::vec3 firePos = millPos + glm::vec3(2.0f, 0.0f, 2.0f);

	firePos.y = gps::getHeight(firePos.x, firePos.z, config) - 1.0f;

	bonfirePositions.push_back(firePos);

	int startSize = village.size();

	int maxAttempts = targetHouseCount * 100;

	int totalChance = 0;
	for (const auto& h : houseTypes) {
		totalChance += h.chance;
	}

	while ((village.size() - startSize) < targetHouseCount && attempts < maxAttempts) {
		attempts++; 
		int randomTicket = rand() % totalChance;

		int typeID = -1;
		int currentSum = 0;

		for (int i = 0; i < houseTypes.size(); i++) {
			currentSum += houseTypes[i].chance;
			if (randomTicket < currentSum) {
				typeID = i;
				break;
			}
		}

		float houseRadius = houseTypes[typeID].radius;

		float rX = center.x + ((rand() % (int)radius) - (radius / 2.0f)) + ((rand() % (int)radius) - (radius / 2.0f));
		float rZ = center.y + ((rand() % (int)radius) - (radius / 2.0f)) + ((rand() % (int)radius) - (radius / 2.0f));

		float y = 0;
		if (!isSpotValid(rX, rZ, 2.0f, y)) continue;

		bool collision = false;
		for (const auto& house : village) {
			glm::vec3 otherPos = glm::vec3(house.matrix[3]);
			float dist = glm::distance(glm::vec2(rX, rZ), glm::vec2(otherPos.x, otherPos.z));

			float minSafeDist = houseRadius + houseTypes[house.typeIndex].radius + 0.5f;

			if (dist < minSafeDist) {
				collision = true;
				break;
			}
		}
		if (collision) continue;

		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, glm::vec3(rX, y - 1.0f, rZ));

		float angle = (float)(rand() % 360);
		model = glm::rotate(model, glm::radians(angle), glm::vec3(0, 1, 0));

		HouseInstance newHouse;
		newHouse.matrix = model;
		newHouse.typeIndex = typeID;
		village.push_back(newHouse);
	}

	std::cout << "City Generation: Targeted " << targetHouseCount << ", Built " << village.size()
		<< " (Attempts: " << attempts << ")" << std::endl;
}

void generateWorld() {
	village.clear();
	windmills.clear();

	float mapSize = 256.0f;
	int gridSize = 4;
	float sectorSize = mapSize / gridSize;

	std::cout << "Scanning world for village sites..." << std::endl;

	for (int x = 0; x < gridSize; x++) {
		for (int z = 0; z < gridSize; z++) {
			float centerX = (x * sectorSize) - (mapSize / 2.0f) + (sectorSize / 2.0f);
			float centerZ = (z * sectorSize) - (mapSize / 2.0f) + (sectorSize / 2.0f);
			glm::vec2 sectorCenter(centerX, centerZ);

			if (analyzeSector(sectorCenter, sectorSize * 0.8f)) {

				std::cout << "  -> Found valid site at (" << centerX << ", " << centerZ << ")" << std::endl;

				int houses = 8 + (rand() % 8);

				generateVillage(houses, sectorCenter, 30.0f);
			}
		}
	}
}

void generateNature(int numTrees) {
	forest.clear();
	std::cout << "Planting forest..." << std::endl;

	int maxAttempts = numTrees * 10;
	int attempts = 0;

	float mapLimit = 120.0f;

	while (forest.size() < numTrees && attempts < maxAttempts) {
		attempts++;

		float rX = ((rand() % 2400) / 10.0f) - 120.0f;
		float rZ = ((rand() % 2400) / 10.0f) - 120.0f;

		float y = gps::getHeight(rX, rZ, config);

		if (y < config.oceanFloor + 1.0f) continue;

		float yNeighbor = gps::getHeight(rX + 1.0f, rZ, config);
		if (abs(y - yNeighbor) > 1.0f) continue;

		bool hitHouse = false;
		for (const auto& house : village) {
			glm::vec3 hPos = glm::vec3(house.matrix[3]);
			if (glm::distance(glm::vec2(rX, rZ), glm::vec2(hPos.x, hPos.z)) < 6.0f) {
				hitHouse = true;
				break;
			}
		}
		if (hitHouse) continue;

		TreeInstance newTree;
		newTree.typeIndex = rand() % treeTypes.size();

		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, glm::vec3(rX, y - 1.0f, rZ));

		float angle = (float)(rand() % 360);
		model = glm::rotate(model, glm::radians(angle), glm::vec3(0, 1, 0));

		float scale = 0.8f + ((rand() % 40) / 100.0f);
		model = glm::scale(model, glm::vec3(scale));

		newTree.matrix = model;
		forest.push_back(newTree);
	}

	std::cout << "Nature Generated: " << forest.size() << " trees planted." << std::endl;
}

void initObjects() {
	srand((unsigned int)time(NULL));

	float seedX = (rand() % 20000) - 10000.0f;
	float seedZ = (rand() % 20000) - 10000.0f;

	config.oceanFloor = 2.0f;

	config.offset = glm::vec2(seedX, seedZ);

	gps::NoiseLayer continent;
	continent.frequency = 0.02f;
	continent.amplitude = 10.0f;
	continent.exponent = 1.5f;
	continent.octaves = 2;
	continent.persistence = 0.5f;
	continent.lacunarity = 2.0f;
	continent.maskByPrevious = false;
	config.layers.push_back(continent);

	gps::NoiseLayer continent2;
	continent2.frequency = 0.03f;
	continent2.amplitude = 15.0f;
	continent2.exponent = 1.8f;
	continent2.octaves = 3;
	continent2.persistence = 0.75f;
	continent2.lacunarity = 2.0f;
	continent2.maskByPrevious = true;
	config.layers.push_back(continent2);

	gps::NoiseLayer mountains;
	mountains.frequency = 0.07f;
	mountains.amplitude = 45.0f;
	mountains.exponent = 2.5f;
	mountains.octaves = 4;
	mountains.persistence = 0.2f;
	mountains.lacunarity = 2.0f;
	mountains.maskByPrevious = true;
	config.layers.push_back(mountains);

	gps::Model3D tempLoader; 
	textureSandID = tempLoader.ReadTextureFromFile("resources/sand.png");
	textureGrassID = tempLoader.ReadTextureFromFile("resources/grass.png");
	textureRockID = tempLoader.ReadTextureFromFile("resources/rock.png");
	textureSnowID = tempLoader.ReadTextureFromFile("resources/snow.png");

	textureWaterID = tempLoader.ReadTextureFromFile("resources/water.png");

	proceduralGround = new gps::Mesh(gps::generateTerrain(256, 256, 1.0f, config));

	loadHouseModel("objects/Bell_Tower/Bell_Tower.obj", "objects/Bell_Tower/Baked_Output.png", 2.0f, 5);
	loadHouseModel("objects/Blacksmith/Blacksmith.obj", "objects/Blacksmith/Baked_Output.png", 2.0f, 20);
	loadHouseModel("objects/House_1/House_1.obj", "objects/House_1/Baked_Output.png", 2.0f, 100);
	loadHouseModel("objects/House_2/House_2.obj", "objects/House_2/Baked_Output.png", 2.0f, 100);
	loadHouseModel("objects/House_3/House_3.obj", "objects/House_3/Baked_Output.png", 2.0f, 30);
	loadHouseModel("objects/House_4/House_4.obj", "objects/House_4/Baked_Output.png", 2.0f, 50);
	loadHouseModel("objects/Inn/Inn.obj", "objects/Inn/Baked_Output.png", 2.0f, 25);
	loadHouseModel("objects/Sawmill/Sawmill.obj", "objects/Sawmill/Baked_Output.png", 2.0f, 25);
	loadHouseModel("objects/Stable/Stable.obj", "objects/Stable/Baked_Output.png", 2.0f, 50);

	loadTreeModel("objects/Tree/Tree1/Tree_1.obj", "objects/Tree/Tree1/Baked_Output.png");
	loadTreeModel("objects/Tree/Tree2/Tree_2.obj", "objects/Tree/Tree2/Baked_Output.png");
	loadTreeModel("objects/Tree/Tree3/Tree_3.obj", "objects/Tree/Tree3/Baked_Output.png");
	loadTreeModel("objects/Tree/Tree4/Tree_4.obj", "objects/Tree/Tree4/Baked_Output.png");
	loadTreeModel("objects/Tree/Tree5/Tree_5.obj", "objects/Tree/Tree5/Baked_Output.png");

	millBody.LoadModel("objects/Mill/Mill_Body.obj");
	millBlades.LoadModel("objects/Mill/Mill_Blades.obj");
	millTexture = tempLoader.ReadTextureFromFile("objects/Mill/Baked_Output.png");

	bonfireModel.LoadModel("objects/Bonfire/Bonfire_Lit.obj");
	bonfireTextureID = tempLoader.ReadTextureFromFile("objects/Bonfire/Baked_Output.png");

	bonfirePositions.clear();


	lightCube.LoadModel("objects/cube/cube.obj");
	screenQuad.LoadModel("objects/quad/quad.obj");

	generateWorld();
	generateNature(2000);
}

void initSkybox()
{
	std::vector<const GLchar*> faces;
	faces.push_back("skybox/right.tga");
	faces.push_back("skybox/left.tga");
	faces.push_back("skybox/top.tga");
	faces.push_back("skybox/bottom.tga");
	faces.push_back("skybox/back.tga");
	faces.push_back("skybox/front.tga");
	mySkyBox.Load(faces);
}

void initShaders() {
	myCustomShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
	myCustomShader.useShaderProgram();
	lightShader.loadShader("shaders/lightCube.vert", "shaders/lightCube.frag");
	lightShader.useShaderProgram();
	screenQuadShader.loadShader("shaders/screenQuad.vert", "shaders/screenQuad.frag");
	screenQuadShader.useShaderProgram();
	depthMapShader.loadShader("shaders/depthMap.vert", "shaders/depthMap.frag");
	depthMapShader.useShaderProgram();
	skyboxShader.loadShader("shaders/skyboxShader.vert", "shaders/skyboxShader.frag");
	skyboxShader.useShaderProgram();
}

void initUniforms() {
	myCustomShader.useShaderProgram();

	model = glm::mat4(1.0f);
	modelLoc = glGetUniformLocation(myCustomShader.shaderProgram, "model");
	glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

	view = myCamera.getViewMatrix();
	viewLoc = glGetUniformLocation(myCustomShader.shaderProgram, "view");
	glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
	
	normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	normalMatrixLoc = glGetUniformLocation(myCustomShader.shaderProgram, "normalMatrix");
	glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
	
	projection = glm::perspective(glm::radians(45.0f), (float)retina_width / (float)retina_height, 0.1f, 1000.0f);
	projectionLoc = glGetUniformLocation(myCustomShader.shaderProgram, "projection");
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

	lightDir = glm::vec3(0.0f, 80.0f, 80.0f);
	lightRotation = glm::rotate(glm::mat4(1.0f), glm::radians(lightAngle), glm::vec3(0.0f, 1.0f, 0.0f));
	lightDirLoc = glGetUniformLocation(myCustomShader.shaderProgram, "lightDir");	
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(glm::inverseTranspose(glm::mat3(view * lightRotation)) * lightDir));

	lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
	lightColorLoc = glGetUniformLocation(myCustomShader.shaderProgram, "lightColor");
	glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

	lightShader.useShaderProgram();
	glUniformMatrix4fv(glGetUniformLocation(lightShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
}

void initFBO() {
	glGenFramebuffers(1, &shadowMapFBO);

	glGenTextures(1, &depthMapTexture);
	glBindTexture(GL_TEXTURE_2D, depthMapTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
		SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

	glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);

	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

glm::mat4 computeLightSpaceTrMatrix() {
	glm::mat4 lightRotationMatrix = glm::rotate(glm::mat4(1.0f), glm::radians(lightAngle), glm::vec3(0.0f, 0.0f, 1.0f));

	glm::vec3 noonDir = glm::vec3(0.0f, 1.0f, 0.0f);
	glm::vec3 rotatedLightDir = glm::vec3(lightRotationMatrix * glm::vec4(noonDir, 0.0f));

	glm::vec3 lightPos = glm::normalize(rotatedLightDir) * 150.0f;

	glm::vec3 target = glm::vec3(0.0f);
	glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

	glm::mat4 lightView = glm::lookAt(lightPos, target, up);

	glm::mat4 lightProjection = glm::ortho(-140.0f, 140.0f, -140.0f, 140.0f, 1.0f, 400.0f);

	return lightProjection * lightView;
}

void drawObjects(gps::Shader shader, bool depthPass) {
		
	shader.useShaderProgram();

	if (!depthPass) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, bonfireTextureID);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);

		glUniform1i(glGetUniformLocation(shader.shaderProgram, "initMask"), 5);
	}

	for (const auto& pos : bonfirePositions) {
		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, pos);
		model = glm::scale(model, glm::vec3(0.5f));

		glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

		if (!depthPass) {
			normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
			glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
		}

		bonfireModel.Draw(shader);
	}

	if (!depthPass) {
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "initMask"), 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, millTexture);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);
	}

	for (const auto& mill : windmills) {

		glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(mill.matrix));

		if (!depthPass) {
			normalMatrix = glm::mat3(glm::inverseTranspose(view * mill.matrix));
			glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
		}
		millBody.Draw(shader);

		glm::mat4 model = mill.matrix;

		glm::vec3 hubOffset = glm::vec3(0.005858f, 3.1247f, 1.2916f);
		model = glm::translate(model, hubOffset);

		float spinSpeed = 100.0f;
		float time = (float)glfwGetTime();
		float angle = time * spinSpeed + (mill.matrix[3].x * 10.0f);

		model = glm::rotate(model, glm::radians(angle), glm::vec3(0, 0, 1));

		glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

		if (!depthPass) {
			normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
			glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
		}
		millBlades.Draw(shader);
	}

	if (!depthPass) {
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "initMask"), 0);
	}

	for (size_t t = 0; t < treeTypes.size(); ++t) {

		// 2. CRITICAL: Force bind the correct tree texture
		if (!depthPass) {
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, treeTypes[t].textureID);
			glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);
		}

		for (const auto& tree : forest) {
			if (tree.typeIndex != t) continue;

			glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(tree.matrix));

			if (!depthPass) {
				normalMatrix = glm::mat3(glm::inverseTranspose(view * tree.matrix));
				glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
			}

			// Draw using the pointer inside the struct
			treeTypes[t].model->Draw(shader);
		}
	}

	if (!depthPass) {
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "initMask"), 0);
	}

	for (size_t t = 0; t < houseTypes.size(); ++t) {

		if (!depthPass) {
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, houseTypes[t].textureID);
			glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);
		}

		for (const auto& house : village) {
			if (house.typeIndex != t) continue;

			glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(house.matrix));

			if (!depthPass) {
				normalMatrix = glm::mat3(glm::inverseTranspose(view * house.matrix));
				glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
			}

			houseTypes[t].model->Draw(shader);
		}
	}

	model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.0f, 0.0f));
	glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
	glUniform1i(glGetUniformLocation(shader.shaderProgram, "initMask"), 3);

	if (!depthPass) {
		normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
		glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, textureGrassID);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);

		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, textureRockID);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "rockTexture"), 1);

		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, textureSnowID);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "snowTexture"), 2);

		glActiveTexture(GL_TEXTURE3);
		glBindTexture(GL_TEXTURE_2D, textureSandID);
		glUniform1i(glGetUniformLocation(shader.shaderProgram, "sandTexture"), 3);
	}

	proceduralGround->Draw(shader);
}

void renderScene() {
	lightAngle += 0.1f;
	if (lightAngle > 360.0f) lightAngle = 0.0f;

	glm::mat4 lightRotation = glm::rotate(glm::mat4(1.0f), glm::radians(lightAngle), glm::vec3(0.0f, 0.0f, 1.0f));

	glm::vec3 noonDir = glm::vec3(0.0f, 1.0f, 0.0f);
	glm::vec3 rotatedLightDir = glm::vec3(lightRotation * glm::vec4(noonDir, 0.0f));

	glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
	glClear(GL_DEPTH_BUFFER_BIT);

	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(4.0f, 4.0f);

	depthMapShader.useShaderProgram();

	glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"),
		1,
		GL_FALSE,
		glm::value_ptr(computeLightSpaceTrMatrix()));

	drawObjects(depthMapShader, true);

	glDisable(GL_POLYGON_OFFSET_FILL);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);


	if (showDepthMap) {
		glViewport(0, 0, retina_width, retina_height);
		glClear(GL_COLOR_BUFFER_BIT);
		screenQuadShader.useShaderProgram();
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, depthMapTexture);
		glUniform1i(glGetUniformLocation(screenQuadShader.shaderProgram, "depthMap"), 0);
		screenQuad.Draw(screenQuadShader);
	}
	else {
		glViewport(0, 0, retina_width, retina_height);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		myCustomShader.useShaderProgram();

		if (presentationMode) {
			presentationAngle += 0.3f;
			float radius = 80.0f;
			float camX = sin(glm::radians(presentationAngle)) * radius;
			float camZ = cos(glm::radians(presentationAngle)) * radius;
			view = glm::lookAt(glm::vec3(camX, 30.0f, camZ), glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
		}
		else {
			view = myCamera.getViewMatrix();
		}
		glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

		glUniform3fv(lightDirLoc, 1, glm::value_ptr(glm::inverseTranspose(glm::mat3(view)) * rotatedLightDir));

		float sunHeight = rotatedLightDir.y;
		glm::vec3 dynamicSunColor;
		if (sunHeight > 0.0f) {
			dynamicSunColor = glm::mix(glm::vec3(1.0f, 0.6f, 0.2f), glm::vec3(1.0f, 1.0f, 1.0f), sunHeight) * 0.8f;
		}
		else {
			dynamicSunColor = glm::vec3(0.05f, 0.05f, 0.1f);
		}
		glUniform3fv(lightColorLoc, 1, glm::value_ptr(dynamicSunColor));

		glActiveTexture(GL_TEXTURE5);
		glBindTexture(GL_TEXTURE_2D, depthMapTexture);
		glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "shadowMap"), 5);

		glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "lightSpaceTrMatrix"),
			1, GL_FALSE, glm::value_ptr(computeLightSpaceTrMatrix()));

		glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "fogInit"), fogEnabled ? 1 : 0);
		glUniform1f(glGetUniformLocation(myCustomShader.shaderProgram, "fogDensity"), 0.02f);

		glm::vec3 currentCamPos = getCameraPos(view);
		std::vector<std::pair<float, int>> sortedBonfires;

		for (int i = 0; i < bonfirePositions.size(); i++) {
			float dist = glm::distance(currentCamPos, bonfirePositions[i]);
			sortedBonfires.push_back(std::make_pair(dist, i));
		}

		std::sort(sortedBonfires.begin(), sortedBonfires.end());

		int lightsToSend = std::min((int)sortedBonfires.size(), MAX_BONFIRES);

		glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "activeBonfires"), lightsToSend);
		glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, "bonfireColor"), 1, glm::value_ptr(glm::vec3(2.0f, 0.5f, 0.0f)));

		for (int i = 0; i < lightsToSend; i++) {
			int originalIndex = sortedBonfires[i].second;
			glm::vec3 bPos = bonfirePositions[originalIndex];

			glm::vec4 bPosEye = view * glm::vec4(bPos, 1.0f);

			std::string uniformName = "bonfirePos[" + std::to_string(i) + "]";
			glUniform3fv(glGetUniformLocation(myCustomShader.shaderProgram, uniformName.c_str()), 1, glm::value_ptr(glm::vec3(bPosEye)));
		}

		drawObjects(myCustomShader, false);

		glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "initMask"), 4);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, textureWaterID);
		glUniform1i(glGetUniformLocation(myCustomShader.shaderProgram, "waterTexture"), 0);

		model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, config.oceanFloor, 0.0f));
		model = glm::rotate(model, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
		model = glm::scale(model, glm::vec3(256.0f, 256.0f, 1.0f));
		glUniformMatrix4fv(glGetUniformLocation(myCustomShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

		normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
		glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

		glEnable(GL_BLEND);
		screenQuad.Draw(myCustomShader);
		glDisable(GL_BLEND);

		skyboxShader.useShaderProgram();
		mySkyBox.Draw(skyboxShader, view, projection);
	}
}

void cleanup() {
	glDeleteTextures(1,& depthMapTexture);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffers(1, &shadowMapFBO);
	glfwDestroyWindow(glWindow);
	//close GL context and any other GLFW resources
	glfwTerminate();
}

int main(int argc, const char * argv[]) {

	if (!initOpenGLWindow()) {
		glfwTerminate();
		return 1;
	}

	initOpenGLState();
	initObjects();
	initShaders();
	initUniforms();
	initFBO();
	initSkybox();

	glCheckError();

	while (!glfwWindowShouldClose(glWindow)) {
		processMovement();
		renderScene();		

		glfwPollEvents();
		glfwSwapBuffers(glWindow);
	}

	cleanup();

	return 0;
}