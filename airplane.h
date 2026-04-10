#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "shader.h"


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


extern glm::vec3 globalWindDir;
extern float globalWindSpeed;
extern float windTimer;


extern float planeSpeed;    
extern bool  planeAirborne;  

// Helicopter Globals
extern float heliX;
extern float heliY;
extern float heliZ;
extern float heliYaw;
extern float heliPitch;
extern float heliRoll;
extern float heliDoorAngle;
extern float heliDoorTarget;
extern float heliRotorSpeed;
extern float heliTurbineRot;
extern unsigned int texHeliBody;
extern unsigned int texHeliRotor;
extern unsigned int texHeliSkid;
extern unsigned int texDarkPlastic;
extern bool  showCrosshair;


constexpr int SOCK_NODES = 8;
extern glm::vec3 sockPos[SOCK_NODES];
extern glm::vec3 sockVel[SOCK_NODES];
void updateWindsock(float dt);
void drawWindsock(Shader& shader);


constexpr int FLAG_NODES = 20;  
constexpr int FLAG_COUNT = 6;   
constexpr float FLAG_REST = 0.033f; 
constexpr float FLAG_H    = 0.52f; 
extern glm::vec3 flagNodePos[FLAG_COUNT][FLAG_NODES];
extern glm::vec3 flagNodeVel[FLAG_COUNT][FLAG_NODES];
void initFlags(float bkX, float groundY, float cz);
void updateFlags(float dt);
void drawFlags(Shader& shader);


constexpr float LIFT_FLOOR0 = -0.35f; 
constexpr float LIFT_FLOOR1 = 12.42f;  
extern float liftY;         
extern float liftDoorOpen;  
extern bool  liftMoving;    
extern int   liftFloor;     
void updateLift(float dt);
void callLift(int targetFloor);  


extern unsigned int cubeVAO, cubeVBO, cubeEBO;
extern unsigned int cylVAO, cylVBO, cylEBO;
extern unsigned int triVAO, triVBO, triEBO;
extern unsigned int sphereVAO, sphereVBO, sphereEBO;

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
extern unsigned int texFuselage;   
extern unsigned int texBulbGlass;  
extern unsigned int texPendantCanopy;   
extern unsigned int texPendantCord;     
extern unsigned int texPendantSocket;   
extern unsigned int texSphere;
extern unsigned int texCone;

extern unsigned int texCorrugatedTank;   
extern unsigned int texEarthGlobe;       
extern unsigned int texRadarDome;        
extern unsigned int texTrafficCone;     
extern unsigned int texWcWall;           
extern unsigned int texWcFloor;          
extern unsigned int texDoor;             
extern unsigned int texWcPorcelain;      
extern unsigned int texWcSeat;           
extern unsigned int texWcChrome;        
extern unsigned int texWcSignMen;        
extern unsigned int texWcSignWomen;      
extern unsigned int texBasin;            
extern unsigned int texA;
extern unsigned int texDex;      
extern unsigned int texFountainWater;
extern unsigned int texHumanSkin;
extern unsigned int texHumanFace;
extern unsigned int texHumanMouth;
extern unsigned int texHumanFabric;
extern unsigned int texChairFabric;
extern unsigned int texMetalFrame;
extern unsigned int texDarkPlastic;
extern unsigned int texConveyerBelt;
extern unsigned int texBagRest;
extern unsigned int texBackpack;

extern unsigned int texBackpack;
extern unsigned int texHeliRadar;
extern unsigned int texHeliMFD;

extern unsigned int texWorkMouse;
extern unsigned int texWorkKB;
extern unsigned int texWorkPrinter;
extern unsigned int texMonitor;

extern unsigned int texPlaneBody;
extern unsigned int texPlaneEngineCap;
extern unsigned int texPlaneExhaust;
extern unsigned int texPlaneFloor;
extern unsigned int texPlaneCeil;

extern unsigned int texHumanHair;
extern unsigned int texHumanHead;
extern unsigned int texLeaf;
extern unsigned int texBark;

extern int texMode;



void createCube();
void createCylinder(float radius, float height, int sectors);
void createTriPrism();
void createHalfSphere(float radius, int segments, int rings);

void createCubeTex();
void createFlatQuad();
void createToiletSeatBSA();
void createToiletLidBSA();
void createToiletBowlBSA();
void createGateArchBSA();
void createGateBannerBSA();

void drawToiletSeatBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float scaleY, glm::vec3 color);
void drawToiletLidBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float rotX, float scaleY, float scaleXZ, glm::vec3 color);
void drawToiletBowlBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float scaleY, glm::vec3 color);
void drawGateArchBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float scaleFactor, glm::vec3 color, float spec, float shininess, unsigned int texID = 0);
void drawGateBannerBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float scaleFactor, glm::vec3 color, unsigned int texID);

void drawFlatTex(Shader& shader, glm::mat4 parent,
                 float posX, float posY, float posZ,
                 float scX,  float scZ,
                 unsigned int texID, glm::vec3 color,
                 float rotX = 0.0f, float rotY = 0.0f, float rotZ = 0.0f);

void drawFlatTexRemap(Shader& shader, glm::mat4 parent,
                      float posX, float posY, float posZ,
                      float rotX, float rotY, float rotZ,
                      float scX, float scY, float scZ,
                      float u0, float v0, float u1, float v1,
                      unsigned int texID, glm::vec3 color);
void drawDisc(Shader& shader, glm::mat4 parent,
              float posX, float posY, float posZ,
              float radius, glm::vec3 color);
void drawDiscTextured(Shader& shader, glm::mat4 parent,
                      float posX, float posY, float posZ,
                      float radius, unsigned int texID, glm::vec3 color);
void createCylinderTex(float radius, float height, int sectors);
void createConeTex(float radius, float height, int sectors);
void drawConeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX,  float scY,  float scZ,
    unsigned int texID,
    glm::vec3 color, int texMode, float shininess,
    glm::vec2 texScale,
    bool useTexture = true,
    float alpha = 1.0f,
    glm::vec2 texOffset = glm::vec2(0.0f));
void createSphereTex(float radius, int sectors, int stacks);


void drawCube(Shader& shader, glm::mat4 model);
void drawCylinder(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ);
void drawCylinderNoCaps(Shader& shader, glm::mat4 parentTrans,
                        float posX, float posY, float posZ,
                        float rotX, float rotY, float rotZ,
                        float scX, float scY, float scZ);
void drawTriPrism(Shader& shader, glm::mat4 parentTrans,
                  float posX, float posY, float posZ,
                  float rotX, float rotY, float rotZ,
                  float scX,  float scY,  float scZ,
                  glm::vec3 color);
void drawHalfSphere(Shader& shader, glm::mat4 parentTrans,
                    float posX, float posY, float posZ,
                    float rotX, float rotY, float rotZ,
                    float scX,  float scY,  float scZ,
                    glm::vec3 color,
                    float alpha = 1.0f);

void drawCubeColored(Shader& shader, glm::mat4 parentTrans,
                     float posX, float posY, float posZ,
                     float rotX, float rotY, float rotZ,
                     float scX,  float scY,  float scZ,
                     glm::vec3 color,
                     float alpha     = 1.0f,
                     float shininess = 32.0f,
                     float specStr   = 1.0f);


unsigned int loadTexture(const char* path);

unsigned int getFallbackTexture();


void drawCubeTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f),
    bool useTexture = true,
    float alpha = 1.0f,
    glm::vec2 texOffset = glm::vec2(0.0f),
    glm::vec3 emissive = glm::vec3(0.0f));

void drawCylinderTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f),
    bool useTexture = true,
    float alpha = 1.0f,
    glm::vec2 texOffset = glm::vec2(0.0f));

void drawSphereTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    int  texMode = 1,
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f),
    bool useTexture = true,
    float alpha = 1.0f,
    glm::vec2 texOffset = glm::vec2(0.0f));

void drawHalfSphereTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f),
    float alpha = 1.0f,
    glm::vec3 emissive = glm::vec3(0.0f));

void drawCylinderNoCapsTextured(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX,  float scY,  float scZ,
    unsigned int texID,
    glm::vec3 color = glm::vec3(1.0f),
    float shininess = 32.0f,
    glm::vec2 texScale = glm::vec2(1.0f));

void drawPlane(Shader& shader);
void drawAirportPlanes(Shader& shader);

// Glass panel — material identical to helicopter windshield (drawHalfSphereTextured),
// but rendered as a flat cube. Use glDepthMask(GL_FALSE/TRUE) around the call site.
void drawGlassPanel(Shader& shader, glm::mat4 parentTrans,
    float posX, float posY, float posZ,
    float rotX, float rotY, float rotZ,
    float scX, float scY, float scZ,
    unsigned int texID,
    glm::vec3 glassColor,
    float alpha = 0.35f);

void replayAndClearGlassQueue(Shader& shader);
