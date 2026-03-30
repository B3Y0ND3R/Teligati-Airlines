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
#include <iostream>
#include <cmath>
#include <vector>
#include "stb_image.h"
using namespace std;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void processInput(GLFWwindow* window);
void drawAxes(Shader shaderProgram, glm::mat4 parentTrans);
void printControls();

const unsigned int SCR_WIDTH  = 1280;
const unsigned int SCR_HEIGHT = 720;

glm::vec3 V = glm::vec3(0.0f, 1.0f, 0.0f);
// Start outside the terminal front, eye-level, looking at it
BasicCamera basic_camera(8.0f, 0.8f, 0.0f, 22.0f, 2.0f, 0.0f, V);

float deltaTime = 0.0f;
float lastFrame = 0.0f;

// FPS mouse state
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
float currentTurbineSpeed = 0.0f; // The actual speed with inertia


static const float THRUST_ACC = 2.2f;   // Slower, heavier acceleration
static const float V_ROTATE = 3.8f;   // Higher speed needed to lift nose
static const float PITCH_RATE = 0.0f;   // Enables the nose-up "tilt"
static const float MAX_PITCH = 10.0f;  // Realistic climb angle

// Texture mode: 0=no texture, 1=simple texture, 2=blended texture+color
int  texMode = 2;
// Shading mode: false = Phong (per-fragment), true = Gouraud (per-vertex)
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
unsigned int texPendantCanopy = 0;   // CC0 painted plaster — ceiling rose (Poly Haven)
unsigned int texPendantCord = 0;     // CC0 fabric — cord wrap (Poly Haven)
unsigned int texPendantSocket = 0;   // CC0 brushed metal plate — socket (Poly Haven)
unsigned int texSphere = 0;
unsigned int texCone = 0;
unsigned int texSky = 0;
unsigned int texCorrugatedTank = 0;
unsigned int texEarthGlobe     = 0;
unsigned int texRadarDome      = 0;
unsigned int texTrafficCone    = 0;
unsigned int texWcWall         = 0;  // wc_wall.jpg — Poly Haven marble_01 (light veined marble)
unsigned int texWcFloor        = 0;  // wc_floor.jpg
unsigned int texDoor           = 0;  // door.jpg — Poly Haven wood_floor
unsigned int texWcPorcelain    = 0;  // wc_porcelain.jpg — same marble_01, cool-tinted in shader
unsigned int texWcSeat         = 0;  // wc_seat.jpg — Poly Haven leather_white
unsigned int texWcChrome       = 0;  // wc_chrome.jpg — Poly Haven metal_plate
unsigned int texWcSignMen      = 0;  // men.jpg
unsigned int texWcSignWomen    = 0;  // women.jpg
unsigned int texBasin          = 0;  // basin.jpg
unsigned int texA          = 0;
// Texture shader
Shader* texShader = nullptr;


// globalWindDir, globalWindSpeed, windTimer defined in airplane.cpp (see airplane.h for externs)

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
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // Tune camera for FPS navigation
    basic_camera.MovementSpeed    = 6.0f;
    basic_camera.MouseSensitivity = 0.10f;
    basic_camera.Zoom             = 55.0f;  // narrower FOV = more realistic perspective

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
    // Texture geometry
    createCubeTex();
    createFlatQuad();
    createCylinderTex(0.5f, 1.0f, 64);
    createSphereTex(0.5f, 64, 32);
    createConeTex(0.5f, 1.0f, 64);

    // Load textures — put your image files in the project folder
    texRunway   = loadTexture("run.jpg");
    texWall     = loadTexture("wall.jpg");       // red brick
    texWall2    = loadTexture("wall_2.jpg");     // white brick
    texFloor    = loadTexture("floor_tiles.jpg");// floor tiles (interior floors)
    texCeil     = loadTexture("ceil.jpg");       // ceiling
    texMarble   = loadTexture("floor.jpg");      // white marble (spandrel accents)
    texGrass    = loadTexture("grass.jpg");      // grass ground
        texConcrete = loadTexture("concrete.jpg");   // concrete ground / apron
        texHeli     = loadTexture("heli.jpg");       // helipad surface marking
        // Clamp helipad texture so it maps exactly once with no edge bleed or repeat
        if (texHeli != 0u) {
            glBindTexture(GL_TEXTURE_2D, texHeli);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    texFuselage = loadTexture("metal.jpg");
    texBulbGlass = loadTexture("bulb_glass.png");  // dedicated frosted lamp globe (not sphere.jpg)
    texPendantCanopy = loadTexture("pendant_canopy.jpg");
    texPendantCord   = loadTexture("pendant_cord.jpg");
    texPendantSocket = loadTexture("pendant_socket.jpg");
    texSphere   = loadTexture("sphere.jpg");
    texCone     = loadTexture("cone.jpg");
    texSky      = loadTexture("sky.jpg");
    // New contextual textured objects (new image files, none reused from above)
    texCorrugatedTank = loadTexture("corrugated_tank.jpg");  // corrugated iron  → fuel tank cylinders
    texEarthGlobe     = loadTexture("earth_globe.jpg");      // NASA earth map   → globe sculpture sphere
    texRadarDome      = loadTexture("radar_dome.jpg");       // white painted     → control-tower radome sphere
    texTrafficCone    = loadTexture("traffic_cone.jpg");     // orange/rust       → runway traffic cone objects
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
    for (unsigned int tid : {texWcSignMen, texWcSignWomen}) {
        if (tid != 0u) {
            glBindTexture(GL_TEXTURE_2D, tid);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    // GL_REPEAT in U for seamless horizontal scroll; clamp V so zenith never mirrors
    if (texSky != 0u) {
        glBindTexture(GL_TEXTURE_2D, texSky);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        if (deltaTime > 0.05f) deltaTime = 0.05f;

        processInput(window);

        // ── TURBINE ─────────────────────────────────────────────────────────
        //if (fanOn || engineAutoOn) {
        //    float rpm = fanOn ? 250.0f : (200.0f + planeSpeed * 25.0f);
        //    turbineRot += rpm * deltaTime;
        //    if (turbineRot >= 360.0f) turbineRot -= 360.0f;
        //}

        // ── TURBINE WITH INERTIA ───────────────────────────────────────────────────
// ── TURBINE WITH REALISTIC INERTIA ──────────────────────────────────────────
        float targetTurbineSpeed = 0.0f;

        if (fanOn || takeoffMode) {
            targetTurbineSpeed = 450.0f; // Takeoff power
        }
        else if (landingMode) {
            targetTurbineSpeed = 80.0f;  // Idle power (engine stays on during descent)
        }
        else {
            targetTurbineSpeed = 0.0f;   // Fully off
        }

        // Spooling Physics: Engines take time to react
        float spoolUpRate = 35.0f;  // Slower spool up
        float spoolDownRate = 12.0f;  // Much slower spool down (Inertia!)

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
        // ── AIRCRAFT PHYSICS ─────────────────────────────────────────────────
        // Constants
        //static const float THRUST_ACC  = 2.5f;   // net thrust accel (units/s²)
        static const float DRAG_K      = 0.04f;   // drag decel = DRAG_K * v²
        static const float LIFT_K      = 0.035f;  // lift = LIFT_K * v²
        static const float WEIGHT_NORM = 1.0f;    // normalised weight
        //static const float V_ROTATE    = 3.5f;    // rotation speed (nose-up begins)
        //static const float PITCH_RATE  = 0.0f;   // deg/s pitch rate
        //static const float MAX_PITCH   = 12.0f;   // max nose-up pitch (deg)
        static const float BRAKE_ACC   = 0.5f;    // braking decel (units/s²)
        static const float SINK_RATE   = 2.0f;    // descent speed (units/s)

        float rad  = glm::radians(planeYaw);
        float dirX = sinf(rad);
        float dirZ = cosf(rad);

        if (takeoffMode) {
            engineAutoOn = true;
            // Net acceleration: thrust minus aerodynamic drag
            float drag = DRAG_K * planeSpeed * planeSpeed;
            planeSpeed += (THRUST_ACC - drag) * deltaTime;
            if (planeSpeed < 0.0f) planeSpeed = 0.0f;

            // Drive plane forward automatically
            planeX += dirX * planeSpeed * deltaTime;
            planeZ += dirZ * planeSpeed * deltaTime;

            // Rotation (VR): pitch nose up once past rotation speed
            if (planeSpeed >= V_ROTATE)
                planePitchExtra += PITCH_RATE * deltaTime;
            planePitchExtra = glm::clamp(planePitchExtra, 0.0f, MAX_PITCH);

            // Liftoff: when lift equals weight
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

        //if (landingMode) {
        //    // Decelerate with brakes
        //    planeSpeed -= BRAKE_ACC * deltaTime;
        //    if (planeSpeed < 0.0f) planeSpeed = 0.0f;

        //    // Keep moving in current direction
        //    planeX += dirX * planeSpeed * deltaTime;
        //    planeZ += dirZ * planeSpeed * deltaTime;

        //    // Nose down and descend
        //    planePitchExtra -= PITCH_RATE * deltaTime;
        //    planePitchExtra = glm::max(planePitchExtra, 0.0f);

        //    if (planeY > 0.0f) {
        //        planeY -= SINK_RATE * deltaTime;
        //        if (planeY < 0.0f) planeY = 0.0f;
        //    }
        //    if (planeY <= 0.0f) {
        //        planeAirborne = false;
        //        // Extra ground braking after touchdown
        //        planeSpeed -= BRAKE_ACC * 1.5f * deltaTime;
        //        if (planeSpeed < 0.0f) planeSpeed = 0.0f;
        //    }
        //    if (planeY <= 0.0f && planePitchExtra <= 0.0f && planeSpeed <= 0.0f) {
        //        landingMode   = false;
        //        engineAutoOn  = false;
        //    }
        //}

        if (landingMode) {
            // 1. ENGINE IDLE: Keep engines on low power during descent
            engineAutoOn = true;

            // 2. FORWARD INERTIA (The Runway Roll)
            // Air drag resists more at high speeds. Wheel friction is much lower than 3.5.
            float drag = 0.025f * planeSpeed * planeSpeed;
            float friction = planeAirborne ? 0.15f : 0.7f; // Low friction allows for long rollout

            // Decelerate based on physical resistance, not a hard-coded stop
            planeSpeed -= (drag + friction) * deltaTime;
            if (planeSpeed < 0) planeSpeed = 0;

            // Crucial: Plane must keep moving forward based on its speed
            planeX += dirX * planeSpeed * deltaTime;
            planeZ += dirZ * planeSpeed * deltaTime;

            // 3. GLIDE SLOPE (Diagonal Physics)
            float lift = 0.038f * planeSpeed * planeSpeed;
            float weight = 1.0f;

            // Net force (Lift - Weight) determines if we sink or float
            float verticalAccel = (lift - weight) * 1.5f;
            verticalVelocity += verticalAccel * deltaTime;

            // Cap the descent rate to keep the angle diagonal/shallow
            if (verticalVelocity < -1.8f) verticalVelocity = -1.8f;

            planeY += verticalVelocity * deltaTime;

            // 4. TOUCHDOWN & ROLLOUT
            if (planeY <= 0.0f) {
                planeY = 0.0f;
                verticalVelocity = 0.0f;

                if (planeAirborne) {
                    planeAirborne = false; // Transition from air to ground
                }

                // Gently bring the nose down
                planePitchExtra -= 4.0f * deltaTime;
                if (planePitchExtra < 0) planePitchExtra = 0;
            }

            // 5. STOPPING CONDITION
            // Only end the simulation when the plane has actually run out of momentum
            if (!planeAirborne && planeSpeed < 0.1f) {
                landingMode = false;
                engineAutoOn = false;
            }
        }
        // Manual movement when parked (no physics mode active)
        if (!takeoffMode && !landingMode) {
            float moveSpeed = 3.0f;
            if (glfwGetKey(window, GLFW_KEY_UP)   == GLFW_PRESS)
                { planeX += dirX * moveSpeed * deltaTime; planeZ += dirZ * moveSpeed * deltaTime; }
            if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS)
                { planeX -= dirX * moveSpeed * deltaTime; planeZ -= dirZ * moveSpeed * deltaTime; }
        }

        // Steering (always active)
        float turnSpeed = 60.0f;
        if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) planeYaw += turnSpeed * deltaTime;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) planeYaw -= turnSpeed * deltaTime;

        // Advance wind timer for sky shader
        windTimer += deltaTime;

        // Windsock physics — uses globalWindSpeed / globalWindDir
        updateWindsock(deltaTime);
        // Lift elevator animation
        updateLift(deltaTime);

        // Gear retracts after airborne, extends before touchdown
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
        int halfW = SCR_WIDTH / 2;
        int halfH = SCR_HEIGHT / 2;

        // ── Shared Helpers & Shader Selection ─────────────────────────────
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
            pts[25] = {planeX, groundY+planeY+0.28f, planeZ+4.35f};
            for (int i = 0; i < NR_SCENE_POINT_LIGHTS; i++) {
                string b = "pointLights[" + to_string(i) + "]";
                s.setVec3(b+".position",  pts[i]);
                s.setFloat(b+".constant",  1.0f);
                s.setFloat(b+".linear",    0.12f);
                s.setFloat(b+".quadratic", 0.06f);
                bool inTerminal = (i < NR_TERMINAL_INTERIOR_POINT_LIGHTS);
                s.setVec3(b+".ambient",   inTerminal ? glm::vec3(0.04f) : glm::vec3(0.08f));
                s.setVec3(b+".diffuse",   inTerminal ? glm::vec3(0.38f) : glm::vec3(0.65f));
                s.setVec3(b+".specular",  inTerminal ? glm::vec3(0.35f) : glm::vec3(0.75f));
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

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);


        if (!multiViewportMode) {
            glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);

            glm::mat4 view = basic_camera.createViewMatrix();

            float n      = 0.1f;
            float f      = 100.0f;
            float aspect = (float)SCR_WIDTH / (float)SCR_HEIGHT;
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

            // Sky dome (FPS view): depth at max (xyww), needs LEQUAL to pass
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

                // Draw Ground
                drawCubeTextured(activeShader, glm::mat4(1.0f),
                                 0.0f, -0.6f, 0.0f, 0, 0, 0,
                                 400.0f, 0.2f, 400.0f,
                                 texGrass, glm::vec3(0.25f, 0.65f, 0.20f), 2, 4.0f,
                                 glm::vec2(80.0f, 80.0f));

                // Draw Scene
                drawAirport(activeShader);
                drawPlane(activeShader);
                drawWindsock(activeShader);
            } else {
                glm::mat4 fixedProj = makePerspective();

                // Draw sky dome then scene for one panel
                auto drawPanel = [&](glm::mat4 proj, glm::mat4 v, glm::vec3 eye) {
                    // Sky Dome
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

                    // Scene Rendering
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

                    drawAirport(activeShader);
                    drawPlane(activeShader);
                    drawWindsock(activeShader);
                };

            // ── Panel 1 (top-left): Isometric view of full airport ──────────
            glViewport(0, halfH, halfW, halfH);
            glm::vec3 isoEye(55.0f, 35.0f, 35.0f);
            glm::mat4 isoView = glm::lookAt(isoEye, aptCenter, glm::vec3(0,1,0));
            drawPanel(fixedProj, isoView, isoEye);

            // ── Panel 2 (top-right): Top-down view over airport ─────────────
            glViewport(halfW, halfH, halfW, halfH);
            glm::vec3 topEye(26.5f, 60.0f, 0.001f);
            glm::mat4 topView = glm::lookAt(topEye, aptCenter, glm::vec3(0,0,-1));
            drawPanel(fixedProj, topView, topEye);

            // ── Panel 3 (bottom-left): Airside front view ────────────────────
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

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}

void processInput(GLFWwindow* window){
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) basic_camera.MoveForward(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) basic_camera.MoveBackward(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) basic_camera.MoveLeft(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) basic_camera.MoveRight(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) basic_camera.MoveUp(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) basic_camera.MoveDown(deltaTime);
    float rot = basic_camera.RotationSpeed * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS) basic_camera.AddPitch(rot);
    if (glfwGetKey(window, GLFW_KEY_Y) == GLFW_PRESS) basic_camera.AddYaw(rot);
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS) basic_camera.AddRoll(rot);
    if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS) basic_camera.OrbitAroundLookAt(deltaTime);
    if (glfwGetKey(window, GLFW_KEY_B) == GLFW_PRESS){
        // Reset to a good exterior view of the terminal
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
    if (gNow && !gPrev) fanOn = !fanOn;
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

    // C — toggle mouse cursor capture (useful for multi-monitor / windowed mode)
    static bool cPrev = false;
    bool cNow = glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS;
    if (cNow && !cPrev) {
        cursorCaptured = !cursorCaptured;
        glfwSetInputMode(window, GLFW_CURSOR,
                         cursorCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        firstMouse = true;
    }
    cPrev = cNow;

    // Wind speed: hold Left Ctrl to increase, hold Left Shift to decrease
    bool ctrlHeld  = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    bool shiftHeld = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT)   == GLFW_PRESS;
    static float windPrintTimer = 0.0f;
    if (ctrlHeld || shiftHeld) {
        float prev = globalWindSpeed;
        if (ctrlHeld)  globalWindSpeed += 5.0f * deltaTime;
        if (shiftHeld) globalWindSpeed -= 5.0f * deltaTime;
        globalWindSpeed = glm::clamp(globalWindSpeed, 0.0f, 20.0f);
        windPrintTimer += deltaTime;
        if (windPrintTimer > 0.15f) {   // print ~6 times/sec while held
            cout << "Wind speed: " << globalWindSpeed << " m/s\n";
            windPrintTimer = 0.0f;
        }
    } else {
        windPrintTimer = 0.0f;
    }

    // V key: cycle through all 4 texture modes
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

    // H key: toggle Phong (colour on fragment) ↔ Gouraud (colour on vertex)
    static bool hPrev = false;
    bool hNow = glfwGetKey(window, GLFW_KEY_H) == GLFW_PRESS;
    if (hNow && !hPrev) {
        useGouraud = !useGouraud;
        cout << "Shading: " << (useGouraud ? "Gouraud (colour computed per VERTEX)" : "Phong (colour computed per FRAGMENT)") << "\n";
    }
    hPrev = hNow;

    // J / K — control tower lift (J = go to ground floor, K = go to cab floor)
    static bool jPrev = false, kPrev = false;
    bool jNow = glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS;
    bool kNow = glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS;
    if (jNow && !jPrev) { callLift(0); cout << "Lift -> GROUND floor\n"; }
    if (kNow && !kPrev) { callLift(1); cout << "Lift -> CAB floor\n"; }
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
    cout << "G  : Toggle Engine/Fan\n";
    cout << "L  : Toggle Lights\n";
    cout << "T  : Takeoff Mode\n";
    cout << "N  : Landing Mode\n";
    cout << "O  : Toggle Door\n";
    cout << "P  : Toggle Windows\n";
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
    float yoffset =  lastMouseY - static_cast<float>(ypos); // y inverted
    lastMouseX = static_cast<float>(xpos);
    lastMouseY = static_cast<float>(ypos);
    basic_camera.ProcessMouseMovement(xoffset, yoffset);
}
