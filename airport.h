#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "shader.h"

// NR_SCENE_POINT_LIGHTS must match #define NR_POINT_LIGHTS in fragment / Gouraud shaders.
// (enum avoids C++17 inline variables — works with older /std settings.)
enum {
    NR_TERMINAL_INTERIOR_POINT_LIGHTS = 20,
    NR_SCENE_POINT_LIGHTS = 26
};

void airportFillTerminalInteriorPointLightPositions(glm::vec3 out[NR_TERMINAL_INTERIOR_POINT_LIGHTS]);

void drawRunway(Shader& shader);
void drawTerminalBuilding(Shader& shader);
void drawControlTower(Shader& shader);
void drawFuelTanks(Shader& shader);
void drawTrafficCones(Shader& shader);
void drawGlobeDecoration(Shader& shader);
void drawAirport(Shader& shader);   // calls all six
