#define GLM_ENABLE_EXPERIMENTAL
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "shader.h"
#include "basic_camera.h"
#include "airplane.h"
#include "airport.h"
#include "birds.h"
#include "humans.h"
#include <iostream>
#include <cmath>
#include <vector>
#include "stb_image.h"
using namespace std;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void processInput(GLFWwindow* window);
void drawAxes(Shader shaderProgram, glm::mat4 parentTrans);
void printControls();
static bool rayHitsBox(glm::vec3 ro, glm::vec3 rd, glm::vec3 mn, glm::vec3 mx, float maxDist);

int SCR_WIDTH  = 1280;
int SCR_HEIGHT = 720;
bool isFullscreen   = false;
bool f11WasPressed  = false;
int  winX = 100, winY = 100;   

glm::vec3 V = glm::vec3(0.0f, 1.0f, 0.0f);

BasicCamera basic_camera(8.0f, 0.8f, 0.0f, 22.0f, 2.0f, 0.0f, V);

float deltaTime = 0.0f;
float lastFrame = 0.0f;


float lastMouseX    = SCR_WIDTH  / 2.0f;
float lastMouseY    = SCR_HEIGHT / 2.0f;
bool  firstMouse    = true;
bool  cursorCaptured = true;

bool ambientEnabled   = true;
bool diffuseEnabled   = true;
bool specularEnabled  = true;
bool dirLightEnabled  = true;
bool pointLightEnabled = true;
bool spotLightEnabled  = true;
bool multiViewportMode = true;

float verticalVelocity = 0.0f;
float currentTurbineSpeed = 0.0f;

// ── Sliding terminal doors ────────────────────────────────────────────────────
float frontDoorSlide  = 0.0f;   // 0 = closed, 1 = fully open
float backDoorSlide   = 0.0f;
float frontDoorTarget = 0.0f;
float backDoorTarget  = 0.0f;

// ── Toilet Stall Doors ─────────────────────────────────────────────────────────
float stallDoorAngle[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
float stallDoorTarget[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

// ── Interactive Chairs ─────────────────────────────────────────────────────────
float chairAngle[20] = {0};

// ── Collision AABB ────────────────────────────────────────────────────────────
struct ColAABB { glm::vec3 mn, mx; };
static std::vector<ColAABB> g_colliders;

static bool aabbHit(const ColAABB& b, glm::vec3 p, float r) {
    return p.x > b.mn.x - r && p.x < b.mx.x + r &&
           p.y > b.mn.y - r && p.y < b.mx.y + r &&
           p.z > b.mn.z - r && p.z < b.mx.z + r;
}

static void resolveOne(const ColAABB& b, glm::vec3& newP, const glm::vec3& oldP, float r) {
    if (!aabbHit(b, newP, r)) return;
    glm::vec3 tx(newP.x, oldP.y, oldP.z);
    glm::vec3 tz(oldP.x, oldP.y, newP.z);
    glm::vec3 ty(oldP.x, newP.y, oldP.z);
    glm::vec3 resolved = oldP;
    if (!aabbHit(b, tx, r)) resolved.x = tx.x;
    if (!aabbHit(b, tz, r)) resolved.z = tz.z;
    if (!aabbHit(b, ty, r)) resolved.y = ty.y;
    newP = resolved;
}

static glm::vec3 resolveColliders(glm::vec3 newP, glm::vec3 oldP, float r) {
    for (const auto& b : g_colliders)
        resolveOne(b, newP, oldP, r);

    // ── Dynamic glass panel collision ─────────────────────────────────────────
    // Building constants (must match airport.cpp)
    const float fX = 12.5f, bkX = 40.5f, WT = 0.26f;
    const float yDoor = -0.30f, yH0 = 0.72f, cz = 0.0f;
    const float lW2f = 0.82f;
    const float glassCY = (yDoor + yH0) * 0.5f;
    const float glassHH = (yH0 - yDoor - 0.07f) * 0.5f;  // half-height

    // Front door glass panels (collide only when not fully open)
    if (frontDoorSlide < 0.85f) {
        float gx = (fX - 0.03f) + (fX + WT * 0.5f - (fX - 0.03f)) * frontDoorSlide;
        for (int lf : {-1, 1}) {
            float gz = cz + lf * (lW2f * 0.5f + 0.05f + lW2f * frontDoorSlide);
            ColAABB gb = {{gx - 0.025f, glassCY - glassHH, gz - lW2f * 0.5f},
                          {gx + 0.025f, glassCY + glassHH, gz + lW2f * 0.5f}};
            resolveOne(gb, newP, oldP, r);
        }
    }
    // Back door glass panels
    if (backDoorSlide < 0.85f) {
        float gx = (bkX + 0.03f) + (bkX - WT * 0.5f - (bkX + 0.03f)) * backDoorSlide;
        for (int lf : {-1, 1}) {
            float gz = cz + lf * (lW2f * 0.5f + 0.05f + lW2f * backDoorSlide);
            ColAABB gb = {{gx - 0.025f, glassCY - glassHH, gz - lW2f * 0.5f},
                          {gx + 0.025f, glassCY + glassHH, gz + lW2f * 0.5f}};
            resolveOne(gb, newP, oldP, r);
        }
    }

    return newP;
}


static const float THRUST_ACC = 2.2f;   
static const float V_ROTATE = 3.8f;   
static const float PITCH_RATE = 0.0f;   
static const float MAX_PITCH = 10.0f;  


int  texMode = 2;

bool useGouraud = false;

unsigned int texRunway = 0;
unsigned int texWall = 0;
unsigned int texWall2 = 0;
unsigned int texFloor = 0;
unsigned int texCeil = 0;
unsigned int texMarble = 0;
unsigned int texGrass = 0;
unsigned int texConcrete = 0;
unsigned int texHeli     = 0;
unsigned int texFuselage = 0;
unsigned int texBulbGlass = 0;
unsigned int texPendantCanopy = 0;   
unsigned int texPendantCord = 0;     
unsigned int texPendantSocket = 0;   
unsigned int texSphere = 0;
unsigned int texCone = 0;
unsigned int texSky = 0;
unsigned int texCorrugatedTank = 0;
unsigned int texEarthGlobe     = 0;
unsigned int texRadarDome      = 0;
unsigned int texTrafficCone    = 0;
unsigned int texWcWall         = 0;  
unsigned int texWcFloor        = 0;  
unsigned int texDoor           = 0;  
unsigned int texWcPorcelain    = 0;  
unsigned int texWcSeat         = 0;  
unsigned int texWcChrome       = 0;  
unsigned int texWcSignMen      = 0;  
unsigned int texWcSignWomen    = 0;  
unsigned int texBasin          = 0;  
unsigned int texA          = 0;
unsigned int texDex        = 0;
unsigned int texBirdFeather = 0;
unsigned int texFountainWater = 0;
unsigned int texHumanSkin = 0;
unsigned int texHumanFace = 0;
unsigned int texHumanMouth = 0;
unsigned int texHumanFabric = 0;
unsigned int texHumanHair = 0;
unsigned int texHumanHead = 0;
unsigned int texChairFabric   = 0;
unsigned int texMetalFrame    = 0;
unsigned int texDarkPlastic   = 0;
unsigned int texConveyerBelt  = 0;
unsigned int texBagRest       = 0;
unsigned int texBackpack      = 0;
unsigned int texHeliRadar     = 0;
unsigned int texHeliMFD       = 0;
unsigned int texArcBanner     = 0;

unsigned int texWorkMouse = 0;
unsigned int texWorkKB = 0;
unsigned int texWorkPrinter = 0;
unsigned int texMonitor = 0;
unsigned int texClock = 0;



unsigned int texLeaf = 0;

unsigned int texBark = 0;

Shader* texShader = nullptr;




void drawAxes(Shader shaderProgram, glm::mat4 parentTrans){
    shaderProgram.use();
    shaderProgram.setVec3("color", glm::vec3(1, 0, 0));
    parentTrans = glm::scale(parentTrans, glm::vec3(8.0f, 0.05f, 0.05f));
    drawCube(shaderProgram, parentTrans);
    shaderProgram.setVec3("color", glm::vec3(0, 1, 0));
    parentTrans = glm::scale(parentTrans, glm::vec3(0.05f, 8.0f, 0.05f));
    drawCube(shaderProgram, parentTrans);
    shaderProgram.setVec3("color", glm::vec3(0, 0, 1));
    parentTrans = glm::scale(parentTrans, glm::vec3(0.05f, 0.05f, 8.0f));
    drawCube(shaderProgram, parentTrans);
    shaderProgram.setVec3("color", glm::vec3(1, 1, 1));
    parentTrans = glm::scale(parentTrans, glm::vec3(0.2f, 0.2f, 0.2f));
    drawCube(shaderProgram, parentTrans);
}

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Teligati Biman", NULL, NULL);
    printControls();
    if (window == NULL) {
        cout << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    
    basic_camera.MovementSpeed    = 6.0f;
    basic_camera.MouseSensitivity = 0.10f;
    basic_camera.Zoom             = 55.0f;  

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        cout << "Failed to initialize GLAD\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    Shader ourShader("vertexShader.vs", "fragmentShader.fs");
    Shader skyShader("skyShader.vs", "skyShader.fs");
    Shader constantShader("vertexShader.vs", "fragmentShaderV2.fs");
    Shader texShaderObj("vertexShaderWithTexture.vs", "fragmentShaderWithTexture.fs");
    Shader gouraudShaderObj("gouraudShader.vs", "gouraudShader.fs");  // Gouraud: colour computed per-vertex
    texShader = &texShaderObj;

    createCube();
    createCylinder(0.5f, 1.0f, 64);
    createTriPrism();
    createHalfSphere(0.5f, 64, 32);
  
    createCubeTex();
    createFlatQuad();
    createToiletSeatBSA();
    createToiletLidBSA();
    createToiletBowlBSA();
    createGateArchBSA();
    createGateBannerBSA();
    createCylinderTex(0.5f, 1.0f, 64);
    createSphereTex(0.5f, 64, 32);
    createConeTex(0.5f, 1.0f, 64);

    
    texRunway   = loadTexture("run.jpg");
    texWall     = loadTexture("wall.jpg");       
    texWall2    = loadTexture("wall_2.jpg");     
    texFloor    = loadTexture("floor_tiles.jpg");
    texCeil     = loadTexture("ceil.jpg");       
    texMarble   = loadTexture("floor.jpg");      
    texGrass    = loadTexture("grass.jpg");      
        texConcrete = loadTexture("concrete.jpg");   
        texHeli     = loadTexture("heli.jpg");       
       
        if (texHeli != 0u) {
            glBindTexture(GL_TEXTURE_2D, texHeli);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    texFuselage = loadTexture("metal.jpg");
    texBulbGlass = loadTexture("bulb_glass.png");  
    texPendantCanopy = loadTexture("pendant_canopy.jpg");
    texPendantCord   = loadTexture("pendant_cord.jpg");
    texPendantSocket = loadTexture("pendant_socket.jpg");
    texSphere   = loadTexture("sphere.jpg");
    texCone     = loadTexture("cone.jpg");
    texSky      = loadTexture("sky.jpg");
   
    texCorrugatedTank = loadTexture("corrugated_tank.jpg");  
    texArcBanner      = loadTexture("arc.png");
    texEarthGlobe     = loadTexture("earth_globe.jpg");      
    texRadarDome      = loadTexture("radar_dome.jpg");       
    texTrafficCone    = loadTexture("traffic_cone.jpg");   
    texWcWall      = loadTexture("wc_wall.jpg");
    texWcFloor     = loadTexture("wc_floor.jpg");
    texDoor        = loadTexture("door.jpg");
    texWcPorcelain = loadTexture("wc_porcelain.jpg");
    texBasin       = loadTexture("basin.jpg");
    texWcSeat      = loadTexture("wc_seat.jpg");
    texWcChrome    = loadTexture("wc_chrome.jpg");
    texWcSignMen   = loadTexture("men.jpg");
    texWcSignWomen = loadTexture("women.jpg");
    texA=loadTexture("washroom.jpg");
    texDex = loadTexture("dex.jpg");
    texBirdFeather = loadTexture("bird_body.jpg");
    texFountainWater = loadTexture("fountain_water.png");
    texHumanSkin  = loadTexture("human_skin.png");
    texHumanFace  = loadTexture("human_face.png");
    texHumanMouth = loadTexture("human_mouth.png");
    texHumanFabric = loadTexture("human_fabric.png");
    texHumanHair = loadTexture("human_hair.png");
    texHumanHead = loadTexture("human_head.png");
    texLeaf = loadTexture("leaf_texture.png");
    texBark = loadTexture("bark_texture.png");
    texChairFabric = loadTexture("blue_fabric_texture.jpg");
    texMetalFrame  = loadTexture("metal_frame_texture.jpg");
    texDarkPlastic = loadTexture("dark_plastic_texture.jpg");
    texConveyerBelt = loadTexture("conveyer_belt_texture.jpg");
    texBagRest      = loadTexture("bag_rest_texture.jpg");
    texBackpack     = loadTexture("backpack_texture.jpg");
    texHeliRadar  = loadTexture("radar_screen_tex_1775760618588.png"); // Re-purposed fuselage as radar BG
    texHeliMFD    = loadTexture("pilot_mfd_tex_1775752491939.png");
    texHeliBody   = loadTexture("heli_fuselage_texture_1775760618588.png");
    texHeliRotor  = loadTexture("heli_rotor_texture_1775760632544.png");
    texHeliSkid   = loadTexture("heli_skid_texture_1775760648673.png");
    
    texWorkMouse = loadTexture("workstation_mouse.png");
    texWorkKB = loadTexture("workstation_keyboard.jpg");
    texWorkPrinter = loadTexture("workstation_printer.png");
    texMonitor = loadTexture("monitor.png");
    texClock = loadTexture("clock.jpg");

    // --- HIGH-FIDELITY AIRPLANE TEXTURES ---
    texPlaneBody      = loadTexture("airplane_fuselage.png");
    texPlaneEngineCap = loadTexture("airplane_turbine.png");
    texPlaneExhaust   = loadTexture("airplane_exhaust.png");
    texPlaneFloor     = loadTexture("airplane_floor.png");
    texPlaneCeil      = loadTexture("airplane_ceiling.png");




    for (unsigned int tid : {texWcSignMen, texWcSignWomen}) {

        if (tid != 0u) {
            glBindTexture(GL_TEXTURE_2D, tid);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    
    if (texSky != 0u) {
        glBindTexture(GL_TEXTURE_2D, texSky);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
    }


    initFlags(40.5f, -0.5f, 0.0f);
    initBirds();
    // initHumans();

    // ── Build collision boxes for terminal building walls ─────────────────────
    {
        const float fX = 12.5f, bkX = 40.5f, WT = 0.26f;
        const float yB = -0.6f, yT = 5.5f;       // vertical extents (slightly padded)
        const float dH = 0.90f;                    // doorHalf in Z
        const float yDoor = -0.30f, yH0 = 0.72f;  // door opening vertical range
        const float cz = 0.0f, hW = 15.2f;        // half wall width (slightly padded)
        const float r  = 0.05f;                    // thin padding around wall
        // Front wall – left of door opening
        g_colliders.push_back({{fX-r, yB, cz-hW}, {fX+WT+r, yT, cz-dH}});
        // Front wall – right of door opening
        g_colliders.push_back({{fX-r, yB, cz+dH}, {fX+WT+r, yT, cz+hW}});
        // Front wall – above door opening
        g_colliders.push_back({{fX-r, yH0, cz-dH}, {fX+WT+r, yT, cz+dH}});
        // Back wall – left of door opening
        g_colliders.push_back({{bkX-WT-r, yB, cz-hW}, {bkX+r, yT, cz-dH}});
        // Back wall – right of door opening
        g_colliders.push_back({{bkX-WT-r, yB, cz+dH}, {bkX+r, yT, cz+hW}});
        // Back wall – above door opening
        g_colliders.push_back({{bkX-WT-r, yH0, cz-dH}, {bkX+r, yT, cz+dH}});
        // Side wall – left (negative Z)
        g_colliders.push_back({{fX-r, yB, cz-hW}, {bkX+r, yT, cz-hW+WT+r}});
        // Side wall – right (positive Z)
        g_colliders.push_back({{fX-r, yB, cz+hW-WT-r}, {bkX+r, yT, cz+hW}});
        // Ground slab (can't go through floor)
        g_colliders.push_back({{-100.0f, yB, -100.0f}, {200.0f, -0.45f, 100.0f}});
    }

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        if (deltaTime > 0.05f) deltaTime = 0.05f;

        processInput(window);
        // updateHumans(deltaTime, basic_camera.eye);

        // ── Animate sliding doors ─────────────────────────────────────────────
        {
            const float spd = 2.5f;
            float dt = glm::clamp(spd * deltaTime, 0.0f, 1.0f);
            frontDoorSlide += (frontDoorTarget - frontDoorSlide) * dt;
            backDoorSlide  += (backDoorTarget  - backDoorSlide)  * dt;
        }

        //turbine
        //if (fanOn || engineAutoOn) {
        //    float rpm = fanOn ? 250.0f : (200.0f + planeSpeed * 25.0f);
        //    turbineRot += rpm * deltaTime;
        //    if (turbineRot >= 360.0f) turbineRot -= 360.0f;
        //}


        float targetTurbineSpeed = 0.0f;

        if (fanOn || takeoffMode) {
            targetTurbineSpeed = 450.0f; 
        }
        else if (landingMode) {
            targetTurbineSpeed = 80.0f;  
        }
        else {
            targetTurbineSpeed = 0.0f;  
        }

  
        float spoolUpRate = 35.0f;  
        float spoolDownRate = 12.0f;  

        if (currentTurbineSpeed < targetTurbineSpeed) {
            currentTurbineSpeed += spoolUpRate * deltaTime;
            if (currentTurbineSpeed > targetTurbineSpeed) currentTurbineSpeed = targetTurbineSpeed;
        }
        else if (currentTurbineSpeed > targetTurbineSpeed) {
            currentTurbineSpeed -= spoolDownRate * deltaTime;
            if (currentTurbineSpeed < targetTurbineSpeed) currentTurbineSpeed = targetTurbineSpeed;
        }

        turbineRot += currentTurbineSpeed * deltaTime;
        if (turbineRot >= 360.0f) turbineRot -= 360.0f;

        //static const float THRUST_ACC  = 2.5f;   
        static const float DRAG_K      = 0.04f;   
        static const float LIFT_K      = 0.035f;  
        static const float WEIGHT_NORM = 1.0f;    
        //static const float V_ROTATE    = 3.5f;    
        //static const float PITCH_RATE  = 0.0f;  
        //static const float MAX_PITCH   = 12.0f;   
        static const float BRAKE_ACC   = 0.5f;    
        static const float SINK_RATE   = 2.0f;   

        float rad  = glm::radians(planeYaw);
        float dirX = sinf(rad);
        float dirZ = cosf(rad);

        if (takeoffMode) {
            engineAutoOn = true;

            float drag = DRAG_K * planeSpeed * planeSpeed;
            planeSpeed += (THRUST_ACC - drag) * deltaTime;
            if (planeSpeed < 0.0f) planeSpeed = 0.0f;


            planeX += dirX * planeSpeed * deltaTime;
            planeZ += dirZ * planeSpeed * deltaTime;


            if (planeSpeed >= V_ROTATE)
                planePitchExtra += PITCH_RATE * deltaTime;
            planePitchExtra = glm::clamp(planePitchExtra, 0.0f, MAX_PITCH);


            float lift = LIFT_K * planeSpeed * planeSpeed;
            if (!planeAirborne && lift >= WEIGHT_NORM)
                planeAirborne = true;

            if (planeAirborne) {
                float climbRate = (lift - WEIGHT_NORM) * 1.2f;
                climbRate = glm::clamp(climbRate, 0.0f, 4.0f);
                planeY += climbRate * deltaTime;
                if (planeY > 20.0f) planeY = 20.0f;
            }
        }


        if (landingMode) {

            engineAutoOn = true;


            float drag = 0.025f * planeSpeed * planeSpeed;
            float friction = planeAirborne ? 0.15f : 0.7f; 


            planeSpeed -= (drag + friction) * deltaTime;
            if (planeSpeed < 0) planeSpeed = 0;


            planeX += dirX * planeSpeed * deltaTime;
            planeZ += dirZ * planeSpeed * deltaTime;

 
            float lift = 0.038f * planeSpeed * planeSpeed;
            float weight = 1.0f;

   
            float verticalAccel = (lift - weight) * 1.5f;
            verticalVelocity += verticalAccel * deltaTime;

     
            if (verticalVelocity < -1.8f) verticalVelocity = -1.8f;

            planeY += verticalVelocity * deltaTime;

 
            if (planeY <= 0.0f) {
                planeY = 0.0f;
                verticalVelocity = 0.0f;

                if (planeAirborne) {
                    planeAirborne = false; 
                }

 
                planePitchExtra -= 4.0f * deltaTime;
                if (planePitchExtra < 0) planePitchExtra = 0;
            }


            if (!planeAirborne && planeSpeed < 0.1f) {
                landingMode = false;
                engineAutoOn = false;
            }
        }
 
        if (!takeoffMode && !landingMode) {
            float moveSpeed = 3.0f;
            if (glfwGetKey(window, GLFW_KEY_UP)   == GLFW_PRESS)
                { planeX += dirX * moveSpeed * deltaTime; planeZ += dirZ * moveSpeed * deltaTime; }
            if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS)
                { planeX -= dirX * moveSpeed * deltaTime; planeZ -= dirZ * moveSpeed * deltaTime; }
        }


        float turnSpeed = 60.0f;
        if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) planeYaw += turnSpeed * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) planeYaw -= turnSpeed * deltaTime;


        windTimer += deltaTime;


        updateWindsock(deltaTime);

        updateFlags(deltaTime);

        updateLift(deltaTime);


        if (planeAirborne && gearAngle < 80.0f) {
            gearAngle += 120.0f * deltaTime;
            if (gearAngle > 80.0f) gearAngle = 80.0f;
        }
        if (landingMode && gearAngle > 0.0f) {
            gearAngle -= 120.0f * deltaTime;
            if (gearAngle < 0.0f) gearAngle = 0.0f;
        }

        if (doorOpen  && doorAngle   < 90.0f) doorAngle   += 120.0f * deltaTime;
        if (!doorOpen && doorAngle   > 0.0f)  doorAngle   -= 120.0f * deltaTime;
        doorAngle = glm::clamp(doorAngle, 0.0f, 90.0f);

        // Helicopter door animation
        if (heliDoorAngle < heliDoorTarget) heliDoorAngle += 2.0f * deltaTime;
        if (heliDoorAngle > heliDoorTarget) heliDoorAngle -= 2.0f * deltaTime;
        heliDoorAngle = glm::clamp(heliDoorAngle, 0.0f, 1.0f);

        // --- HELICOPTER ROTOR & FLIGHT DYNAMICS ---
        // Power logic: If any flight key is pressed, target full RPM
        float targetRotorPower = 0.0f;
        if (glfwGetKey(window, GLFW_KEY_KP_9) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_3) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_8) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_2) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_4) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_6) == GLFW_PRESS) 
        {
            targetRotorPower = 1.0f;
        }

        // Linear interpolation (ramp) for rotor speed - Manual calculation per request
        float rampUpRate   = 0.35f;  // Takes ~3 seconds to max
        float rampDownRate = 0.18f;  // Takes ~5.5 seconds to stop
        if (targetRotorPower > heliRotorSpeed) {
            heliRotorSpeed += rampUpRate * deltaTime;
            if (heliRotorSpeed > targetRotorPower) heliRotorSpeed = targetRotorPower;
        } else if (targetRotorPower < heliRotorSpeed) {
            heliRotorSpeed -= rampDownRate * deltaTime;
            if (heliRotorSpeed < targetRotorPower) heliRotorSpeed = targetRotorPower;
        }

        // Continuous angular accumulation for animation
        heliTurbineRot += (heliRotorSpeed * 650.0f) * deltaTime; 

        // Helicopter flight controls 
        float hSpeedV = 3.8f;   // Realistic vertical speed
        float hSpeedH = 10.0f;  
        float heliTurnSpeed = 55.0f;

        float targetPitch = 0.0f;
        float targetRoll  = 0.0f;

        // Vertical Movement (Only allow takeoff if rotor speed > 85%)
        if (glfwGetKey(window, GLFW_KEY_KP_9) == GLFW_PRESS) {
            if (heliRotorSpeed > 0.85f) {
                heliY += hSpeedV * deltaTime;
                targetPitch += 12.0f; // Tilt forward a bit while ascending as requested
            }
        }
        if (glfwGetKey(window, GLFW_KEY_KP_3) == GLFW_PRESS) {
            heliY -= hSpeedV * deltaTime;
            targetPitch -= 5.0f; 
        }

        const float HELI_FLOOR = 4.92f;
        if (heliY < HELI_FLOOR) heliY = HELI_FLOOR;

        // Rotation
        if (glfwGetKey(window, GLFW_KEY_KP_4) == GLFW_PRESS) {
            heliYaw += heliTurnSpeed * deltaTime;
            targetRoll -= 5.0f;
        }
        if (glfwGetKey(window, GLFW_KEY_KP_6) == GLFW_PRESS) {
            heliYaw -= heliTurnSpeed * deltaTime;
            targetRoll += 5.0f;
        }

        float radYaw = glm::radians(heliYaw);
        float hDirX = cosf(radYaw);
        float hDirZ = -sinf(radYaw);

        // Horizontal Movement
        if (glfwGetKey(window, GLFW_KEY_KP_8) == GLFW_PRESS) {
            heliX += hDirX * hSpeedH * deltaTime;
            heliZ += hDirZ * hSpeedH * deltaTime;
            targetPitch += 15.0f; 
        } else if (glfwGetKey(window, GLFW_KEY_KP_2) == GLFW_PRESS) {
            heliX -= hDirX * hSpeedH * deltaTime;
            heliZ -= hDirZ * hSpeedH * deltaTime;
            targetPitch -= 12.0f; 
        }

        // Realistic hover wobble
        float fHover = (float)glfwGetTime();
        targetPitch += (1.2f * sinf(fHover * 0.85f)) * heliRotorSpeed;
        targetRoll  += (0.8f * cosf(fHover * 1.15f)) * heliRotorSpeed;

        // Smoothly interpolate to targets
        heliPitch = glm::mix(heliPitch, targetPitch, 2.5f * deltaTime);
        heliRoll  = glm::mix(heliRoll,  targetRoll,  2.5f * deltaTime);

        glfwGetFramebufferSize(window, &SCR_WIDTH, &SCR_HEIGHT);
        int halfW = SCR_WIDTH / 2;
        int halfH = SCR_HEIGHT / 2;


        const glm::vec3 aptCenter(26.5f, 2.0f, 0.0f);

        auto makePerspective = [&]() -> glm::mat4 {
            float n = 0.1f, f = 300.0f;
            float aspect = (float)halfW / (float)halfH;
            float fovy = glm::radians(60.0f);
            float tt = n * tanf(fovy * 0.5f);
            float b = -tt, r = tt * aspect, l = -r;
            glm::mat4 P(0.0f);
            P[0][0] = (2.0f*n)/(r-l); P[2][0] = (r+l)/(r-l);
            P[1][1] = (2.0f*n)/(tt-b); P[2][1] = (tt+b)/(tt-b);
            P[2][2] = -(f+n)/(f-n); P[2][3] = -1.0f;
            P[3][2] = -(2.0f*f*n)/(f-n);
            return P;
        };

        auto applyLighting = [&](Shader& s, glm::mat4 proj, glm::mat4 v, glm::vec3 eye, bool isFlashlight) {
            s.use();
            s.setMat4("projection", proj);
            s.setMat4("view", v);
            s.setVec3("viewPos", eye);
            s.setBool("ambientOn",     ambientEnabled);
            s.setBool("diffuseOn",     diffuseEnabled);
            s.setBool("specularOn",    specularEnabled);
            s.setBool("directLightOn", dirLightEnabled);
            s.setBool("pointLightOn",  pointLightEnabled);
            s.setBool("spotLightOn",   isFlashlight);
            s.setVec3("material.ambient",  glm::vec3(0.3f));
            s.setVec3("material.diffuse",  glm::vec3(0.8f));
            s.setVec3("material.specular", glm::vec3(1.0f));
            s.setFloat("material.shininess", 32.0f);
            s.setVec3("material.emissive",  glm::vec3(0.0f));
            s.setVec3("dirLight.direction", glm::normalize(glm::vec3(-0.6f,-1.0f,-0.4f)));
            s.setVec3("dirLight.ambient",  glm::vec3(0.5f));
            s.setVec3("dirLight.diffuse",  glm::vec3(0.9f));
            s.setVec3("dirLight.specular", glm::vec3(1.0f));
            glm::vec3 pts[NR_SCENE_POINT_LIGHTS];
            airportFillTerminalInteriorPointLightPositions(pts);
            pts[20] = {8.0f, 13.3f, -22.0f};
            pts[21] = {14.0f, 3.5f, 0.0f};
            pts[22] = {14.0f, 3.5f, -9.0f};
            pts[23] = {14.0f, 3.5f, 9.0f};
            pts[24] = {24.0f, 3.5f, 0.0f};
            // Airplane Interior Lights
            pts[25] = {planeX + 2.5f, groundY+planeY+0.6f, planeZ}; // Cockpit
            pts[26] = {planeX - 1.0f, groundY+planeY+0.6f, planeZ}; // Cabin
            // Parking lot lamp posts (3 posts × 2 sides)  parkX=29, lamps at lpX = parkX-4+lp*4
            { float parkX = 29.0f, lampY = -0.5f + 4.57f;  // GND=-0.5f
              pts[27] = {parkX - 4.0f, lampY,  10.0f}; // 10.5 - 0.5
              pts[28] = {parkX - 4.0f, lampY, -10.0f}; // -10.5 + 0.5
              pts[29] = {parkX,        lampY,  10.0f};
              pts[30] = {parkX,        lampY, -10.0f};
              pts[31] = {parkX + 4.0f, lampY,  10.0f};
              pts[32] = {parkX + 4.0f, lampY, -10.0f}; }
            // Runway edge lamps — 8 posts evenly along z at x=±8, y=4.57
            { float rLampY = -0.5f + 4.57f;  // GND=-0.5f
              pts[33] = { 7.5f, rLampY, -35.0f}; // 8.0 - 0.5
              pts[34] = { 7.5f, rLampY, -15.0f};
              pts[35] = { 7.5f, rLampY,   5.0f};
              pts[36] = { 7.5f, rLampY,  25.0f};
              pts[37] = {-7.5f, rLampY, -35.0f}; // -8.0 + 0.5
              pts[38] = {-7.5f, rLampY, -15.0f};
              pts[39] = {-7.5f, rLampY,   5.0f};
              pts[40] = {-7.5f, rLampY,  25.0f}; }
            for (int i = 0; i < NR_SCENE_POINT_LIGHTS; i++) {
                string b = "pointLights[" + to_string(i) + "]";
                s.setVec3(b+".position",  pts[i]);
                s.setFloat(b+".constant",  1.0f);
                s.setFloat(b+".linear",    0.12f);
                s.setFloat(b+".quadratic", 0.06f);
                bool inTerminal = (i < NR_TERMINAL_INTERIOR_POINT_LIGHTS);
                bool isHeliLight = (i == 26);
                s.setVec2("texScale", glm::vec2(1.0f));
                s.setVec3(b+".diffuse",   isHeliLight ? glm::vec3(0.85f) : (inTerminal ? glm::vec3(0.38f) : glm::vec3(0.65f)));
                s.setVec3(b+".specular",  isHeliLight ? glm::vec3(0.40f) : (inTerminal ? glm::vec3(0.35f) : glm::vec3(0.75f)));
            }
            if (isFlashlight) {
                s.setVec3("spotLight.position", basic_camera.eye);
                s.setVec3("spotLight.direction", basic_camera.Front);
                s.setFloat("spotLight.cutOff", glm::cos(glm::radians(12.5f)));
                s.setFloat("spotLight.constant", 1.0f);
                s.setFloat("spotLight.linear", 0.09f);
                s.setFloat("spotLight.quadratic", 0.032f);
                s.setVec3("spotLight.ambient", glm::vec3(0.0f));
                s.setVec3("spotLight.diffuse", glm::vec3(1.0f));
                s.setVec3("spotLight.specular", glm::vec3(0.0f));
            }
        };

        Shader& activeShader = useGouraud ? gouraudShaderObj
                                          : (texMode > 0 ? texShaderObj : ourShader);

        // Birds always use the textured Phong shader when a feather map exists (ourShader has no sampler;
        // Gouraud path also skipped so lighting + texture match the rest of textured objects).
        auto drawBirdsPass = [&](glm::mat4 const& proj, glm::mat4 const& v, glm::vec3 const& eye, bool enableSpot) {
            if (texBirdFeather != 0u) {
                applyLighting(texShaderObj, proj, v, eye, enableSpot);
                texShaderObj.setBool("useObjectColor", false);
                texShaderObj.setFloat("alpha", 1.0f);
                drawBirds(texShaderObj, proj, v, aptCenter, texBirdFeather);
            } else {
                drawBirds(activeShader, proj, v, aptCenter, 0u);
            }
        };

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);


        if (!multiViewportMode) {
            glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);

            glm::mat4 view = basic_camera.createViewMatrix();

            float n      = 0.1f;
            float f      = 100.0f;
            float aspect = (SCR_HEIGHT > 0) ? (float)SCR_WIDTH / (float)SCR_HEIGHT : 16.0f/9.0f;
            float fovy   = glm::radians(basic_camera.Zoom);
            float tt     = n * tan(fovy / 2.0f);
            float b      = -tt;
            float r      = tt * aspect;
            float l      = -r;

            glm::mat4 persP(0.0f);
            persP[0][0] = (2.0f * n) / (r - l);
            persP[1][1] = (2.0f * n) / (tt - b);
            persP[2][0] = (r + l)    / (r - l);
            persP[2][1] = (tt + b)   / (tt - b);
            persP[2][2] = -(f + n)   / (f - n);
            persP[2][3] = -1.0f;
            persP[3][2] = -(2.0f * f * n) / (f - n);

            //sky dome 
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_FALSE);
            skyShader.use();
            skyShader.setMat4("projection", persP);
            skyShader.setMat4("view", view);
            skyShader.setFloat("time", windTimer);
            skyShader.setVec3("windDir", globalWindDir);
            skyShader.setFloat("windSpeed", globalWindSpeed);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texSky);
            skyShader.setInt("skyTex", 0);
            glBindVertexArray(sphereTexVAO);
            glDrawElements(GL_TRIANGLES, sphereTexIndexCount, GL_UNSIGNED_INT, 0);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);

            if (texMode > 0) {
                    applyLighting(activeShader, persP, view, basic_camera.eye, spotLightEnabled);
                    activeShader.setInt("texMode", texMode);
                    activeShader.setVec2("texScale", glm::vec2(1.0f));
                    activeShader.setBool("useObjectColor", false);
                    activeShader.setFloat("alpha", 1.0f);
                } else {
                    applyLighting(activeShader, persP, view, basic_camera.eye, spotLightEnabled);
                }


                drawCubeTextured(activeShader, glm::mat4(1.0f),
                                 0.0f, -0.6f, 0.0f, 0, 0, 0,
                                 400.0f, 0.2f, 400.0f,
                                 texGrass, glm::vec3(0.25f, 0.65f, 0.20f), 2, 4.0f,
                                 glm::vec2(80.0f, 80.0f));


                drawAirport(activeShader, stallDoorAngle, chairAngle);
                drawPlane(activeShader);
                drawAirportGlass(activeShader);  // deferred glass: composites over planes
                drawWindsock(activeShader);
                drawFlags(activeShader);
                drawBirdsPass(persP, view, basic_camera.eye, spotLightEnabled);
            } else {
                glm::mat4 fixedProj = makePerspective();


                auto drawPanel = [&](glm::mat4 proj, glm::mat4 v, glm::vec3 eye) {
                    //sky dome
                    glDepthFunc(GL_LEQUAL);
                    glDepthMask(GL_FALSE);
                    skyShader.use();
                    skyShader.setMat4("projection", proj);
                    skyShader.setMat4("view", v);
                    skyShader.setFloat("time", windTimer);
                    skyShader.setVec3("windDir", globalWindDir);
                    skyShader.setFloat("windSpeed", globalWindSpeed);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, texSky);
                    skyShader.setInt("skyTex", 0);
                    glBindVertexArray(sphereTexVAO);
                    glDrawElements(GL_TRIANGLES, sphereTexIndexCount, GL_UNSIGNED_INT, 0);
                    glDepthMask(GL_TRUE);
                    glDepthFunc(GL_LESS);


                    if (texMode > 0) {
                        activeShader.setVec2("texScale", glm::vec2(1.0f));
                        activeShader.setInt("texMode", texMode);
                    }
                    applyLighting(activeShader, proj, v, eye, false);

                    drawCubeTextured(activeShader, glm::mat4(1.0f),
                                     0.0f, -0.6f, 0.0f, 0, 0, 0,
                                     400.0f, 0.2f, 400.0f,
                                     texGrass, glm::vec3(0.25f, 0.65f, 0.20f), 2, 4.0f,
                                     glm::vec2(80.0f, 80.0f));

                    drawAirport(activeShader, stallDoorAngle, chairAngle);
                    drawPlane(activeShader);
                    drawAirportGlass(activeShader);  // deferred glass pass
                    drawWindsock(activeShader);
                    drawFlags(activeShader);
                    drawBirdsPass(proj, v, eye, false);
                };


            glViewport(0, halfH, halfW, halfH);
            glm::vec3 isoEye(55.0f, 35.0f, 35.0f);
            glm::mat4 isoView = glm::lookAt(isoEye, aptCenter, glm::vec3(0,1,0));
            drawPanel(fixedProj, isoView, isoEye);


            glViewport(halfW, halfH, halfW, halfH);
            glm::vec3 topEye(26.5f, 60.0f, 0.001f);
            glm::mat4 topView = glm::lookAt(topEye, aptCenter, glm::vec3(0,0,-1));
            drawPanel(fixedProj, topView, topEye);


            glViewport(0, 0, halfW, halfH);
            glm::vec3 frontEye(-8.0f, 8.0f, 0.0f);
            glm::mat4 frontView = glm::lookAt(frontEye, glm::vec3(18.0f, 3.0f, 0.0f), glm::vec3(0,1,0));
            drawPanel(fixedProj, frontView, frontEye);

            glViewport(halfW, 0, halfW, halfH);

            glm::vec3 savedEye    = basic_camera.eye;
            glm::vec3 savedLookAt = basic_camera.lookAt;
            float savedYaw   = basic_camera.Yaw;
            float savedPitch = basic_camera.Pitch;
            float savedRoll  = basic_camera.Roll;

            float bodyLen = 8.0f;
            float zFront  = bodyLen * 0.5f;

            glm::vec3 localEye(0.0f, 0.8f, zFront * 0.5f);
            glm::vec3 localLookAt(0.0f, 0.7f, zFront + 2.0f);

            float radi   = glm::radians(planeYaw);
            float cosYaw = cos(radi);
            float sinYaw = sin(radi);

            glm::vec3 rotatedEye(
                localEye.x * cosYaw - localEye.z * sinYaw,
                localEye.y,
                localEye.x * sinYaw + localEye.z * cosYaw);
            glm::vec3 rotatedLook(
                localLookAt.x * cosYaw - localLookAt.z * sinYaw,
                localLookAt.y,
                localLookAt.x * sinYaw + localLookAt.z * cosYaw);

            basic_camera.eye = glm::vec3(planeX + rotatedEye.x,
                                          groundY + 0.7f,
                                          planeZ + 1.5f);
            basic_camera.lookAt = glm::vec3(planeX + rotatedLook.x,
                                             groundY + planeY + 0.6f + rotatedLook.y,
                                             planeZ + rotatedLook.z);

            float targetPitch = -5.0f + planePitchExtra;
            float targetYaw   = -90.0f + planeYaw;
            basic_camera.AddPitch(targetPitch - basic_camera.Pitch);
            basic_camera.AddYaw(targetYaw - basic_camera.Yaw);
            basic_camera.Roll = 0.0f;

            glm::mat4 insideView = basic_camera.createViewMatrix();
            drawPanel(fixedProj, insideView, basic_camera.eye);

            basic_camera.eye    = savedEye;
            basic_camera.lookAt = savedLookAt;
            basic_camera.Yaw    = savedYaw;
            basic_camera.Pitch  = savedPitch;
            basic_camera.Roll   = savedRoll;
        }

        // Draw crosshair if toggled
        if (showCrosshair) {
            glDisable(GL_DEPTH_TEST);
            ourShader.use();
            glm::mat4 orthoP = glm::ortho(0.0f, (float)SCR_WIDTH, 0.0f, (float)SCR_HEIGHT);
            ourShader.setMat4("projection", orthoP);
            ourShader.setMat4("view",       glm::mat4(1.0f));
            ourShader.setBool("ambientOn",     false);
            ourShader.setBool("diffuseOn",     false);
            ourShader.setBool("specularOn",    false);
            ourShader.setBool("directLightOn", false);
            ourShader.setBool("pointLightOn",  false);
            ourShader.setBool("spotLightOn",   false);
            ourShader.setInt ("texMode",       0);
            ourShader.setFloat("alpha",        1.0f);
            
            float cx  = SCR_WIDTH  * 0.5f;
            float cy  = SCR_HEIGHT * 0.5f;
            float th  = 2.0f;
            float len = 20.0f;
            glm::vec3 crossCol = glm::vec3(0.0f, 1.0f, 0.15f); // Bright green
            
            glm::mat4 M = glm::mat4(1.0f);
            // Horizontal bar
            drawCubeColored(ourShader, M, cx, cy, 0.0f, 0,0,0, len, th, 1.0f, crossCol);
            // Vertical bar
            drawCubeColored(ourShader, M, cx, cy, 0.0f, 0,0,0, th, len, 1.0f, crossCol);
            glEnable(GL_DEPTH_TEST);
        }


        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}

void processInput(GLFWwindow* window){
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);


    bool f11Now = (glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS);
    if (f11Now && !f11WasPressed) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        if (!isFullscreen) {
            glfwGetWindowPos(window, &winX, &winY);  
            glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
        } else {
            glfwSetWindowMonitor(window, nullptr, winX, winY, 1280, 720, 0);
        }
        isFullscreen = !isFullscreen;
    }
    f11WasPressed = f11Now;
    {
        const float CAM_R = 0.30f;
        glm::vec3 oldEye = basic_camera.eye;
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) basic_camera.MoveForward(deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) basic_camera.MoveBackward(deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) basic_camera.MoveLeft(deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) basic_camera.MoveRight(deltaTime);
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) basic_camera.MoveUp(deltaTime);
        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) basic_camera.MoveDown(deltaTime);
        basic_camera.eye = resolveColliders(basic_camera.eye, oldEye, CAM_R);
    }
    float rot = basic_camera.RotationSpeed * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS) basic_camera.AddPitch(rot);
    if (glfwGetKey(window, GLFW_KEY_Y) == GLFW_PRESS) basic_camera.AddYaw(rot);
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS) basic_camera.AddRoll(rot);
    if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS) basic_camera.OrbitAroundLookAt(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_B) == GLFW_PRESS){

        basic_camera.eye    = glm::vec3(8.0f, 0.8f, 0.0f);
        basic_camera.lookAt = glm::vec3(22.0f, 2.0f, 0.0f);
        basic_camera.Yaw    = -10.0f;
        basic_camera.Pitch  = -5.0f;
        basic_camera.Roll   = 0.0f;
        basic_camera.update();
        firstMouse = true;
    }

    static bool gPrev = false, lPrev = false, tPrev = false, nPrev = false;
    bool gNow = glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS;
    bool lNow = glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS;
    bool tNow = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
    bool nNow = glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS;
    if (gNow && !gPrev) {
        fanOn = !fanOn;
        // toggleHumansStandUp();
    }
    if (lNow && !lPrev) lightsOn = !lightsOn;
    if (tNow && !tPrev){ takeoffMode = true;  landingMode = false; }
    if (nNow && !nPrev){ landingMode = true;  takeoffMode = false; }
    gPrev = gNow; lPrev = lNow; tPrev = tNow; nPrev = nNow;

    static bool oPrev = false, pPrev = false;
    bool oNow = glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS;
    bool pNow = glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;
    if (oNow && !oPrev) doorOpen   = !doorOpen;
    if (pNow && !pPrev) windowOpen = !windowOpen;
    oPrev = oNow; pPrev = pNow;

    static bool key0Prev = false;
    bool key0Now = glfwGetKey(window, GLFW_KEY_0) == GLFW_PRESS;
    if (key0Now && !key0Prev) {
        float bLen   = 8.0f;
        float zFr    = bLen * 0.5f;
        glm::vec3 localEye    = glm::vec3(0.0f, 0.8f, zFr * 0.5f);
        glm::vec3 localLookAt = glm::vec3(0.0f, 0.7f, zFr + 2.0f);
        float rad    = glm::radians(planeYaw);
        float cosYaw = cos(rad), sinYaw = sin(rad);
        glm::vec3 rotatedEye, rotatedLookAt;
        rotatedEye.x    = localEye.x * cosYaw    - localEye.z * sinYaw;
        rotatedEye.y    = localEye.y;
        rotatedEye.z    = localEye.x * sinYaw    + localEye.z * cosYaw;
        rotatedLookAt.x = localLookAt.x * cosYaw - localLookAt.z * sinYaw;
        rotatedLookAt.y = localLookAt.y;
        rotatedLookAt.z = localLookAt.x * sinYaw + localLookAt.z * cosYaw;
        basic_camera.eye    = glm::vec3(planeX + rotatedEye.x,    groundY + 0.7f, planeZ + 1.5f);
        basic_camera.lookAt = glm::vec3(planeX + rotatedLookAt.x, groundY + planeY + 0.6f + rotatedLookAt.y, planeZ + rotatedLookAt.z);
        float targetPitch = -5.0f  + planePitchExtra;
        float targetYaw   = -90.0f + planeYaw;
        basic_camera.AddPitch(targetPitch - basic_camera.Pitch);
        basic_camera.AddYaw(targetYaw - basic_camera.Yaw);
        basic_camera.Roll = 0.0f;
    }
    key0Prev = key0Now;

    static bool key1Prev = false, key2Prev = false, key3Prev = false;
    bool key1Now = glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS;
    bool key2Now = glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS;
    bool key3Now = glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS;
    if (key1Now && !key1Prev) dirLightEnabled   = !dirLightEnabled;
    if (key2Now && !key2Prev) pointLightEnabled = !pointLightEnabled;
    if (key3Now && !key3Prev) spotLightEnabled  = !spotLightEnabled;
    key1Prev = key1Now; key2Prev = key2Now; key3Prev = key3Now;

    static bool k5Prev = false, k6Prev = false, k7Prev = false;
    bool k5Now = glfwGetKey(window, GLFW_KEY_5) == GLFW_PRESS;
    bool k6Now = glfwGetKey(window, GLFW_KEY_6) == GLFW_PRESS;
    bool k7Now = glfwGetKey(window, GLFW_KEY_7) == GLFW_PRESS;
    if (k5Now && !k5Prev) ambientEnabled  = !ambientEnabled;
    if (k6Now && !k6Prev) diffuseEnabled  = !diffuseEnabled;
    if (k7Now && !k7Prev) specularEnabled = !specularEnabled;
    k5Prev = k5Now; k6Prev = k6Now; k7Prev = k7Now;

    static bool mPrev = false;
    bool mNow = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS;
    if (mNow && !mPrev){
        multiViewportMode = !multiViewportMode;
        if (!multiViewportMode) {
            basic_camera = BasicCamera(8.0f, 0.8f, 0.0f, 22.0f, 2.0f, 0.0f,
                                       glm::vec3(0.0f, 1.0f, 0.0f));
            basic_camera.MovementSpeed    = 6.0f;
            basic_camera.MouseSensitivity = 0.10f;
            basic_camera.Zoom             = 55.0f;
            firstMouse = true;
        }
    }
    mPrev = mNow;


    static bool cPrev = false;
    bool cNow = glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS;
    if (cNow && !cPrev) {
        cursorCaptured = !cursorCaptured;
        glfwSetInputMode(window, GLFW_CURSOR,
                         cursorCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        firstMouse = true;
    }
    cPrev = cNow;


    bool ctrlHeld  = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    bool shiftHeld = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT)   == GLFW_PRESS;
    static float windPrintTimer = 0.0f;
    if (ctrlHeld || shiftHeld) {
        float prev = globalWindSpeed;
        if (ctrlHeld)  globalWindSpeed += 5.0f * deltaTime;
        if (shiftHeld) globalWindSpeed -= 5.0f * deltaTime;
        globalWindSpeed = glm::clamp(globalWindSpeed, 0.0f, 20.0f);
        windPrintTimer += deltaTime;
        if (windPrintTimer > 0.15f) {  
            cout << "Wind speed: " << globalWindSpeed << " m/s\n";
            windPrintTimer = 0.0f;
        }
    } else {
        windPrintTimer = 0.0f;
    }

    // ── Stall Door Animation ──────────────────────────────────────────────────
    for (int i = 0; i < 6; i++) {
        if (stallDoorAngle[i] < stallDoorTarget[i]) {
            stallDoorAngle[i] += 180.0f * deltaTime; // Speed
            if (stallDoorAngle[i] > stallDoorTarget[i]) stallDoorAngle[i] = stallDoorTarget[i];
        } else if (stallDoorAngle[i] > stallDoorTarget[i]) {
            stallDoorAngle[i] -= 180.0f * deltaTime;
            if (stallDoorAngle[i] < stallDoorTarget[i]) stallDoorAngle[i] = stallDoorTarget[i];
        }
    }

    // ── Interactive Chairs (TAB HOLD) ─────────────────────────────────────────
    if (glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS) {
        glm::vec3 ro = basic_camera.eye;
        glm::vec3 rd = glm::normalize(basic_camera.Front);

        // Raycasting against chairs 0-7 (Zone 2 workstations)
        for (int i = 0; i < 8; ++i) {
            float chX = 27.92f;
            float chZ = -10.75f + (float)i * 2.5f;
            float chY = -0.42f; // intFloor
            if (rayHitsBox(ro, rd, glm::vec3(chX - 0.4f, chY, chZ - 0.4f), glm::vec3(chX + 0.4f, chY + 1.2f, chZ + 0.4f), 5.0f)) {
                chairAngle[i] += 180.0f * deltaTime;
            }
        }
        
        // Raycasting against chairs 8-19 (Control Tower)
        float tx = 8.0f;
        float tz = -22.0f;
        float cHW = 3.47f;
        float deskD = 0.52f;
        float cabFloorTop = 12.42f; // GND(-0.5) + 12.0 + 0.70 + 0.22
        int idx = 8;
        for (int m = -1; m <= 1; ++m) {
            float mo = (float)m * 1.60f;
            glm::vec3 pos[4] = {
                glm::vec3(tx + cHW - deskD - 0.72f, cabFloorTop, tz + mo),
                glm::vec3(tx - cHW + deskD + 0.72f, cabFloorTop, tz + mo),
                glm::vec3(tx + mo, cabFloorTop, tz + cHW - deskD - 0.72f),
                glm::vec3(tx + mo, cabFloorTop, tz - cHW + deskD + 0.72f)
            };
            for (int p = 0; p < 4; ++p) {
                if (rayHitsBox(ro, rd, glm::vec3(pos[p].x - 0.4f, pos[p].y, pos[p].z - 0.4f), 
                                       glm::vec3(pos[p].x + 0.4f, pos[p].y + 1.2f, pos[p].z + 0.4f), 5.0f)) {
                    chairAngle[idx] += 180.0f * deltaTime;
                }
                idx++;
            }
        }
    }


    static bool vPrev = false;
    bool vNow = glfwGetKey(window, GLFW_KEY_V) == GLFW_PRESS;
    if (vNow && !vPrev) {
        texMode = (texMode + 1) % 4;
        const char* modeNames[] = {
            "0 – no texture (plain colour)",
            "1 – simple texture, no surface colour",
            "2 – blended: texture × surface colour",
            "3 – emissive: texture at full brightness (unlit)"
        };
        cout << "Texture mode: " << modeNames[texMode] << "\n";
    }
    vPrev = vNow;


    static bool hPrev = false;
    bool hNow = glfwGetKey(window, GLFW_KEY_H) == GLFW_PRESS;
    if (hNow && !hPrev) {
        useGouraud = !useGouraud;
        cout << "Shading: " << (useGouraud ? "Gouraud (colour computed per VERTEX)" : "Phong (colour computed per FRAGMENT)") << "\n";
    }
    hPrev = hNow;


    static bool jPrev = false, kPrev = false;
    static bool eqPrev = false;
    bool jNow = glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS;
    bool kNow = glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS;
    bool eqNow = glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS; // For =/+ key
    
    // Use j, k for flight controls now so we don't call elevator logic for them here if it interferes, but let's leave elevator alone unless user asks.
    // Instead, = toggles crosshair
    if (eqNow && !eqPrev) {
        showCrosshair = !showCrosshair;
        cout << "Crosshair HUD: " << (showCrosshair ? "ON" : "OFF") << "\n";
    }
    eqPrev = eqNow;

    if (jNow && !jPrev) { /* callLift(0); cout << "Lift -> GROUND floor\n"; */ }
    if (kNow && !kPrev) { /* callLift(1); cout << "Lift -> CAB floor\n"; */ }
    jPrev = jNow;
    kPrev = kNow;
}

void printControls(){
    cout << "--- CAMERA (FPS Mouse) ---\n";
    cout << "Mouse  : Look around\n";
    cout << "W/S    : Move Forward/Backward\n";
    cout << "A/D    : Strafe Left/Right\n";
    cout << "E/R    : Move Up/Down\n";
    cout << "Scroll : Zoom FOV\n";
    cout << "C      : Toggle cursor capture\n";
    cout << "B      : Reset Camera to terminal view\n";
    cout << "F      : Orbit around look-at\n";
    cout << "X/Y/Z  : Pitch/Yaw/Roll (keyboard)\n";
    cout << "UP Arrow    : Move Plane Forward\n";
    cout << "DOWN Arrow  : Move Plane Backward\n";
    cout << "LEFT Arrow  : Rotate Plane Left\n";
    cout << "RIGHT Arrow : Rotate Plane Right\n";
    cout << "G  : Toggle Engine/Fan & Humans Stand Up/Sit Down\n";
    cout << "L  : Toggle Lights\n";
    cout << "T  : Takeoff Mode\n";
    cout << "N  : Landing Mode\n";
    cout << "O  : Toggle Door\n";
    cout << "P  : Toggle Windows\n";
    cout << "=  : Toggle Crosshair HUD\n";
    cout << "\n--- HELICOPTER (Numpad) ---\n";
    cout << "KP9    : Ascend\n";
    cout << "KP3    : Descend\n";
    cout << "KP4    : Rotate Left\n";
    cout << "KP6    : Rotate Right\n";
    cout << "KP8    : Fly Forward\n";
    cout << "KP2    : Fly Backward\n";
    cout << "Click  : Toggle Helicopter Door\n";
    cout << "1  : Toggle Directional Light\n";
    cout << "2  : Toggle Point Lights\n";
    cout << "3  : Toggle Spot Light\n";
    cout << "5  : Toggle Ambient Component\n";
    cout << "6  : Toggle Diffuse Component\n";
    cout << "7  : Toggle Specular Component\n";
    cout << "M  : Toggle Multi-Viewport Mode\n";
    cout << "V  : Cycle texture mode (off / simple / blended)\n";
    cout << "0  : Cockpit View\n";
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height){
    glViewport(0, 0, width, height);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset){
    basic_camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos){
    if (!cursorCaptured) return;
    if (firstMouse){
        lastMouseX = static_cast<float>(xpos);
        lastMouseY = static_cast<float>(ypos);
        firstMouse = false;
        return;
    }
    float xoffset =  static_cast<float>(xpos) - lastMouseX;
    float yoffset =  lastMouseY - static_cast<float>(ypos);
    lastMouseX = static_cast<float>(xpos);
    lastMouseY = static_cast<float>(ypos);
    basic_camera.ProcessMouseMovement(xoffset, yoffset);
}

// ── Ray-AABB slab test ────────────────────────────────────────────────────────
static bool rayHitsBox(glm::vec3 ro, glm::vec3 rd, glm::vec3 mn, glm::vec3 mx, float maxDist)
{
    float tmin = 0.0f, tmax = maxDist;
    for (int i = 0; i < 3; ++i) {
        if (fabsf(rd[i]) < 1e-6f) {
            if (ro[i] < mn[i] || ro[i] > mx[i]) return false;
        } else {
            float t1 = (mn[i] - ro[i]) / rd[i];
            float t2 = (mx[i] - ro[i]) / rd[i];
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            tmin = t1 > tmin ? t1 : tmin;
            tmax = t2 < tmax ? t2 : tmax;
            if (tmax < tmin) return false;
        }
    }
    return tmin < tmax;
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;

    // Build ray from camera front (works in both cursor modes)
    glm::vec3 ro = basic_camera.eye;
    glm::vec3 rd = glm::normalize(basic_camera.Front);

    // When cursor is free use mouse position; when captured use screen centre
    if (!cursorCaptured) {
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        float ndcX =  (2.0f * (float)mx / SCR_WIDTH)  - 1.0f;
        float ndcY = -(2.0f * (float)my / SCR_HEIGHT) + 1.0f;
        float fovY  = glm::radians(basic_camera.Zoom);
        float aspect = (float)SCR_WIDTH / (float)SCR_HEIGHT;
        float tanH = tanf(fovY * 0.5f);
        glm::vec3 right = basic_camera.Right;
        glm::vec3 up    = basic_camera.Up;
        glm::vec3 fwd   = basic_camera.Front;
        rd = glm::normalize(fwd + right * (ndcX * tanH * aspect) + up * (ndcY * tanH));
    }

    const float INTERACT_DIST = 8.0f;
    // Terminal building constants (must match airport.cpp)
    const float fX  = 12.5f, bkX = 40.5f, WT = 0.26f;
    const float yDoor = -0.30f, yH0 = 0.72f;
    const float cz = 0.0f, dHalf = 0.90f;

    // Front door AABB (glass panels zone, slightly padded)
    if (rayHitsBox(ro, rd,
                   {fX - 0.12f, yDoor, cz - dHalf},
                   {fX + 0.12f, yH0,  cz + dHalf},
                   INTERACT_DIST)) {
        frontDoorTarget = (frontDoorTarget < 0.5f) ? 1.0f : 0.0f;
        return;
    }
    // Back door AABB
    if (rayHitsBox(ro, rd,
                   {bkX - 0.12f, yDoor, cz - dHalf},
                   {bkX + 0.12f, yH0,  cz + dHalf},
                   INTERACT_DIST)) {
        backDoorTarget = (backDoorTarget < 0.5f) ? 1.0f : 0.0f;
        return;
    }

    // Helicopter side door AABB (very roughly mapped relative to heli pos)
    float hdx = cosf(glm::radians(heliYaw));
    float hdz = -sinf(glm::radians(heliYaw));
    
    // We check interaction using simple radius check 
    if (glm::distance(ro, glm::vec3(heliX, heliY, heliZ)) < INTERACT_DIST * 2.0f) {
        heliDoorTarget = (heliDoorTarget < 0.5f) ? 1.0f : 0.0f;
        return;
    }

    // ── Stall Door Interaction ──
    const float wrX0 = 32.20f, wrX1 = 40.04f, wrZ1 = 14.50f; 
    const float wrXmid = 36.12f;
    const float stallZstart = 12.30f;
    const float stallDepth = 2.06f;
    const float intFloor = -0.42f;
    const float doorY0 = intFloor + 0.08f;
    const float doorY1 = intFloor + 2.06f;
    const float jambTh = 0.065f;
    const float doorThickZ = 0.062f;
    const float doorZCenter = stallZstart + 0.012f;

    for (int half = 0; half < 2; half++) {
        float hX0 = (half == 0) ? wrX0 : wrXmid + 0.07f;
        float hX1 = (half == 0) ? wrXmid - 0.07f : wrX1;
        float hW = hX1 - hX0;
        float stallW2 = (hW - 0.06f) / 3.0f; 

        for (int sIdx = 0; sIdx < 3; sIdx++) {
            float stallL = hX0 + 0.10f + sIdx * stallW2;
            float stallR = stallL + stallW2;
            float stCX = stallL + stallW2 * 0.5f;

            float openL = stallL + jambTh;
            float openR = stallR - jambTh;
            float openW = openR - openL;

            float doorHpan = doorY1 - doorY0 - 0.06f;
            float doorYc = doorY0 + 0.03f + doorHpan * 0.5f;

            // Simple box enclosing the door space
            glm::vec3 mn(stCX - openW * 0.5f, doorYc - doorHpan * 0.5f, doorZCenter - 0.15f);
            glm::vec3 mx(stCX + openW * 0.5f, doorYc + doorHpan * 0.5f, doorZCenter + 0.15f);

            if (rayHitsBox(ro, rd, mn, mx, INTERACT_DIST)) {
                int idx = half * 3 + sIdx;
                stallDoorTarget[idx] = (stallDoorTarget[idx] < 45.0f) ? 90.0f : 0.0f;
                return;
            }
        }
    }
}
