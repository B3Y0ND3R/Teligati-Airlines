#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "shader.h"

// ── Airplane flight state ────────────────────────────────────────────────────
extern float turbineRot;
extern bool  fanOn;
extern bool  lightsOn;
extern bool  takeoffMode;
extern bool  landingMode;
extern float planeY;
extern float planePitchExtra;
extern bool  doorOpen;
extern bool  windowOpen;
extern float doorAngle;
extern float windowSlide;
extern float groundY;
extern bool  engineAutoOn;
extern float gearAngle;
extern float planeX;
extern float planeZ;
extern float planeYaw;
extern float boxx, boxy, boxz, bx;
extern float roto, an, andir, rotodir;

// Global Wind Variables
extern glm::vec3 globalWindDir;
extern float globalWindSpeed;
extern float windTimer;

//Physics-based flight
extern float planeSpeed;     // current airspeed (world units/s)
extern bool  planeAirborne;  // true once lift >= weight

// Windsock chain simulation
constexpr int SOCK_NODES = 8;
extern glm::vec3 sockPos[SOCK_NODES];
extern glm::vec3 sockVel[SOCK_NODES];
void updateWindsock(float dt);
void drawWindsock(Shader& shader);

// Control-tower lift (elevator)
// Heights computed from new tower geometry:
//   GND=-0.5, baseH=4.0, neckH=0.5, expH=8.5, flareH=0.66, cabH=2.5
//   cabBot = GND+4.0+0.5+8.5+0.66 = 13.16
constexpr float LIFT_FLOOR0 = -0.35f;  // ground: shaft bottom door  (GND + 0.15)
constexpr float LIFT_FLOOR1 = 12.42f;  // cab finished floor (aligns with cabBot + floor slab)
extern float liftY;         // current Y of lift cab bottom
extern float liftDoorOpen;  // 0 = closed, 1 = fully open (sliding door)
extern bool  liftMoving;    // true while the cab is travelling
extern int   liftFloor;     // floor currently at (0=base, 1=cab)
void updateLift(float dt);
void callLift(int targetFloor);  // 0 = send to base, 1 = send to cab

//GPU geometry buffers 
extern unsigned int cubeVAO, cubeVBO, cubeEBO;
extern unsigned int cylVAO, cylVBO, cylEBO;
extern unsigned int triVAO, triVBO, triEBO;
extern unsigned int sphereVAO, sphereVBO, sphereEBO;
// Texture-capable VAOs (8-float stride: pos+normal+uv)
extern unsigned int cubeTexVAO, cubeTexVBO, cubeTexEBO;
extern unsigned int cylTexVAO, cylTexVBO, cylTexEBO;
extern unsigned int sphereTexVAO, sphereTexVBO, sphereTexEBO;
extern int cubeIndexCount;
extern int cylIndexCount;
extern int triIndexCount;
extern int sphereIndexCount;
extern int cylTexIndexCount;
extern int sphereTexIndexCount;
extern unsigned int coneTexVAO;
extern int coneTexIndexCount;

extern unsigned int texRunway;
extern unsigned int texWall;
extern unsigned int texWall2;
extern unsigned int texFloor;
extern unsigned int texCeil;
extern unsigned int texMarble;
extern unsigned int texGrass;
extern unsigned int texConcrete;
extern unsigned int texHeli;
extern unsigned int texFuselage;   // metal.jpg — fuselage (pendant socket fallback)
extern unsigned int texBulbGlass;  // bulb_glass.png — frosted warm glass (terminal pendants only)
extern unsigned int texPendantCanopy;   // pendant_canopy.jpg — ceiling rose (fallback: ceil)
extern unsigned int texPendantCord;     // pendant_cord.jpg — fabric cord (fallback: wall_2)
extern unsigned int texPendantSocket;   // pendant_socket.jpg — metal socket (fallback: metal)
extern unsigned int texSphere;
extern unsigned int texCone;
// New contextual textured objects
extern unsigned int texCorrugatedTank;   // corrugated metal — fuel storage cylinder bodies
extern unsigned int texEarthGlobe;       // NASA earth map  — decorative globe sphere
extern unsigned int texRadarDome;        // white painted surface — control-tower radome sphere
extern unsigned int texTrafficCone;      // orange/rust surface  — traffic cone objects
extern unsigned int texWcWall;           // wc_wall.jpg — washroom wall (marble tile)
extern unsigned int texWcFloor;          // terminal washroom floor
extern unsigned int texDoor;             // door.jpg — stall / wood door faces
extern unsigned int texWcPorcelain;      // toilet bowl / cistern ceramic
extern unsigned int texWcSeat;           // matte seat plastic / finish
extern unsigned int texWcChrome;         // flush plate / metal hardware
extern unsigned int texWcSignMen;        // men.jpg
extern unsigned int texWcSignWomen;      // women.jpg
extern unsigned int texBasin;            // basin.jpg — sink bowls
extern unsigned int texA;
// Global texture-mode (set by V key in main.cpp — 0=off,1=simple,2=blended,3=emissive)
extern int texMode;

// Geometry creation 

void createCube();
void createCylinder(float radius, float height, int sectors);
void createTriPrism();
void createHalfSphere(float radius, int segments, int rings);
// Texture-capable geometry builders
void createCubeTex();
void createFlatQuad();
// Optional rotX/rotY/rotZ in degrees (after translate, before scale); quad starts in XZ plane, normal +Y.
void drawFlatTex(Shader& shader, glm::mat4 parent,
                 float posX, float posY, float posZ,
                 float scX,  float scZ,
                 unsigned int texID, glm::vec3 color,
                 float rotX = 0.0f, float rotY = 0.0f, float rotZ = 0.0f);
// UV rectangle in texture space (u0,v0)-(u1,v1); quad is XZ then T*Rx*Ry*Rz*S (same as textured cube helpers).
void drawFlatTexRemap(Shader& shader, glm::mat4 parent,
                      float posX, float posY, float posZ,
                      float rotX, float rotY, float rotZ,
                      float scX, float scY, float scZ,
                      float u0, float v0, float u1, float v1,
                      unsigned int texID, glm::vec3 color);
void drawDisc(Shader& shader, glm::mat4 parent,
              float posX, float posY, float posZ,
              float radius, glm::vec3 color);
void createCylinderTex(float radius, float height, int sectors);
void createConeTex(float radius, float height, int sectors);
void drawConeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX,  float scY,  float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale);
void createSphereTex(float radius, int sectors, int stacks);

// ── Primitive draw helpers ───────────────────────────────────────────────────
void drawCube(Shader& shader, glm::mat4 model);
void drawCylinder(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ);
void drawTriPrism(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ,
                  glm::vec3 color);
void drawHalfSphere(Shader& shader, glm::mat4 parentTrans,
                    float posX, float posY, float posZ,
                    float rotX, float rotY, float rotZ,
                    float scX,  float scY,  float scZ,
                    glm::vec3 color);
// alpha   : transparency (1 = opaque)
// shininess : Phong shininess exponent (1=matte … 256=mirror)
// specStr : specular colour multiplier  (0=no specular … 1=full)
void drawCubeColored(Shader& shader, glm::mat4 parentTrans,
                     float posX, float posY, float posZ,
                     float rotX, float rotY, float rotZ,
                     float scX,  float scY,  float scZ,
                     glm::vec3 color,
                     float alpha     = 1.0f,
                     float shininess = 32.0f,
                     float specStr   = 1.0f);

// ── Texture utility ──────────────────────────────────────────────────────────
unsigned int loadTexture(const char* path);
// Single 1×1 RGBA texture — safe bind when a file fails or would otherwise use ID 0 (avoids driver crashes).
unsigned int getFallbackTexture();

// ── Textured draw helpers ─────────────────────────────────────────────────────
// texMode: 1=simple texture, 2=blended texture+color
void drawCubeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f));

void drawCylinderTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f));

void drawSphereTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f));

// Airplane draw
void drawPlane(Shader& shader);
void drawAirportPlanes(Shader& shader);
