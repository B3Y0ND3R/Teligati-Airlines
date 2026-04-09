#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "shader.h"


enum {
    NR_TERMINAL_INTERIOR_POINT_LIGHTS = 20,
    NR_SCENE_POINT_LIGHTS = 27
};

void airportFillTerminalInteriorPointLightPositions(glm::vec3 out[NR_TERMINAL_INTERIOR_POINT_LIGHTS]);

void drawRunway(Shader& shader);
void drawTerminalBuilding(Shader& shader);
void drawControlTower(Shader& shader);
void drawFuelTanks(Shader& shader);
void drawTrafficCones(Shader& shader);
void drawFountain(Shader& shader, float time);
void drawGlobeDecoration(Shader& shader);
void drawAirport(Shader& shader);  
