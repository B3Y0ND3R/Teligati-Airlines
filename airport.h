#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "shader.h"


enum {
    NR_TERMINAL_INTERIOR_POINT_LIGHTS = 20,
    NR_SCENE_POINT_LIGHTS = 41
};

void airportFillTerminalInteriorPointLightPositions(glm::vec3 out[NR_TERMINAL_INTERIOR_POINT_LIGHTS]);

void drawTerminalBuilding(Shader& shader, float stallDoorAngle[6] = nullptr, float chairAngle[20] = nullptr);

// Exterior components
void drawExterior(Shader& shader);
void drawRunway(Shader& shader);
void drawLighting(Shader& shader);

// The Control Tower
void drawControlTower(Shader& shader, float chairAngle[20] = nullptr);

void drawFuelTanks(Shader& shader);
void drawTrafficCones(Shader& shader);
void drawFountain(Shader& shader, float time);
void drawGlobeDecoration(Shader& shader);

// Master draw function
void drawAirport(Shader& shader, float stallDoorAngle[6] = nullptr, float chairAngle[20] = nullptr);  
void drawAirportGlass(Shader& shader);  // deferred transparent glass pass — call AFTER all opaque geometry
