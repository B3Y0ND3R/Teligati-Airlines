#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <cmath>
#include <vector>
#include <string>
#include "airplane.h"
#include "stb_image.h"
using namespace std;


extern int texMode;


float turbineRot    = 0.0f;
bool  fanOn         = false;
bool  lightsOn      = false;
bool  takeoffMode   = false;
bool  landingMode   = false;
float planeY        = 0.0f;
float planePitchExtra = 0.0f;
bool  doorOpen      = false;
bool  windowOpen    = false;
float doorAngle     = 0.0f;
float windowSlide   = 0.0f;
float groundY       = 0.0f;
bool  engineAutoOn  = false;
float gearAngle     = 0.0f;
float planeX        = 0.0f;
float planeZ        = 0.0f;
float planeYaw      = 0.0f;
float boxx = 4.0f, boxy = 1.0f, boxz = 4.0f, bx = 6.0f;
float roto = 0.0f, an = 0.0f, andir = 1.0f, rotodir = 1.0f;
float planeSpeed    = 0.0f;
bool  planeAirborne = false;



glm::vec3 globalWindDir = glm::normalize(glm::vec3(1.0f, 0.0f, 0.5f));
float globalWindSpeed = 6.0f;
float windTimer = 0.0f;

static const glm::vec3 SOCK_ANCHOR(4.0f, 4.0f, -20.0f);
static const float SOCK_REST = 0.28f;
glm::vec3 sockPos[SOCK_NODES];
glm::vec3 sockVel[SOCK_NODES];
static bool sockInited = false;


float liftY        = LIFT_FLOOR0;
float liftDoorOpen = 1.0f;        
bool  liftMoving   = false;
int   liftFloor    = 0;
static float s_liftDoorTimer = 0.0f;
static int   s_liftTarget    = 0;

void updateLift(float dt) {
    if (liftMoving) {
        float target = (s_liftTarget == 0) ? LIFT_FLOOR0 : LIFT_FLOOR1;
        float diff   = target - liftY;
        float step   = 3.0f * dt;   
        if (fabsf(diff) <= step) {
            liftY      = target;
            liftFloor  = s_liftTarget;
            liftMoving = false;
            liftDoorOpen    = 1.0f;
            s_liftDoorTimer = 0.0f;
        } else {
            liftY       += (diff > 0 ? 1.0f : -1.0f) * step;
            liftDoorOpen = 0.0f;    
        }
    } else if (liftDoorOpen > 0.5f) {
        s_liftDoorTimer += dt;
        if (s_liftDoorTimer > 4.0f) {   
            liftDoorOpen    = 0.0f;
            s_liftDoorTimer = 0.0f;
        }
    }
}

void callLift(int targetFloor) {
    if (targetFloor < 0 || targetFloor > 1 || liftMoving) return;
    if (liftFloor == targetFloor) {
        liftDoorOpen    = 1.0f;     
        s_liftDoorTimer = 0.0f;
    } else {
        liftDoorOpen = 0.0f;
        liftMoving   = true;
        s_liftTarget = targetFloor;
    }
}

unsigned int cubeVAO   = 0, cubeVBO   = 0, cubeEBO   = 0;
unsigned int cylVAO    = 0, cylVBO    = 0, cylEBO    = 0;
unsigned int triVAO    = 0, triVBO    = 0, triEBO    = 0;
unsigned int sphereVAO = 0, sphereVBO = 0, sphereEBO = 0;

int cubeIndexCount   = 36;
int cylIndexCount    = 0;
int triIndexCount    = 0;
int sphereIndexCount = 0;


unsigned int cubeTexVAO = 0, cubeTexVBO = 0, cubeTexEBO = 0;
unsigned int cylTexVAO = 0, cylTexVBO = 0, cylTexEBO = 0;
unsigned int sphereTexVAO = 0, sphereTexVBO = 0, sphereTexEBO = 0;
unsigned int coneTexVAO  = 0, coneTexVBO  = 0, coneTexEBO  = 0;
int cylTexIndexCount    = 0;
int sphereTexIndexCount = 0;
int coneTexIndexCount   = 0;


static void drawPlaneInterior(Shader& shader, glm::mat4 planeModel, float bodyR, float bodyLen);
static void drawPlaneLandingGear(Shader& shader, glm::mat4 planeModel, float bodyR, float bodyLen, float zFront, float zBack);
static void setTexMaterial(Shader& shader, unsigned int texID,
    glm::vec3 color, int callTexMode, float shininess, glm::vec2 texScale,
    bool useTexture = true, float alpha = 1.0f, glm::vec2 texOffset = glm::vec2(0.0f));


void createCube(){
    float vertices[] = {
        // back
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
        // front
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
        // left
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
        // right
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
        // bottom
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
        // top
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f
    };
    unsigned int indices[] = {
        0, 1, 2,  0, 3, 1,
        4, 5, 6,  4, 6, 7,
        8, 9,10,  8,10,11,
       12,13,14, 12,14,15,
       16,17,18, 16,18,19,
       20,21,22, 20,22,23
    };
    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glGenBuffers(1, &cubeEBO);
    glBindVertexArray(cubeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cubeEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void createCylinder(float radius, float height, int sectors){
    vector<float> vertices;
    vector<unsigned int> indices;

    float halfH = height * 0.5f;
    float step  = 2.0f * 3.1416f / sectors;

    for (int i = 0; i <= sectors; i++){
        float angle = i * step;
        float x = cos(angle);
        float z = sin(angle);
        vertices.push_back(radius * x); vertices.push_back(halfH);  vertices.push_back(radius * z);
        vertices.push_back(x);          vertices.push_back(0);       vertices.push_back(z);
        vertices.push_back(radius * x); vertices.push_back(-halfH); vertices.push_back(radius * z);
        vertices.push_back(x);          vertices.push_back(0);       vertices.push_back(z);
    }
    for (int i = 0; i < sectors; i++){
        int k = i * 2;
        indices.push_back(k);   indices.push_back(k+1); indices.push_back(k+2);
        indices.push_back(k+1); indices.push_back(k+3); indices.push_back(k+2);
    }

    int baseIndex = (int)(vertices.size() / 6);
    vertices.push_back(0); vertices.push_back(halfH); vertices.push_back(0);
    vertices.push_back(0); vertices.push_back(1);     vertices.push_back(0);
    for (int i = 0; i <= sectors; i++){
        float angle = i * step;
        vertices.push_back(radius * cos(angle)); vertices.push_back(halfH);  vertices.push_back(radius * sin(angle));
        vertices.push_back(0);                   vertices.push_back(1);       vertices.push_back(0);
    }
    for (int i = 0; i < sectors; i++){
        indices.push_back(baseIndex);
        indices.push_back(baseIndex + i + 1);
        indices.push_back(baseIndex + i + 2);
    }

    baseIndex = (int)(vertices.size() / 6);
    vertices.push_back(0); vertices.push_back(-halfH); vertices.push_back(0);
    vertices.push_back(0); vertices.push_back(-1);     vertices.push_back(0);
    for (int i = 0; i <= sectors; i++){
        float angle = i * step;
        vertices.push_back(radius * cos(angle)); vertices.push_back(-halfH); vertices.push_back(radius * sin(angle));
        vertices.push_back(0);                   vertices.push_back(-1);     vertices.push_back(0);
    }
    for (int i = 0; i < sectors; i++){
        indices.push_back(baseIndex);
        indices.push_back(baseIndex + i + 2);
        indices.push_back(baseIndex + i + 1);
    }

    cylIndexCount = (int)indices.size();
    glGenVertexArrays(1, &cylVAO);
    glGenBuffers(1, &cylVBO);
    glGenBuffers(1, &cylEBO);
    glBindVertexArray(cylVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cylVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cylEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void createTriPrism(){
    float y0 = -0.5f, y1 = +0.5f;
    float vertices[] = {
        // front
        -0.5f, y0, -0.5f,   0, -1, 0,
         0.5f, y0, -0.5f,   0, -1, 0,
        -0.5f, y0,  0.5f,   0, -1, 0,
        // back
        -0.5f, y1, -0.5f,   0, 1, 0,
         0.5f, y1, -0.5f,   0, 1, 0,
        -0.5f, y1,  0.5f,   0, 1, 0,
        // bottom
        -0.5f, y0, -0.5f,   0, 0, -1,
         0.5f, y0, -0.5f,   0, 0, -1,
         0.5f, y1, -0.5f,   0, 0, -1,
        -0.5f, y1, -0.5f,   0, 0, -1,
        // left
        -0.5f, y0, -0.5f,  -1, 0, 0,
        -0.5f, y1, -0.5f,  -1, 0, 0,
        -0.5f, y1,  0.5f,  -1, 0, 0,
        -0.5f, y0,  0.5f,  -1, 0, 0,
        // diagonal
         0.5f, y0, -0.5f,   0.707f, 0.0f, 0.707f,
         0.5f, y1, -0.5f,   0.707f, 0.0f, 0.707f,
        -0.5f, y1,  0.5f,   0.707f, 0.0f, 0.707f,
        -0.5f, y0,  0.5f,   0.707f, 0.0f, 0.707f
    };
    unsigned int indices[] = {
        0,1,2,
        3,5,4,
        6,7,8,  8,9,6,
        10,11,12, 12,13,10,
        14,15,16, 16,17,14
    };
    triIndexCount = sizeof(indices) / sizeof(indices[0]);
    glGenVertexArrays(1, &triVAO);
    glGenBuffers(1, &triVBO);
    glGenBuffers(1, &triEBO);
    glBindVertexArray(triVAO);
    glBindBuffer(GL_ARRAY_BUFFER, triVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, triEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void createHalfSphere(float radius, int segments, int rings){
    vector<float> vertices;
    vector<unsigned int> indices;

    for (int i = 0; i <= rings; ++i){
        float phi = (glm::pi<float>() / 2.0f) * (float)i / (float)rings;
        for (int j = 0; j <= segments; ++j){
            float theta = glm::two_pi<float>() * (float)j / (float)segments;
            float x = radius * sin(phi) * cos(theta);
            float y = radius * cos(phi);
            float z = radius * sin(phi) * sin(theta);
            vertices.push_back(x); vertices.push_back(y); vertices.push_back(z);
            glm::vec3 n = glm::normalize(glm::vec3(x, y, z));
            if (i == rings) n = glm::normalize(glm::vec3(x, 0.0f, z));
            vertices.push_back(n.x); vertices.push_back(n.y); vertices.push_back(n.z);
        }
    }
    for (int i = 0; i < rings; ++i){
        for (int j = 0; j < segments; ++j){
            unsigned int curr = i * (segments + 1) + j;
            unsigned int next = curr + segments + 1;
            indices.push_back(curr);   indices.push_back(next);   indices.push_back(next + 1);
            indices.push_back(curr);   indices.push_back(next+1); indices.push_back(curr + 1);
        }
    }
    sphereIndexCount = (int)indices.size();
    glGenVertexArrays(1, &sphereVAO);
    glGenBuffers(1, &sphereVBO);
    glGenBuffers(1, &sphereEBO);
    glBindVertexArray(sphereVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sphereVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}


void drawCube(Shader& shader, glm::mat4 model){
    shader.setMat4("model", model);
    glBindVertexArray(cubeVAO);
    glDrawElements(GL_TRIANGLES, cubeIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void drawCylinder(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ){
    shader.setInt("texMode", 0);
    glm::mat4 model = parentTrans;
    model = glm::translate(model, glm::vec3(posX, posY, posZ));
    model = glm::rotate(model, glm::radians(rotX), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotY), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotZ), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", model);
    glBindVertexArray(cylVAO);
    glDrawElements(GL_TRIANGLES, cylIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void drawTriPrism(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ,
                  glm::vec3 color){
    shader.use();
    shader.setInt("texMode", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  color * 0.3f);
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.specular", glm::vec3(1.0f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setFloat("alpha", 1.0f);

    glm::mat4 model = parentTrans;
    model = glm::translate(model, glm::vec3(posX, posY, posZ));
    model = glm::rotate(model, glm::radians(rotX), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotY), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotZ), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", model);
    glBindVertexArray(triVAO);
    glDrawElements(GL_TRIANGLES, triIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void drawHalfSphere(Shader& shader, glm::mat4 parentTrans,
                    float posX, float posY, float posZ,
                    float rotX, float rotY, float rotZ,
                    float scX,  float scY,  float scZ,
                    glm::vec3 color){
    shader.use();
    shader.setInt("texMode", 0);
    shader.setVec3("material.ambient",  color * 0.3f);
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.specular", glm::vec3(0.5f));
    shader.setFloat("material.shininess", 32.0f);

    glm::mat4 model = parentTrans;
    model = glm::translate(model, glm::vec3(posX, posY, posZ));
    model = glm::rotate(model, glm::radians(rotX), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotY), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotZ), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", model);
    glBindVertexArray(sphereVAO);
    glDrawElements(GL_TRIANGLES, sphereIndexCount, GL_UNSIGNED_INT, 0);
}

void drawCubeColored(Shader& shader, glm::mat4 parentTrans,
                     float posX, float posY, float posZ,
                     float rotX, float rotY, float rotZ,
                     float scX,  float scY,  float scZ,
                     glm::vec3 color, float alpha, float shininess, float specStr){
    shader.use();
    shader.setInt("texMode", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.ambient",  color * 0.3f);
    shader.setVec3("material.specular", glm::vec3(specStr));
    shader.setFloat("material.shininess", shininess);
 
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setVec3("objectColor", color);
    shader.setFloat("alpha", alpha);

    if (alpha < 1.0f){
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    glm::mat4 model = parentTrans;
    model = glm::translate(model, glm::vec3(posX, posY, posZ));
    model = glm::rotate(model, glm::radians(rotX), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotY), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotZ), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(scX, scY, scZ));
    drawCube(shader, model);

    if (alpha < 1.0f) glDisable(GL_BLEND);
}


static void drawPlaneInterior(Shader& shader, glm::mat4 planeModel, float bodyR, float bodyLen){
    float safeR      = bodyR * 0.58f;
    glm::vec3 seatFrame  = glm::vec3(0.18f, 0.20f, 0.25f);
    glm::vec3 cushion    = glm::vec3(0.12f, 0.16f, 0.22f);
    glm::vec3 armColor   = glm::vec3(0.08f, 0.08f, 0.08f);
    glm::vec3 floorColor = glm::vec3(0.15f, 0.15f, 0.15f);
    glm::vec3 panelColor = glm::vec3(0.08f, 0.08f, 0.10f);
    glm::vec3 screen     = glm::vec3(0.15f, 0.55f, 0.85f);

    drawCubeColored(shader, planeModel, 0.0f, -0.35f, 0.0f, 0, 0, 0,
                    safeR * 1.4f, 0.04f, bodyLen * 0.85f, floorColor);

    float ceilingY         = safeR * 0.92f;
    float ceilingThickness = 0.04f;
    float ceilingLength    = bodyLen * 0.85f;
    drawCubeColored(shader, planeModel, 0.0f, ceilingY - 0.25f, -0.75f, 0, 0, 0,
                    safeR * 1.23f, ceilingThickness, ceilingLength * 0.8f,
                    glm::vec3(0.88f, 0.88f, 0.90f));

    float zStart       = bodyLen * 0.02f;
    float spacing      = 0.75f;
    int   rows         = 5;
    float seatWidth    = 0.22f;
    float seatDepth    = 0.32f;
    float seatHeight   = 0.06f;
    float seatBackHeight  = 0.40f;
    float headrestHeight  = 0.08f;
    float armWidth     = 0.03f;
    float armHeight    = 0.08f;
    float armDepth     = 0.30f;
    float seatY        = -0.28f;
    float seatOffsetX  = 0.35f;

    for (int r = 0; r < rows; r++){
        float z = zStart - r * spacing;
        for (int side = -1; side <= 1; side += 2){
            float x = seatOffsetX * side;
            drawCubeColored(shader, planeModel, x, seatY, z, 0, 0, 0,
                            seatWidth, seatHeight, seatDepth, cushion);
            drawCubeColored(shader, planeModel, x, seatY + 0.1f, z - 0.14f, 8, 0, 0,
                            seatWidth, seatBackHeight, 0.06f, seatFrame);
            drawCubeColored(shader, planeModel, x, seatY + 0.32f, z - 0.14f, 8, 0, 0,
                            seatWidth * 0.8f, headrestHeight, 0.05f, cushion);
            drawCubeColored(shader, planeModel, x - (seatWidth * 0.6f), seatY + 0.02f, z, 0, 0, 0,
                            armWidth, armHeight, armDepth, armColor);
            drawCubeColored(shader, planeModel, x + (seatWidth * 0.6f), seatY + 0.02f, z, 0, 0, 0,
                            armWidth, armHeight, armDepth, armColor);
        }
    }

    float pilotZ         = bodyLen * 0.30f;
    float pilotSeatOffsetX = 0.28f;
    float pilotSeatY     = -0.28f;
    float pSeatWidth     = 0.26f;
    float pSeatDepth     = 0.34f;
    float pSeatHeight    = 0.06f;
    float pBackHeight    = 0.48f;
    float pHeadHeight    = 0.10f;
    float pArmWidth      = 0.035f;
    float pArmHeight     = 0.09f;
    float pArmDepth      = 0.32f;

    for (int s = -1; s <= 1; s += 2){
        float x = pilotSeatOffsetX * s;
        drawCubeColored(shader, planeModel, x, pilotSeatY, pilotZ, 0, 0, 0,
                        pSeatWidth, pSeatHeight, pSeatDepth, cushion);
        drawCubeColored(shader, planeModel, x, pilotSeatY + 0.12f, pilotZ - 0.16f, 10, 0, 0,
                        pSeatWidth, pBackHeight, 0.07f, seatFrame);
        drawCubeColored(shader, planeModel, x, pilotSeatY + 0.38f, pilotZ - 0.16f, 10, 0, 0,
                        pSeatWidth * 0.8f, pHeadHeight, 0.06f, cushion);
        drawCubeColored(shader, planeModel, x - (pSeatWidth * 0.6f), pilotSeatY + 0.02f, pilotZ, 0, 0, 0,
                        pArmWidth, pArmHeight, pArmDepth, armColor);
        drawCubeColored(shader, planeModel, x + (pSeatWidth * 0.6f), pilotSeatY + 0.02f, pilotZ, 0, 0, 0,
                        pArmWidth, pArmHeight, pArmDepth, armColor);
    }

    float panelZ = pilotZ + 0.45f;
    drawCubeColored(shader, planeModel, 0.0f, 0.10f, panelZ, -18, 0, 0,
                    safeR * 1.2f, 0.35f, 0.30f, panelColor);
    for (int i = -1; i <= 1; i++){
        drawCubeColored(shader, planeModel, i * 0.35f, 0.20f, panelZ + 0.08f, -18, 0, 0,
                        0.28f, 0.16f, 0.02f, screen);
    }
    drawCubeColored(shader, planeModel, 0.0f, -0.05f, panelZ - 0.20f, 0, 0, 0,
                    0.25f, 0.15f, 0.45f, panelColor);

    glm::vec3 binBody  = glm::vec3(0.82f, 0.82f, 0.85f);
    float binHeight    = 0.18f;
    float binDepth     = 0.38f;
    float binThickness = 0.14f;
    float binOffsetX   = 0.45f;

    for (int r = 0; r < rows; r++){
        float z = zStart - r * spacing;
        for (int side = -1; side <= 1; side += 2){
            float x = binOffsetX * side;
            glm::mat4 binModel = planeModel;
            binModel = glm::translate(binModel, glm::vec3(x, 0.2f + binHeight * 0.5f, z));
            binModel = glm::rotate(binModel, glm::radians(6.0f * side), glm::vec3(0, 0, 1));
            binModel = glm::translate(binModel, glm::vec3(0, -binHeight * 0.5f, 0));
            binModel = glm::scale(binModel, glm::vec3(binThickness, binHeight * 0.7f, binDepth));

            shader.use();
            shader.setInt("texMode", 0);
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.ambient",  binBody * 0.3f);
            shader.setVec3("material.diffuse",  binBody);
            shader.setVec3("material.specular", glm::vec3(1.0f));
            shader.setFloat("material.shininess", 32.0f);
            shader.setMat4("model", binModel);
            glBindVertexArray(cubeVAO);
            glDrawElements(GL_TRIANGLES, cubeIndexCount, GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
        }
    }
}


static void drawPlaneLandingGear(Shader& shader, glm::mat4 planeModel,
                                  float bodyR, float bodyLen,
                                  float zFront, float zBack){
    glm::vec3 tire = glm::vec3(0.05f, 0.05f, 0.05f);
    glm::vec3 hub  = glm::vec3(0.70f, 0.70f, 0.70f);
    shader.use();
    shader.setBool("useObjectColor", false);
    shader.setFloat("alpha", 1.0f);

    float gearFold      = gearAngle;
    float gearZ         = zFront - 4.45f;
    float gearY         = -0.85f;
    float gearX         = bodyR * 0.95f;
    float wheelR        = 0.22f;
    float wheelW        = 0.12f;
    float axleLen       = 0.65f;
    float axleThk       = 0.05f;
    float axleDrop      = 0.26f;
    float wheelOffsetX  = axleLen * 0.5f - 0.12f;
    float strutCenterY  = gearY + 0.28f;
    float strutHeight   = 0.8f;
    float hingeY        = strutCenterY + strutHeight * 0.5f;

    for (int s = -1; s <= 1; s += 2){
        float x = gearX * s;
        glm::mat4 gearPivot = planeModel;
        gearPivot = glm::translate(gearPivot, glm::vec3(x, hingeY, gearZ));
        gearPivot = glm::rotate(gearPivot, glm::radians(-gearFold), glm::vec3(1, 0, 0));
        gearPivot = glm::translate(gearPivot, glm::vec3(-x, -hingeY, -gearZ));

        drawCubeColored(shader, gearPivot, x, strutCenterY - 0.12f, gearZ, 0, 0, 0,
                        0.06f, strutHeight, 0.06f, hub);

        float strutBottomY = strutCenterY - strutHeight * 0.5f;
        float axleY        = strutBottomY - axleDrop;
        drawCubeColored(shader, gearPivot, x, axleY + 0.28f, gearZ, 0, 0, 0,
                        axleLen, axleThk, axleThk, hub);

        auto drawWheelAt = [&](float wx){
            glm::mat4 w = gearPivot;
            w = glm::translate(w, glm::vec3(wx, axleY, gearZ));
            w = glm::rotate(w, glm::radians(90.0f), glm::vec3(0, 0, 1));
            shader.setVec3("material.ambient",  tire * 0.3f);
            shader.setVec3("material.diffuse",  tire);
            shader.setVec3("material.specular", glm::vec3(0.3f));
            shader.setFloat("material.shininess", 8.0f);
            drawCylinder(shader, w, 0.28f, 0, 0, 90, 90, 90, wheelR, wheelW, wheelR);
        };
        drawWheelAt(x + wheelOffsetX);
        drawWheelAt(x - wheelOffsetX);
    }

    float noseZ           = zFront - 1.25f;
    float noseY           = -0.75f;
    float noseWheelR      = 0.18f;
    float noseWheelW      = 0.10f;
    float noseAxleLen     = 0.45f;
    float noseAxleThk     = 0.045f;
    float noseAxleDrop    = 0.20f;
    float noseWheelOffsetX = noseAxleLen * 0.5f - 0.10f;
    float noseStrutCenterY = noseY + 0.02f;
    float noseStrutHeight  = 0.64f;
    float noseHingeY       = noseStrutCenterY + noseStrutHeight * 0.5f;

    glm::mat4 nosePivot = planeModel;
    nosePivot = glm::translate(nosePivot, glm::vec3(0.0f, noseHingeY, noseZ));
    nosePivot = glm::rotate(nosePivot, glm::radians(-gearFold), glm::vec3(1, 0, 0));
    nosePivot = glm::translate(nosePivot, glm::vec3(0.0f, -noseHingeY, -noseZ));

    drawCubeColored(shader, nosePivot, 0.0f, noseStrutCenterY, noseZ, 0, 0, 0,
                    0.05f, noseStrutHeight, 0.05f, hub);

    float noseStrutBottomY = noseStrutCenterY - noseStrutHeight * 0.5f;
    float noseAxleY        = noseStrutBottomY - noseAxleDrop;
    drawCubeColored(shader, nosePivot, 0.0f, noseAxleY + 0.20f, noseZ, 0, 0, 0,
                    noseAxleLen, noseAxleThk, noseAxleThk, hub);

    auto drawNoseWheelAt = [&](float wx){
        glm::mat4 nw = nosePivot;
        nw = glm::translate(nw, glm::vec3(wx, noseAxleY, noseZ));
        nw = glm::rotate(nw, glm::radians(90.0f), glm::vec3(0, 0, 1));
        shader.setVec3("material.ambient",  tire * 0.3f);
        shader.setVec3("material.diffuse",  tire);
        shader.setVec3("material.specular", glm::vec3(0.3f));
        shader.setFloat("material.shininess", 8.0f);
        drawCylinder(shader, nw, 0.20f, 0, 0, 90, 90, 90, noseWheelR, noseWheelW, noseWheelR);
    };
    drawNoseWheelAt(+noseWheelOffsetX);
    drawNoseWheelAt(-noseWheelOffsetX);
}


static unsigned int s_fallbackTexRGBA = 0;

unsigned int getFallbackTexture()
{
    if (s_fallbackTexRGBA != 0u)
        return s_fallbackTexRGBA;
    unsigned char px[4] = { 220, 230, 255, 255 };
    glGenTextures(1, &s_fallbackTexRGBA);
    glBindTexture(GL_TEXTURE_2D, s_fallbackTexRGBA);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return s_fallbackTexRGBA;
}


static void collectTextureCandidates(const char* path, vector<string>& out)
{
    out.clear();
    string p(path);
    out.push_back(p);
    size_t slash = p.find_last_of("/\\");
    string fn = (slash == string::npos) ? p : p.substr(slash + 1);
    //size_t slash = p.find_last_of("/\\");
    //string fn = (slash == string::npos) ? p : p.substr(slash + 1);
    out.push_back("textures/" + fn);
    out.push_back("../" + fn);
    out.push_back("../../" + fn);
    out.push_back("../Bus_Assignment/" + fn);
    out.push_back("../../Bus_Assignment/Bus_Assignment/" + fn);
    out.push_back("Bus_Assignment/Bus_Assignment/" + fn);
    if (slash != string::npos) {
        out.push_back(fn);
        out.push_back("../" + fn);
    }
}

unsigned int loadTexture(const char* path)
{
    unsigned int id = 0;
    glGenTextures(1, &id);
    int w = 0, h = 0, nrC = 0;
    stbi_set_flip_vertically_on_load(true);
    vector<string> tries;
    collectTextureCandidates(path, tries);
    unsigned char* data = nullptr;
    string loadedFrom;
   
    for (const string& tryPath : tries) {
        data = stbi_load(tryPath.c_str(), &w, &h, &nrC, 4);
        if (data && w > 0 && h > 0 && w <= 8192 && h <= 8192) {
            loadedFrom = tryPath;
            break;
        }
        if (data) {
            stbi_image_free(data);
            data = nullptr;
        }
    }
    if (data) {
        if (loadedFrom != path)
            cout << "Loaded texture: " << loadedFrom << " (requested \"" << path << "\")\n";
        glBindTexture(GL_TEXTURE_2D, id);

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
        glBindTexture(GL_TEXTURE_2D, 0);
        return id;
    }
    const char* why = stbi_failure_reason();
    cout << "Texture failed to load (tried multiple paths): " << path;
    if (why && why[0])
        cout << " - " << why;
    cout << "\n";
    glDeleteTextures(1, &id);
    return getFallbackTexture();
}


void createCubeTex()
{
    float v[] = {
        // back        pos                  normal          uv
        -0.5f,-0.5f,-0.5f,  0,0,-1,  0.0f,0.0f,
         0.5f,-0.5f,-0.5f,  0,0,-1,  1.0f,0.0f,
         0.5f, 0.5f,-0.5f,  0,0,-1,  1.0f,1.0f,
        -0.5f, 0.5f,-0.5f,  0,0,-1,  0.0f,1.0f,
        // front
        -0.5f,-0.5f, 0.5f,  0,0,1,  0.0f,0.0f,
         0.5f,-0.5f, 0.5f,  0,0,1,  1.0f,0.0f,
         0.5f, 0.5f, 0.5f,  0,0,1,  1.0f,1.0f,
        -0.5f, 0.5f, 0.5f,  0,0,1,  0.0f,1.0f,
        // left
        -0.5f, 0.5f, 0.5f,  -1,0,0,  1.0f,1.0f,
        -0.5f, 0.5f,-0.5f,  -1,0,0,  0.0f,1.0f,
        -0.5f,-0.5f,-0.5f,  -1,0,0,  0.0f,0.0f,
        -0.5f,-0.5f, 0.5f,  -1,0,0,  1.0f,0.0f,
        // right
         0.5f, 0.5f, 0.5f,  1,0,0,  0.0f,1.0f,
         0.5f,-0.5f, 0.5f,  1,0,0,  0.0f,0.0f,
         0.5f,-0.5f,-0.5f,  1,0,0,  1.0f,0.0f,
         0.5f, 0.5f,-0.5f,  1,0,0,  1.0f,1.0f,
         // bottom
         -0.5f,-0.5f,-0.5f,  0,-1,0,  0.0f,0.0f,
          0.5f,-0.5f,-0.5f,  0,-1,0,  1.0f,0.0f,
          0.5f,-0.5f, 0.5f,  0,-1,0,  1.0f,1.0f,
         -0.5f,-0.5f, 0.5f,  0,-1,0,  0.0f,1.0f,
         // top
         -0.5f, 0.5f,-0.5f,  0,1,0,  0.0f,0.0f,
         -0.5f, 0.5f, 0.5f,  0,1,0,  0.0f,1.0f,
          0.5f, 0.5f, 0.5f,  0,1,0,  1.0f,1.0f,
          0.5f, 0.5f,-0.5f,  0,1,0,  1.0f,0.0f,
    };
    unsigned int idx[] = {
        0,1,2, 0,2,3,
        4,5,6, 4,6,7,
        8,9,10, 8,10,11,
        12,13,14, 12,14,15,
        16,17,18, 16,18,19,
        20,21,22, 20,22,23
    };
    glGenVertexArrays(1, &cubeTexVAO);
    glGenBuffers(1, &cubeTexVBO);
    glGenBuffers(1, &cubeTexEBO);
    glBindVertexArray(cubeTexVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeTexVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cubeTexEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}


static unsigned int flatQuadVAO = 0, flatQuadVBO = 0, flatQuadEBO = 0;

void createFlatQuad()
{
    //        pos       normal   uv
    float v[] = {
        -0.5f, 0.0f, -0.5f,   0,1,0,  0.0f, 0.0f,
        -0.5f, 0.0f,  0.5f,   0,1,0,  0.0f, 1.0f,
         0.5f, 0.0f,  0.5f,   0,1,0,  1.0f, 1.0f,
         0.5f, 0.0f, -0.5f,   0,1,0,  1.0f, 0.0f,
    };
    unsigned int idx[] = { 0,1,2,  0,2,3 };

    glGenVertexArrays(1, &flatQuadVAO);
    glGenBuffers(1, &flatQuadVBO);
    glGenBuffers(1, &flatQuadEBO);
    glBindVertexArray(flatQuadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, flatQuadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, flatQuadEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}


void drawFlatTex(Shader& shader, glm::mat4 parent,
                 float posX, float posY, float posZ,
                 float scX,  float scZ,
                 unsigned int texID, glm::vec3 color,
                 float rotX, float rotY, float rotZ)
{
    shader.use();
    shader.setInt("uvUseRemap", 0);

    shader.setInt("texMode", 2);
    shader.setInt("texUnit", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  glm::vec3(1.0f));  // full ambient
    shader.setVec3("material.diffuse",  glm::vec3(1.0f));  // full diffuse
    shader.setVec3("material.specular", glm::vec3(0.0f));
    shader.setFloat("material.shininess", 1.0f);
    shader.setVec3("material.emissive",  glm::vec3(0.0f));
    shader.setFloat("alpha", 1.0f);

    shader.setVec2("texScale", glm::vec2(-1.0f, -1.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texID);


    GLint prevWrapS, prevWrapT;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &prevWrapS);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &prevWrapT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glm::mat4 m = parent;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0.0f) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1.0f, 0.0f, 0.0f));
    if (rotY != 0.0f) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0.0f, 1.0f, 0.0f));
    if (rotZ != 0.0f) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0.0f, 0.0f, 1.0f));
    m = glm::scale(m, glm::vec3(scX, 1.0f, scZ));
    shader.setMat4("model", m);

    glBindVertexArray(flatQuadVAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

 
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, prevWrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, prevWrapT);
    shader.setVec2("texScale", glm::vec2(1.0f, 1.0f));
}


void drawFlatTexRemap(Shader& shader, glm::mat4 parent,
                      float posX, float posY, float posZ,
                      float rotX, float rotY, float rotZ,
                      float scX, float scY, float scZ,
                      float u0, float v0, float u1, float v1,
                      unsigned int texID, glm::vec3 color)
{
    shader.use();
    shader.setInt("uvUseRemap", 1);
    shader.setVec4("uvRect", glm::vec4(u0, v0, u1, v1));
    shader.setInt("texMode", 2);
    shader.setInt("texUnit", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  glm::vec3(1.0f));
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.specular", glm::vec3(0.0f));
    shader.setFloat("material.shininess", 1.0f);
    shader.setVec3("material.emissive",  glm::vec3(0.0f));
    shader.setFloat("alpha", 1.0f);
    shader.setVec2("texScale", glm::vec2(-1.0f, -1.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glm::mat4 m = parent;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1, 0, 0));
    if (rotY != 0) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0, 1, 0));
    if (rotZ != 0) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0, 0, 1));
    m = glm::scale(m, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", m);

    glBindVertexArray(flatQuadVAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    shader.setInt("uvUseRemap", 0);
    shader.setVec2("texScale", glm::vec2(1.0f, 1.0f));
}


void drawDisc(Shader& shader, glm::mat4 parent,
              float posX, float posY, float posZ,
              float radius, glm::vec3 color)
{
    shader.use();
    shader.setInt("texMode", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  color * 0.6f);
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.specular", glm::vec3(0.0f));
    shader.setFloat("material.shininess", 1.0f);
    shader.setVec3("material.emissive",  glm::vec3(0.0f));
    shader.setFloat("alpha", 1.0f);

    glm::mat4 m = parent;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));

    m = glm::scale(m, glm::vec3(radius * 2.0f, 0.005f, radius * 2.0f));
    shader.setMat4("model", m);

    glBindVertexArray(cylTexVAO);
    glDrawElements(GL_TRIANGLES, cylTexIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}


void createCylinderTex(float radius, float height, int sectors)
{
    vector<float> verts;
    vector<unsigned int> indices;
    float halfH = height * 0.5f;
    float step = 2.0f * 3.1416f / sectors;

    // side
    for (int i = 0; i <= sectors; i++) {
        float angle = i * step;
        float x = cosf(angle), z = sinf(angle);
        float u = (float)i / sectors;
        // top ring
        verts.insert(verts.end(), { radius * x, halfH, radius * z,  x,0,z,  u,1.0f });
        // bottom ring
        verts.insert(verts.end(), { radius * x,-halfH, radius * z,  x,0,z,  u,0.0f });
    }
    for (int i = 0; i < sectors; i++) {
        int k = i * 2;
        indices.insert(indices.end(), { (unsigned)k,(unsigned)(k + 2),(unsigned)(k + 3),
                                        (unsigned)k,(unsigned)(k + 3),(unsigned)(k + 1) });
    }
    // yop cap
    int baseIdx = (int)(verts.size() / 8);
    verts.insert(verts.end(), { 0,halfH,0,  0,1,0,  0.5f,0.5f });
    for (int i = 0; i <= sectors; i++) {
        float angle = i * step;
        float x = cosf(angle), z = sinf(angle);
        float u = 0.5f + 0.5f * x, v2 = 0.5f + 0.5f * z;
        verts.insert(verts.end(), { radius * x,halfH,radius * z, 0,1,0, u,v2 });
    }
    for (int i = 0; i < sectors; i++) {
        indices.insert(indices.end(), { (unsigned)baseIdx,
                                        (unsigned)(baseIdx + i + 1),
                                        (unsigned)(baseIdx + i + 2) });
    }
    // bottom cap
    baseIdx = (int)(verts.size() / 8);
    verts.insert(verts.end(), { 0,-halfH,0,  0,-1,0,  0.5f,0.5f });
    for (int i = 0; i <= sectors; i++) {
        float angle = i * step;
        float x = cosf(angle), z = sinf(angle);
        float u = 0.5f + 0.5f * x, v2 = 0.5f + 0.5f * z;
        verts.insert(verts.end(), { radius * x,-halfH,radius * z, 0,-1,0, u,v2 });
    }
    for (int i = 0; i < sectors; i++) {
        indices.insert(indices.end(), { (unsigned)baseIdx,
                                        (unsigned)(baseIdx + i + 2),
                                        (unsigned)(baseIdx + i + 1) });
    }

    cylTexIndexCount = (int)indices.size();
    glGenVertexArrays(1, &cylTexVAO);
    glGenBuffers(1, &cylTexVBO);
    glGenBuffers(1, &cylTexEBO);
    glBindVertexArray(cylTexVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cylTexVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cylTexEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}


void createSphereTex(float radius, int sectors, int stacks)
{
    vector<float> verts;
    vector<unsigned int> indices;
    float pi = 3.1416f;
    for (int i = 0; i <= stacks; i++) {
        float phi = pi / 2 - i * (pi / stacks);
        float y = radius * sinf(phi);
        float r = radius * cosf(phi);
        for (int j = 0; j <= sectors; j++) {
            float theta = j * 2 * pi / sectors;
            float x = r * cosf(theta), z = r * sinf(theta);
            float nx = x / radius, ny = y / radius, nz = z / radius;
            float u = (float)j / sectors, v2 = (float)i / stacks;
            verts.insert(verts.end(), { x,y,z, nx,ny,nz, u,v2 });
        }
    }
    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < sectors; j++) {
            unsigned int a = i * (sectors + 1) + j, b = a + sectors + 1;
            indices.insert(indices.end(), { a,b,a + 1, b,b + 1,a + 1 });
        }
    }
    sphereTexIndexCount = (int)indices.size();
    glGenVertexArrays(1, &sphereTexVAO);
    glGenBuffers(1, &sphereTexVBO);
    glGenBuffers(1, &sphereTexEBO);
    glBindVertexArray(sphereTexVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sphereTexVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereTexEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}


void createConeTex(float radius, float height, int sectors)
{
    vector<float>        verts;
    vector<unsigned int> indices;
    float halfH = height * 0.5f;
    float pi= 3.1416f;
    float step  = 2.0f * pi / sectors;

    float nLen  = sqrtf(height * height + radius * radius);
    float nyN   = radius / nLen;   


    for (int i = 0; i < sectors; i++) {
        float a0 = i * step,       a1 = (i + 1) * step;
        float x0 = cosf(a0), z0 = sinf(a0);
        float x1 = cosf(a1), z1 = sinf(a1);
        float u0 = (float)i / sectors;
        float u1 = (float)(i + 1) / sectors;
        float uA = (u0 + u1) * 0.5f;
        float nx0 = height * x0 / nLen,  nz0 = height * z0 / nLen;
        float nx1 = height * x1 / nLen,  nz1 = height * z1 / nLen;
        float nxA = (nx0 + nx1) * 0.5f,  nzA = (nz0 + nz1) * 0.5f;

        int base = (int)(verts.size() / 8);
        verts.insert(verts.end(), { radius*x0, -halfH, radius*z0,  nx0, nyN, nz0,  u0, 0.0f });
        verts.insert(verts.end(), { radius*x1, -halfH, radius*z1,  nx1, nyN, nz1,  u1, 0.0f });
        verts.insert(verts.end(), { 0.0f,halfH, 0.0f,nxA, nyN, nzA,  uA, 1.0f });
        indices.insert(indices.end(), { (unsigned)base, (unsigned)(base+1), (unsigned)(base+2) });
    }


    int capBase = (int)(verts.size() / 8);
    verts.insert(verts.end(), { 0.0f, -halfH, 0.0f,  0,-1,0,  0.5f, 0.5f });
    for (int i = 0; i <= sectors; i++) {
        float a = i * step;
        float x = cosf(a), z = sinf(a);
        verts.insert(verts.end(), { radius*x, -halfH, radius*z,
                                    0, -1, 0,
                                    0.5f + 0.5f*x, 0.5f + 0.5f*z });
    }
    for (int i = 0; i < sectors; i++) {
        indices.insert(indices.end(), { (unsigned)capBase,
                                        (unsigned)(capBase + i + 2),
                                        (unsigned)(capBase + i + 1) });
    }

    coneTexIndexCount = (int)indices.size();
    glGenVertexArrays(1, &coneTexVAO);
    glGenBuffers(1, &coneTexVBO);
    glGenBuffers(1, &coneTexEBO);
    glBindVertexArray(coneTexVAO);
    glBindBuffer(GL_ARRAY_BUFFER, coneTexVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, coneTexEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

void drawConeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX,  float scY,  float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale,
    bool useTexture, float alpha, glm::vec2 texOffset)
{
    setTexMaterial(shader, texID, color, texMode, shininess, texScale, useTexture, alpha, texOffset);
    glm::mat4 m = parentTrans;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1, 0, 0));
    if (rotY != 0) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0, 1, 0));
    if (rotZ != 0) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0, 0, 1));
    m = glm::scale(m, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", m);
    glBindVertexArray(coneTexVAO);
    glDrawElements(GL_TRIANGLES, coneTexIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}


static void setTexMaterial(Shader& shader, unsigned int texID,
    glm::vec3 color, int callTexMode, float shininess, glm::vec2 texScale,
    bool useTexture, float alpha, glm::vec2 texOffset)
{
    shader.use();   
    shader.setInt("uvUseRemap", 0);
    shader.setInt("isWater", 0);
    shader.setInt("isWaterSurface", 0);
    shader.setInt("isWaterfall", 0);
    shader.setInt("isWaterStream", 0);
    shader.setInt("numImpacts", 0);

    int effectiveTexMode = useTexture
        ? ((texMode > 0) ? texMode : callTexMode)
        : 0;
    shader.setInt("texMode", effectiveTexMode);
    shader.setInt("texUnit", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient", color * 0.3f);
    shader.setVec3("material.diffuse", color);
    shader.setVec3("material.specular", glm::vec3(0.5f));
    shader.setFloat("material.shininess", shininess);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setFloat("alpha", alpha);
    shader.setVec2("texScale", texScale);
    shader.setVec2("texOffset", texOffset);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texID);
}


void drawCubeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale,
    bool useTexture, float alpha, glm::vec2 texOffset)
{
    setTexMaterial(shader, texID, color, texMode, shininess, texScale, useTexture, alpha, texOffset);
    glm::mat4 m = parentTrans;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1, 0, 0));
    if (rotY != 0) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0, 1, 0));
    if (rotZ != 0) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0, 0, 1));
    m = glm::scale(m, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", m);
    glBindVertexArray(cubeTexVAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
}


void drawCylinderTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale,
    bool useTexture, float alpha, glm::vec2 texOffset)
{
    setTexMaterial(shader, texID, color, texMode, shininess, texScale, useTexture, alpha, texOffset);
    glm::mat4 m = parentTrans;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1, 0, 0));
    if (rotY != 0) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0, 1, 0));
    if (rotZ != 0) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0, 0, 1));
    m = glm::scale(m, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", m);
    glBindVertexArray(cylTexVAO);
    glDrawElements(GL_TRIANGLES, cylTexIndexCount, GL_UNSIGNED_INT, 0);
}


void drawSphereTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale,
    bool useTexture, float alpha, glm::vec2 texOffset)
{
    setTexMaterial(shader, texID, color, texMode, shininess, texScale, useTexture, alpha, texOffset);
    glm::mat4 m = parentTrans;
    m = glm::translate(m, glm::vec3(posX, posY, posZ));
    if (rotX != 0) m = glm::rotate(m, glm::radians(rotX), glm::vec3(1, 0, 0));
    if (rotY != 0) m = glm::rotate(m, glm::radians(rotY), glm::vec3(0, 1, 0));
    if (rotZ != 0) m = glm::rotate(m, glm::radians(rotZ), glm::vec3(0, 0, 1));
    m = glm::scale(m, glm::vec3(scX, scY, scZ));
    shader.setMat4("model", m);
    glBindVertexArray(sphereTexVAO);
    glDrawElements(GL_TRIANGLES, sphereTexIndexCount, GL_UNSIGNED_INT, 0);
}



void drawPlane(Shader& shader){
    glm::vec3 white  = glm::vec3(0.97f, 0.97f, 0.97f);
    glm::vec3 orange = glm::vec3(0.98f, 0.40f, 0.08f);
    glm::vec3 glass  = glm::vec3(0.25f, 0.85f, 0.90f);
    glm::vec3 dark   = glm::vec3(0.12f, 0.12f, 0.12f);
    glm::vec3 grey   = glm::vec3(0.70f, 0.70f, 0.70f);

    shader.use();
    shader.setBool("useObjectColor", false);
    shader.setFloat("alpha", 1.0f);

    glm::mat4 P    = glm::mat4(1.0f);
    glm::mat4 pose = glm::mat4(1.0f);
    pose = glm::translate(pose, glm::vec3(planeX, groundY + planeY + 0.6f, planeZ));
    pose = glm::rotate(pose, glm::radians(planePitchExtra), glm::vec3(1, 0, 0));
    pose = glm::rotate(pose, glm::radians(planeYaw),        glm::vec3(0, 1, 0));

    float bodyR   = 1.20f;
    float bodyLen = 8.0f;
    float zFront  = bodyLen * 0.5f;
    float zBack   = -bodyLen * 0.5f;

    glm::mat4 fus = P;
    fus = glm::rotate(fus, glm::radians(90.0f), glm::vec3(1, 0, 0));

    glm::mat4 fuselageVisual = pose * fus;
    fuselageVisual = glm::rotate(fuselageVisual, glm::radians(-90.0f), glm::vec3(1, 0, 0));

    shader.setVec3("material.ambient",  white * 0.3f);
    shader.setVec3("material.diffuse",  white);
    shader.setVec3("material.specular", glm::vec3(0.4f));
    shader.setFloat("material.shininess", 32.0f);

    drawCylinder(shader, pose * fus, 0, 0, 0, 0, 0, 0, bodyR - 0.02f, bodyLen, bodyR);

    {
        shader.use();
        shader.setBool("useObjectColor", false);
        shader.setVec3("material.ambient",  white * 0.3f);
        shader.setVec3("material.diffuse",  white);
        shader.setVec3("material.specular", glm::vec3(0.4f));
        shader.setFloat("material.shininess", 32.0f);
        shader.setFloat("alpha", 1.0f);
        drawHalfSphere(shader, pose, 0.0f, 0.0f, 3.99f, 90.0f, 0.0f, 0.0f,
                       bodyR - 0.02f, 2.0f, bodyR, white);
    }

    drawPlaneInterior(shader, pose * P, bodyR, bodyLen);

    shader.setVec3("objectColor", glass);
    shader.setFloat("alpha", 0.6f);
    drawCubeColored(shader, pose * P, 0.0f, bodyR * 0.45f, zFront - 1.0f, 0, 0, 0,
                    bodyR * 0.6f, bodyR * 0.1f, bodyR * 0.5f, glass, 0.6f);

    float winZ[5] = { zFront - 3.6f, zFront - 4.3f, zFront - 5.0f, zFront - 5.7f, zFront - 6.4f };
    float winX  = 0.58f;
    float winY  = 0.0f;
    float winT  = 0.06f;
    float winH  = 0.30f;
    float winL  = 0.42f;
    float t     = windowSlide;
    float glassH = winH * (1.0f - t);
    float blackH = winH * t;
    float topY   = winY + winH * 0.5f;
    float glassY = topY - glassH * 0.5f;
    float blackY = topY - glassH - blackH * 0.5f;

    for (int i = 0; i < 5; i++){
        if (glassH > 0.001f)
            drawCubeColored(shader, fuselageVisual, -winX, glassY, winZ[i], 0, 0, 0,
                            winT, glassH, winL, glass, 0.55f);
        if (blackH > 0.001f)
            drawCubeColored(shader, fuselageVisual, -winX, blackY, winZ[i], 0, 0, 0,
                            winT, blackH, winL, dark);
        if (glassH > 0.001f)
            drawCubeColored(shader, fuselageVisual, +winX, glassY, winZ[i], 0, 0, 0,
                            winT, glassH, winL, glass, 0.55f);
        if (blackH > 0.001f)
            drawCubeColored(shader, fuselageVisual, +winX, blackY, winZ[i], 0, 0, 0,
                            winT, blackH, winL, dark);
    }

    float doorZ = zFront - 2.6f;
    float doorX = bodyR - 0.02f;
    float doorY = 0.0f;
    float doorW = 0.05f;
    float doorH = 0.95f;
    float doorL = 0.55f;

    glm::mat4 door = fuselageVisual;
    door = glm::translate(door, glm::vec3(doorX, doorY, doorZ));
    door = glm::translate(door, glm::vec3(-1.73f, 0.0f, 0.0f));
    door = glm::rotate(door, glm::radians(-doorAngle), glm::vec3(0, 1, 0));
    door = glm::translate(door, glm::vec3(+1.73f, 0.0f, 0.25f));
    drawCubeColored(shader, door, -1.79f, 0.08f, 0, 0, 0, 0,
                    doorW * 0.80f, doorH * 0.50f, doorL * 0.80f, orange);
    drawCubeColored(shader, fuselageVisual, doorX - 1.78f, doorY + 0.08f, doorZ + 0.25f, 0, 0, 0,
                    doorW * 0.80f, doorH * 0.50f, doorL * 0.80f, dark);

    glm::mat4 doorR = fuselageVisual;
    doorR = glm::translate(doorR, glm::vec3(-doorX, doorY, doorZ));
    doorR = glm::translate(doorR, glm::vec3(+1.73f, 0.0f, 0.0f));
    doorR = glm::rotate(doorR, glm::radians(+doorAngle), glm::vec3(0, 1, 0));
    doorR = glm::translate(doorR, glm::vec3(-1.73f, 0.0f, 0.25f));
    drawCubeColored(shader, doorR, +1.78f, 0.08f, 0, 0, 0, 0,
                    doorW * 0.80f, doorH * 0.50f, doorL * 0.80f, orange);
    drawCubeColored(shader, fuselageVisual, 0.59f, doorY + 0.08f, doorZ + 0.25f, 0, 0, 0,
                    doorW * 0.80f, doorH * 0.50f, doorL * 0.80f, dark);

    float wingZ       = zFront - 4.4f;
    float wingY       = -0.22f;
    float wingLenX    = 6.4f;
    float wingThkY    = 0.12f;
    float wingWidZ    = 1.0f;
    float halfWing    = wingLenX * 0.5f;
    float gap         = bodyR * 1.005f;
    float wingHalfLen = halfWing - gap;

    drawCubeColored(shader, pose * P,  +((gap + wingHalfLen) * 0.48f), wingY, wingZ, 0, 0, 0,
                    wingHalfLen, wingThkY, wingWidZ, white);
    drawCubeColored(shader, pose * P,  -((gap + wingHalfLen) * 0.48f), wingY, wingZ, 0, 0, 0,
                    wingHalfLen, wingThkY, wingWidZ, white);
    drawCubeColored(shader, pose * P,  +((gap + wingHalfLen) * 0.48f), wingY + 0.05f, wingZ + 0.385f, 0, 0, 0,
                    wingHalfLen + 0.05f, 0.04f, 0.22f, orange);
    drawCubeColored(shader, pose * P,  -((gap + wingHalfLen) * 0.48f), wingY + 0.05f, wingZ + 0.385f, 0, 0, 0,
                    wingHalfLen + 0.05f, 0.04f, 0.22f, orange);

    float tipLenX    = 1.1f;
    float tipThkY    = wingThkY;
    float tipWidZ    = wingWidZ;
    float wingEdgeX  = (gap * 0.5f) + wingHalfLen;
    float tipX       = wingEdgeX + (tipLenX * 0.48f);
    float tipY       = wingY;
    float tipZ       = wingZ;
    drawTriPrism(shader, pose * P, +tipX - 0.05f, tipY, tipZ, 0.0f, 0.0f, 0.0f,
                 tipLenX, tipThkY, tipWidZ, orange);
    drawTriPrism(shader, pose * P, -tipX + 0.05f, tipY, tipZ, 180.0f, 180.0f, 0.0f,
                 tipLenX, tipThkY, tipWidZ, orange);

    for (int s = -1; s <= 1; s += 2){
        float ex = 1.75f * s;
        float ez = wingZ;
        float ey = wingY - 0.3f;

        glm::mat4 eng = P;
        eng = glm::translate(eng, glm::vec3(ex, ey, ez));
        eng = glm::rotate(eng, glm::radians(90.0f), glm::vec3(1, 0, 0));

        shader.setVec3("material.ambient",  orange * 0.3f);
        shader.setVec3("material.diffuse",  orange);
        shader.setVec3("material.specular", glm::vec3(0.4f));
        shader.setFloat("material.shininess", 32.0f);
        drawCylinder(shader, pose * eng, 0, 0, 0, 0, 0, 0, 0.62f, 1.50f, 0.62f);

        glm::mat4 fan = P;
        fan = glm::translate(fan, glm::vec3(ex, ey, ez + 0.83f));
        fan = glm::rotate(fan, glm::radians(90.0f), glm::vec3(1, 0, 0));
        if (fanOn || engineAutoOn)
            fan = glm::rotate(fan, glm::radians(turbineRot), glm::vec3(0, 1, 0));

        glm::vec3 fanColor = glm::vec3(0.70f);
        shader.setVec3("material.ambient",  fanColor * 0.3f);
        shader.setVec3("material.diffuse",  fanColor);
        shader.setVec3("material.specular", glm::vec3(0.6f));
        shader.setFloat("material.shininess", 64.0f);
        drawCylinder(shader, pose * fan, 0, 0, 0, 0, 0, 0, 0.10f, 0.10f, 0.10f);

        for (int b = 0; b < 10; b++){
            float ang = b * (360.0f / 10.0f);
            glm::mat4 blade = fan;
            blade = glm::rotate(blade, glm::radians(ang), glm::vec3(0, 1, 0));
            drawCubeColored(shader, pose * blade, 0, 0, 0.18f, 0, 0, 0,
                            0.05f, 0.02f, 0.36f, glm::vec3(0.70f, 0.70f, 0.70f));
        }
    }

    drawPlaneLandingGear(shader, pose * P, bodyR, bodyLen, zFront, zBack);

    float tailWingZ       = zBack + 0.55f;
    float tailWingY       = 0.18f;
    float tailWingLenX    = 2.8f;
    float tailWingThkY    = 0.10f;
    float tailWingWidZ    = 0.75f;
    float tailGap         = bodyR * 1.02f;
    float tailHalf        = tailWingLenX * 0.5f;
    float tailWingHalfLen = tailHalf - tailGap;
    float tailWingCenterX = (tailGap * 0.5f) + (tailWingHalfLen * 0.5f);
    float rightWingLen    = tailWingHalfLen + 0.4f;

    drawCubeColored(shader, pose * P,
                     tailWingCenterX + rightWingLen * 0.5f, tailWingY, tailWingZ,
                    0, 0, 0, rightWingLen + 0.25f, tailWingThkY, tailWingWidZ, white);
    drawCubeColored(shader, pose * P,
                    -(tailWingCenterX + rightWingLen * 0.5f), tailWingY, tailWingZ,
                    0, 0, 0, rightWingLen + 0.25f, tailWingThkY, tailWingWidZ, white);

    float tailStripY    = tailWingY + 0.04f;
    float tailStripZ    = tailWingZ + 0.27f;
    float tailStripThkY = 0.04f;
    float tailStripWidZ = 0.16f;
    float orangeLen     = rightWingLen + 0.25f;
    drawCubeColored(shader, pose * P,
                     tailWingCenterX + rightWingLen * 0.5f, tailStripY, tailStripZ,
                    0, 0, 0, orangeLen, tailStripThkY, tailStripWidZ, orange);
    drawCubeColored(shader, pose * P,
                    -(tailWingCenterX + rightWingLen * 0.5f), tailStripY, tailStripZ,
                    0, 0, 0, orangeLen, tailStripThkY, tailStripWidZ, orange);

    float tailHalfX    = tailWingLenX * 0.5f;
    float tailTipLenX  = 0.55f;
    float tailTipThkY  = tailWingThkY;
    float tailTipWidZ  = tailWingWidZ;
    float tailTipX     = tailHalfX + (tailTipLenX * 0.48f);
    float tailTipY     = tailWingY;
    float tailTipZ     = tailWingZ;
    drawTriPrism(shader, pose * P,  +tailTipX, tailTipY, tailTipZ, 0.0f, 0.0f, 0.0f,
                 tailTipLenX, tailTipThkY, tailTipWidZ, orange);
    drawTriPrism(shader, pose * P,  -tailTipX, tailTipY, tailTipZ, 180.0f, 180.0f, 0.0f,
                 tailTipLenX, tailTipThkY, tailTipWidZ, orange);

    float finHeight   = 1.25f;
    float finBaseY    = bodyR * 0.98f;
    float finCenterY  = finBaseY + finHeight * 0.5f;
    drawTriPrism(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.75f,
                 90.0f, 180.0f, 90.0f, finHeight, 0.12f, 1.90f, white);
    drawCubeColored(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.1f, 0, 0, 0,
                    0.15f, finHeight + 0.65f, 0.10f, orange);

    float llX = 0.55f;
    float llY = -0.32f;
    float llZ = zFront + 0.35f;

    glm::vec3 lampOffColor = glm::vec3(0.6f);
    glm::vec3 lampOnColor  = glm::vec3(0.2f, 1.0f, 0.2f);
    glm::vec3 lampBodyColor = lightsOn ? lampOnColor : lampOffColor;

    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  lampBodyColor * 0.4f);
    shader.setVec3("material.diffuse",  lampBodyColor);
    shader.setVec3("material.specular", glm::vec3(0.1f));
    shader.setFloat("material.shininess", 8.0f);
    shader.setFloat("alpha", 1.0f);

    if (lightsOn)
        shader.setVec3("material.emissive", glm::vec3(0.2f, 1.0f, 0.2f) * 1.8f);
    else
        shader.setVec3("material.emissive", glm::vec3(0.0f));

    float lampR   = 0.06f;
    float lampLen = 0.10f;
    drawCylinder(shader, fuselageVisual, -llX + 0.1f, llY, llZ, 90, 0, 0, lampR, lampLen, lampR);
    drawCylinder(shader, fuselageVisual, +llX - 0.1f, llY, llZ, 90, 0, 0, lampR, lampLen, lampR);
}


void drawAirportPlanes(Shader& shader){
    float offsets[3][3] = {
        {-8.0f, 0.0f, -10.0f},
        {-8.0f, 0.0f,  10.0f},
        { 0.0f, 0.0f,  18.0f}
    };
    for (int i = 0; i < 3; i++){
        planeX   = offsets[i][0];
        planeY   = 0.0f;
        planeZ   = offsets[i][2];
        planeYaw = 90.0f;
        drawPlane(shader);
    }
}


void updateWindsock(float dt) {
    if (dt > 0.02f) dt = 0.02f;
    if (!sockInited) {
        for (int i = 0; i < SOCK_NODES; i++) {
            sockPos[i] = SOCK_ANCHOR + glm::vec3(0.0f, -SOCK_REST * i, 0.0f);
            sockVel[i] = glm::vec3(0.0f);
        }
        sockInited = true;
    }


    float flutter = sinf((float)glfwGetTime() * 4.0f) * 0.15f;
    glm::vec3 currentWind = globalWindDir * (globalWindSpeed + flutter);

    const float mass = 0.08f, damp = 10.0f, grav = 9.8f;
    const int subSteps = 8;
    float sdt = dt / (float)subSteps;

    for (int s = 0; s < subSteps; s++) {
        sockPos[0] = SOCK_ANCHOR;
        for (int i = 1; i < SOCK_NODES; i++) {
            glm::vec3 gravity = glm::vec3(0.0f, -grav * mass, 0.0f);
            glm::vec3 wind = currentWind * mass * 6.0f; 
            glm::vec3 damping = -damp * sockVel[i];
            glm::vec3 accel = (gravity + wind + damping) / mass;
            sockVel[i] += accel * sdt;
            sockPos[i] += sockVel[i] * sdt;
        }
  
        for (int i = 1; i < SOCK_NODES; i++) {
            glm::vec3 toParent = sockPos[i] - sockPos[i - 1];
            float dist = glm::length(toParent);
            if (dist > 0.0001f) {
                sockPos[i] = sockPos[i - 1] + (toParent / dist) * SOCK_REST;
                sockVel[i] = (sockPos[i] - (sockPos[i] - sockVel[i] * sdt)) / sdt;
            }
        }
    }
}

void drawWindsock(Shader& shader) {
    glm::vec3 orange = glm::vec3(1.0f, 0.38f, 0.0f);
    glm::vec3 white = glm::vec3(1.0f, 1.0f, 1.0f);
    glm::vec3 poleC = glm::vec3(0.3f, 0.32f, 0.35f);
    glm::mat4 I = glm::mat4(1.0f);

    shader.use();
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setFloat("alpha", 1.0f);


    shader.setVec3("material.diffuse", poleC);
    float poleH = SOCK_ANCHOR.y - (-0.5f);
    drawCylinder(shader, I, SOCK_ANCHOR.x, -0.5f + poleH * 0.5f, SOCK_ANCHOR.z, 0, 0, 0, 0.08f, poleH, 0.08f);

  
    for (int i = 0; i < SOCK_NODES - 1; i++) {
        glm::vec3 start = sockPos[i];
        glm::vec3 end = sockPos[i + 1];
        glm::vec3 dir = end - start;
        float h = glm::length(dir);
        if (h < 0.001f) continue;

        glm::vec3 col = (i % 2 == 0) ? orange : white;
        shader.setVec3("material.diffuse", col);
        shader.setVec3("material.ambient", col * 0.3f);


        glm::vec3 unitDir = dir / h;
        glm::vec3 yUp(0.0f, 1.0f, 0.0f);
        glm::mat4 segM = glm::translate(I, (start + end) * 0.5f);

        if (glm::abs(glm::dot(unitDir, yUp)) < 0.999f) {
            glm::vec3 axis = glm::normalize(glm::cross(yUp, unitDir));
            float angle = acosf(glm::dot(yUp, unitDir));
            segM = glm::rotate(segM, angle, axis);
        }
        else if (unitDir.y < 0.0f) {
            segM = glm::rotate(segM, glm::pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));
        }

        float t = (float)i / (float)(SOCK_NODES - 1);
        float r = 0.15f * (1.0f - 0.72f * t); 
        drawCylinder(shader, segM, 0, 0, 0, 0, 0, 0, 2.0f * r, h, 2.0f * r);
    }
}


glm::vec3 flagNodePos[FLAG_COUNT][FLAG_NODES];
glm::vec3 flagNodeVel[FLAG_COUNT][FLAG_NODES];

static glm::vec3 s_flagAnchor[FLAG_COUNT];  
static glm::vec3 s_flagColor[FLAG_COUNT]; 
static bool      s_flagInited = false;


void initFlags(float bkX, float gnd, float cz)
{
    const glm::vec3 flagRed = {0.85f, 0.12f, 0.12f};
    const glm::vec3 flagBlu = {0.10f, 0.30f, 0.70f};
    float fpX = bkX + 5.5f;
    int fi = 0;
    for (int s : {-1, 1}) {
        for (int f = 0; f < 3; f++, fi++) {
            float fpZ = cz + s * (6.0f + f * 2.5f);
            s_flagAnchor[fi] = glm::vec3(fpX, gnd + 3.60f, fpZ);
            s_flagColor [fi] = (f % 2 == 0) ? flagRed : flagBlu;
        }
    }
    s_flagInited = false; 
}

void updateFlags(float dt)
{
    if (dt > 0.02f) dt = 0.02f;

    glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 windXZ  = glm::vec3(globalWindDir.x, 0.0f, globalWindDir.z);
    float     wLen    = glm::length(windXZ);
    if (wLen < 0.001f) windXZ = glm::vec3(1.0f, 0.0f, 0.0f);
    else windXZ /= wLen;

    glm::vec3 windSide = glm::cross(windXZ, worldUp);

    if (!s_flagInited) {
        for (int fi = 0; fi < FLAG_COUNT; fi++) {
            for (int i = 0; i < FLAG_NODES; i++) {
                flagNodePos[fi][i] = s_flagAnchor[fi] + windXZ * (FLAG_REST * i);
                flagNodeVel[fi][i] = glm::vec3(0.0f);
            }
        }
        s_flagInited = true;
    }

    float t = (float)glfwGetTime();

  
    float effWind = glm::max(0.0f, globalWindSpeed + sinf(t * 0.9f) * 0.2f);

   
    const float mass = 0.05f, damp = 3.5f;
    const int   subSteps = 8;
    float sdt = dt / (float)subSteps;

    for (int step = 0; step < subSteps; step++) {
        float ts = t + step * sdt;  

        for (int fi = 0; fi < FLAG_COUNT; fi++) {
            flagNodePos[fi][0] = s_flagAnchor[fi];
            flagNodeVel[fi][0] = glm::vec3(0.0f);

            for (int i = 1; i < FLAG_NODES; i++) {
                float norm = (float)i / (float)(FLAG_NODES - 1);

                
                glm::vec3 windF = windXZ * (effWind * 6.0f * mass);

                
                float sideAmp = norm * effWind * 0.045f;
                float ph1 = ts * 0.7f - i * 0.9f;
                float ph2 = ts * 1.3f - i * 0.5f + 1.1f;
                glm::vec3 billowF = windSide * ((sinf(ph1) * 0.65f + sinf(ph2) * 0.35f)
                                                * sideAmp * 300.0f * mass);

               
                glm::vec3 gravF = glm::vec3(0.0f, -6.0f * mass, 0.0f);
                glm::vec3 dampF = -damp * flagNodeVel[fi][i];

                flagNodeVel[fi][i] += ((windF + billowF + gravF + dampF) / mass) * sdt;
                flagNodePos[fi][i] += flagNodeVel[fi][i] * sdt;
            }

            
            for (int i = 1; i < FLAG_NODES; i++) {
                glm::vec3 toParent = flagNodePos[fi][i] - flagNodePos[fi][i - 1];
                float dist = glm::length(toParent);
                if (dist > 0.0001f)
                    flagNodePos[fi][i] = flagNodePos[fi][i - 1] + (toParent / dist) * FLAG_REST;
            }
        }
    }
}

void drawFlags(Shader& shader)
{
    if (!s_flagInited) return;

    static unsigned int flagVAO = 0, flagVBO = 0;
    if (flagVAO == 0) {
        glGenVertexArrays(1, &flagVAO);
        glGenBuffers(1, &flagVBO);
        glBindVertexArray(flagVAO);
        glBindBuffer(GL_ARRAY_BUFFER, flagVBO);
        glBufferData(GL_ARRAY_BUFFER,
                     FLAG_NODES * 2 * 6 * sizeof(float),
                     nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                              6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE,
                              6 * sizeof(float), (void*)(3 * sizeof(float)));
        glBindVertexArray(0);
    }

    shader.use();
    shader.setInt("texMode", 0);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setFloat("material.shininess", 8.0f);
    shader.setVec3("material.specular",  glm::vec3(0.04f));
    shader.setFloat("alpha", 1.0f);
    shader.setMat4("model", glm::mat4(1.0f));

    glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f);
    GLboolean cullWasEnabled = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);

    for (int fi = 0; fi < FLAG_COUNT; fi++) {
        glm::vec3 col = s_flagColor[fi];
        shader.setVec3("material.diffuse", col);
        shader.setVec3("material.ambient", col * 0.35f);

      
        float verts[FLAG_NODES * 2 * 6];
        int vi = 0;
        for (int i = 0; i < FLAG_NODES; i++) {
            glm::vec3 pos = flagNodePos[fi][i];

            glm::vec3 tang;
            if (i < FLAG_NODES - 1) tang = flagNodePos[fi][i + 1] - pos;
            else                     tang = pos - flagNodePos[fi][i - 1];
            float tLen = glm::length(tang);
            if (tLen > 0.0001f) tang /= tLen;
            else tang = glm::vec3(1.0f, 0.0f, 0.0f);

            glm::vec3 nrm = glm::normalize(glm::cross(tang, worldUp));

            glm::vec3 top = pos + worldUp * (FLAG_H * 0.5f);
            glm::vec3 bot = pos - worldUp * (FLAG_H * 0.5f);

            verts[vi++] = top.x; verts[vi++] = top.y; verts[vi++] = top.z;
            verts[vi++] = nrm.x; verts[vi++] = nrm.y; verts[vi++] = nrm.z;
            verts[vi++] = bot.x; verts[vi++] = bot.y; verts[vi++] = bot.z;
            verts[vi++] = nrm.x; verts[vi++] = nrm.y; verts[vi++] = nrm.z;
        }

        glBindVertexArray(flagVAO);
        glBindBuffer(GL_ARRAY_BUFFER, flagVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, FLAG_NODES * 2);
        glBindVertexArray(0);
    }

    if (cullWasEnabled) glEnable(GL_CULL_FACE);
}