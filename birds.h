#pragma once

#include "shader.h"
#include <glm/glm.hpp>

void initBirds();
void drawBirds(Shader& shader, glm::mat4 const& projection, glm::mat4 const& view,
               glm::vec3 const& sceneCenter, unsigned int featherTexture);
