// humans.cpp — LOD-based human animation system
// LOD 0: full rigid-segment rendering with per-bone transforms
// LOD 1: simplified body segments
// LOD 2: single colored quad (billboard)
// FSM: Idle, Walk, Sit_Idle, Sit_Talk, Stand_Up, Sit_Down

#include "humans.h"
#include "airplane.h"   // drawCubeColored, drawCylinderTextured, drawSphereTextured, drawCylinder, drawHalfSphere, loadTexture
#include <cmath>
#include <cstdlib>
#include <iostream>

// ── Forward-declared helpers ──
static void setupBindPose(HumanInstance& h);
static void evaluateAnimation(HumanInstance& h, float dt);
static void computeWorldMatrices(HumanInstance& h);
static void drawHumanLOD0(HumanInstance& h, Shader& shader);
static void drawHumanLOD1(HumanInstance& h, Shader& shader);
static void drawHumanLOD2(HumanInstance& h, Shader& shader);
static void updateFSM(HumanInstance& h, float dt);
static void updateWalking(HumanInstance& h, float dt);

// ── Module state ──
static HumanInstance humans[NUM_HUMANS];
static bool humansInitialized = false;

// ── Random float in [lo, hi] ──
static float randf(float lo, float hi) {
    return lo + (float)rand() / (float)RAND_MAX * (hi - lo);
}

// ── GND constant (must match airport.cpp) ──
static const float GND = -0.5f;

// ═══════════════════════════════════════════════════════════════
//  INITIALIZATION
// ═══════════════════════════════════════════════════════════════

void initHumans()
{
    srand(42); // deterministic seed for reproducibility

    // Human scale: ~1.7 units tall from feet to head top

    // --- Human 0: Runway Walker ---
    {
        HumanInstance& h = humans[0];
        h.position = glm::vec3(8.0f, GND + 0.0f, 5.0f);
        h.yaw = 0.0f;
        h.heightScale = 1.0f;
        h.role = ROLE_WALKER;
        h.state = HSTATE_WALK;
        h.stateTimer = 0.0f;
        h.animTime = 0.0f;
        h.lodLevel = 1;
        h.lodBlendTimer = 0.0f;
        h.walkSpeed = 1.2f;
        h.numWaypoints = 2;
        h.waypoints[0] = {6.0f, 5.0f};
        h.waypoints[1] = {12.0f, 5.0f};
        h.currentWP = 0;
        h.shirtColor = glm::vec3(0.85f, 0.50f, 0.10f);  // orange vest
        h.pantsColor = glm::vec3(0.20f, 0.22f, 0.28f);
        h.skinTone   = glm::vec3(0.87f, 0.72f, 0.58f);
        h.standUpProgress = 0.0f;
        setupBindPose(h);
    }

    // --- Human 1: Front Gate (bkX) Walker ---
    {
        HumanInstance& h = humans[1];
        h.position = glm::vec3(45.5f, GND + 0.0f, 0.0f);
        h.yaw = 90.0f;
        h.heightScale = 0.95f;
        h.role = ROLE_WALKER;
        h.state = HSTATE_WALK;
        h.stateTimer = 0.0f;
        h.animTime = 1.5f; // offset so they're not in sync
        h.lodLevel = 1;
        h.lodBlendTimer = 0.0f;
        h.walkSpeed = 1.0f;
        h.numWaypoints = 2;
        h.waypoints[0] = {45.5f, -2.0f};
        h.waypoints[1] = {45.5f,  2.0f};
        h.currentWP = 0;
        h.shirtColor = glm::vec3(0.15f, 0.35f, 0.70f);
        h.pantsColor = glm::vec3(0.12f, 0.12f, 0.14f);
        h.skinTone   = glm::vec3(0.80f, 0.65f, 0.50f);
        h.standUpProgress = 0.0f;
        setupBindPose(h);
    }

    // --- Human 2: Terminal Walker 1 (Zone 1) ---
    {
        HumanInstance& h = humans[2];
        h.position = glm::vec3(33.0f, GND + 0.0f, -3.0f);
        h.yaw = 0.0f;
        h.heightScale = 1.05f;
        h.role = ROLE_WALKER;
        h.state = HSTATE_WALK;
        h.stateTimer = 0.0f;
        h.animTime = 0.8f;
        h.lodLevel = 1;
        h.lodBlendTimer = 0.0f;
        h.walkSpeed = 0.9f;
        h.numWaypoints = 2;
        h.waypoints[0] = {33.0f, -3.0f};
        h.waypoints[1] = {33.0f,  3.0f};
        h.currentWP = 0;
        h.shirtColor = glm::vec3(0.90f, 0.90f, 0.92f);
        h.pantsColor = glm::vec3(0.28f, 0.30f, 0.35f);
        h.skinTone   = glm::vec3(0.92f, 0.78f, 0.64f);
        h.standUpProgress = 0.0f;
        setupBindPose(h);
    }

    // --- Human 3: Terminal Walker 2 (Zone 1) ---
    {
        HumanInstance& h = humans[3];
        h.position = glm::vec3(38.0f, GND + 0.0f, -2.0f);
        h.yaw = 90.0f;
        h.heightScale = 0.92f;
        h.role = ROLE_WALKER;
        h.state = HSTATE_WALK;
        h.stateTimer = 0.0f;
        h.animTime = 2.1f;
        h.lodLevel = 1;
        h.lodBlendTimer = 0.0f;
        h.walkSpeed = 1.1f;
        h.numWaypoints = 2;
        h.waypoints[0] = {38.0f, -2.0f};
        h.waypoints[1] = {38.0f,  3.0f};
        h.currentWP = 0;
        h.shirtColor = glm::vec3(0.70f, 0.18f, 0.22f);
        h.pantsColor = glm::vec3(0.22f, 0.35f, 0.55f); // jeans
        h.skinTone   = glm::vec3(0.70f, 0.52f, 0.38f);
        h.standUpProgress = 0.0f;
        setupBindPose(h);
    }

    // --- Humans 4,5,6: Zone 2 Sitters (Agent chairs) ---
    // Agent workstation chairs are at X=27.92 (ckX+0.92), Z = agZ0 + a * agSpc
    // agZ0 = -2.0 - 20.0/2 + 1.25 = -10.75 + 1.25 = -8.75 (roughly)
    // Actually from code: ckZ0=-2.0, ckZW=20.0, agZ0 = ckZ0 - ckZW*0.5 + 1.25 = -2.0 - 10.0 + 1.25 = -10.75
    // Agent 0: az = -10.75
    // Agent 1: az = -10.75 + 2.5 = -8.25
    // Agent 3: az = -10.75 + 7.5 = -3.25
    // Agent 5: az = -10.75 + 12.5 = 1.75
    // Agent 7: az = -10.75 + 17.5 = 6.75
    // Chair X = ckX + 0.92 = 27.0 + 0.92 = 27.92
    // Chair faces -X direction (backrest at +X side)
    {
        float chairX = 27.92f;
        float intFloor = GND + 0.08f;
        float seatHeight = 0.43f; // intFloor + 0.35f (seat surface from the chair code)
        float chairZs[3] = {-8.25f, -3.25f, 6.75f};
        glm::vec3 shirts[3] = {
            {0.20f, 0.50f, 0.75f},  // blue
            {0.75f, 0.70f, 0.60f},  // tan
            {0.35f, 0.60f, 0.35f}   // green
        };
        for (int i = 0; i < 3; i++) {
            HumanInstance& h = humans[4 + i];
            h.position = glm::vec3(chairX, intFloor, chairZs[i]);
            h.yaw = 270.0f; // facing -X (towards the counter)
            h.heightScale = 0.95f + i * 0.05f;
            h.role = ROLE_SITTER;
            h.state = HSTATE_SIT_IDLE;
            h.stateTimer = 0.0f;
            h.animTime = i * 1.2f;
            h.lodLevel = 1;
            h.lodBlendTimer = 0.0f;
            h.walkSpeed = 1.0f;
            h.numWaypoints = 0;
            h.currentWP = 0;
            h.seatPos = h.position;
            h.seatYaw = h.yaw;
            h.shirtColor = shirts[i];
            h.pantsColor = glm::vec3(0.15f, 0.15f, 0.18f);
            h.skinTone = glm::vec3(0.85f + i * 0.03f, 0.70f + i * 0.02f, 0.55f + i * 0.02f);
            h.standUpProgress = 0.0f;
            setupBindPose(h);
        }
    }

    // --- Human 7: Control Tower Observation Sitter ---
    {
        HumanInstance& h = humans[7];
        // Control tower cab: tx=8.0, tz=-22.0
        // cabFloorTop = cabBot + 0.22 = (GND + 12.0 + 0.70) + 0.22 = GND + 12.92
        float cabFloorTop = GND + 12.92f;
        h.position = glm::vec3(7.5f, cabFloorTop, -22.0f);
        h.yaw = 180.0f; // facing the window (which is -Z maybe? Added 90 degrees)
        h.heightScale = 1.0f;
        h.role = ROLE_SITTER;
        h.state = HSTATE_SIT_IDLE;
        h.stateTimer = 0.0f;
        h.animTime = 0.5f;
        h.lodLevel = 2;
        h.lodBlendTimer = 0.0f;
        h.walkSpeed = 1.0f;
        h.numWaypoints = 0;
        h.currentWP = 0;
        h.seatPos = h.position;
        h.seatYaw = h.yaw;
        h.shirtColor = glm::vec3(0.90f, 0.88f, 0.85f);
        h.pantsColor = glm::vec3(0.18f, 0.20f, 0.25f);
        h.skinTone   = glm::vec3(0.88f, 0.74f, 0.60f);
        h.standUpProgress = 0.0f;
        setupBindPose(h);
    }

    // --- Humans 8,9: Zone 3 Bench Sitters ---
    {
        // Benches at bchX=36.0, bchZ4 = {-6.5, -3.5, -0.5}
        // Bench seat height: intFloor + 0.40 = GND + 0.08 + 0.40 = GND + 0.48
        float intFloor = GND + 0.08f;
        float benchSeatH = intFloor + 0.44f;
        float benchZs[2] = {-6.5f, -3.5f};
        glm::vec3 shirts[2] = {
            {0.60f, 0.25f, 0.55f},  // purple
            {0.22f, 0.60f, 0.62f}   // teal
        };
        for (int i = 0; i < 2; i++) {
            HumanInstance& h = humans[8 + i];
            h.position = glm::vec3(36.0f, intFloor, benchZs[i]);
            h.yaw = 270.0f; // facing -X (towards terminal center)
            h.heightScale = 0.93f + i * 0.08f;
            h.role = ROLE_SITTER;
            h.state = HSTATE_SIT_IDLE;
            h.stateTimer = 0.0f;
            h.animTime = i * 0.7f;
            h.lodLevel = 1;
            h.lodBlendTimer = 0.0f;
            h.walkSpeed = 1.0f;
            h.numWaypoints = 0;
            h.currentWP = 0;
            h.seatPos = h.position;
            h.seatYaw = h.yaw;
            h.shirtColor = shirts[i];
            h.pantsColor = glm::vec3(0.25f, 0.25f, 0.30f);
            h.skinTone   = glm::vec3(0.82f, 0.68f, 0.52f);
            h.standUpProgress = 0.0f;
            setupBindPose(h);
        }
    }

    humansInitialized = true;
    std::cout << "Humans initialized: " << NUM_HUMANS << " characters\n";
}

// ═══════════════════════════════════════════════════════════════
//  BIND POSE SETUP
// ═══════════════════════════════════════════════════════════════

static void setupBindPose(HumanInstance& h)
{
    float s = h.heightScale;

    for (int i = 0; i < NUM_BONES; i++) {
        h.bones[i].parent = -1;
        h.bones[i].length = 0.0f;
        h.bones[i].bindOffset = glm::vec3(0.0f);
        h.bones[i].localAngleX = 0.0f;
        h.bones[i].localAngleY = 0.0f;
        h.bones[i].localAngleZ = 0.0f;
    }

    // HIPS (root) — at floor + 0.91m
    h.bones[BONE_HIPS].parent = -1;
    h.bones[BONE_HIPS].length = 0.16f * s; // width of hips
    h.bones[BONE_HIPS].bindOffset = glm::vec3(0.0f, 0.91f * s, 0.0f);

    // SPINE
    h.bones[BONE_SPINE].parent = BONE_HIPS;
    h.bones[BONE_SPINE].length = 0.24f * s;
    h.bones[BONE_SPINE].bindOffset = glm::vec3(0.0f, 0.0f, 0.0f);

    // CHEST
    h.bones[BONE_CHEST].parent = BONE_SPINE;
    h.bones[BONE_CHEST].length = 0.24f * s;
    h.bones[BONE_CHEST].bindOffset = glm::vec3(0.0f, h.bones[BONE_SPINE].length, 0.0f);

    // HEAD
    h.bones[BONE_HEAD].parent = BONE_CHEST;
    h.bones[BONE_HEAD].length = 0.12f * s; // smaller neck/head offset
    h.bones[BONE_HEAD].bindOffset = glm::vec3(0.0f, h.bones[BONE_CHEST].length, 0.0f);

    // LEFT ARM chain
    h.bones[BONE_L_UPPER_ARM].parent = BONE_CHEST;
    h.bones[BONE_L_UPPER_ARM].length = 0.28f * s;
    h.bones[BONE_L_UPPER_ARM].bindOffset = glm::vec3(-0.13f * s, h.bones[BONE_CHEST].length - 0.04f * s, 0.0f);

    h.bones[BONE_L_FOREARM].parent = BONE_L_UPPER_ARM;
    h.bones[BONE_L_FOREARM].length = 0.26f * s;
    h.bones[BONE_L_FOREARM].bindOffset = glm::vec3(0.0f, -h.bones[BONE_L_UPPER_ARM].length, 0.0f);

    h.bones[BONE_L_HAND].parent = BONE_L_FOREARM;
    h.bones[BONE_L_HAND].length = 0.08f * s;
    h.bones[BONE_L_HAND].bindOffset = glm::vec3(0.0f, -h.bones[BONE_L_FOREARM].length, 0.0f);

    // RIGHT ARM chain
    h.bones[BONE_R_UPPER_ARM].parent = BONE_CHEST;
    h.bones[BONE_R_UPPER_ARM].length = 0.28f * s;
    h.bones[BONE_R_UPPER_ARM].bindOffset = glm::vec3(0.13f * s, h.bones[BONE_CHEST].length - 0.04f * s, 0.0f);

    h.bones[BONE_R_FOREARM].parent = BONE_R_UPPER_ARM;
    h.bones[BONE_R_FOREARM].length = 0.26f * s;
    h.bones[BONE_R_FOREARM].bindOffset = glm::vec3(0.0f, -h.bones[BONE_R_UPPER_ARM].length, 0.0f);

    h.bones[BONE_R_HAND].parent = BONE_R_FOREARM;
    h.bones[BONE_R_HAND].length = 0.08f * s;
    h.bones[BONE_R_HAND].bindOffset = glm::vec3(0.0f, -h.bones[BONE_R_FOREARM].length, 0.0f);

    // LEFT LEG chain
    h.bones[BONE_L_UPPER_LEG].parent = BONE_HIPS;
    h.bones[BONE_L_UPPER_LEG].length = 0.44f * s;
    h.bones[BONE_L_UPPER_LEG].bindOffset = glm::vec3(-0.08f * s, 0.0f, 0.0f);

    h.bones[BONE_L_LOWER_LEG].parent = BONE_L_UPPER_LEG;
    h.bones[BONE_L_LOWER_LEG].length = 0.42f * s;
    h.bones[BONE_L_LOWER_LEG].bindOffset = glm::vec3(0.0f, -h.bones[BONE_L_UPPER_LEG].length, 0.0f);

    h.bones[BONE_L_FOOT].parent = BONE_L_LOWER_LEG;
    h.bones[BONE_L_FOOT].length = 0.16f * s;
    h.bones[BONE_L_FOOT].bindOffset = glm::vec3(0.0f, -h.bones[BONE_L_LOWER_LEG].length, 0.0f);

    // RIGHT LEG chain
    h.bones[BONE_R_UPPER_LEG].parent = BONE_HIPS;
    h.bones[BONE_R_UPPER_LEG].length = 0.44f * s;
    h.bones[BONE_R_UPPER_LEG].bindOffset = glm::vec3(0.08f * s, 0.0f, 0.0f);

    h.bones[BONE_R_LOWER_LEG].parent = BONE_R_UPPER_LEG;
    h.bones[BONE_R_LOWER_LEG].length = 0.42f * s;
    h.bones[BONE_R_LOWER_LEG].bindOffset = glm::vec3(0.0f, -h.bones[BONE_R_UPPER_LEG].length, 0.0f);

    h.bones[BONE_R_FOOT].parent = BONE_R_LOWER_LEG;
    h.bones[BONE_R_FOOT].length = 0.16f * s;
    h.bones[BONE_R_FOOT].bindOffset = glm::vec3(0.0f, -h.bones[BONE_R_LOWER_LEG].length, 0.0f);
}

// ═══════════════════════════════════════════════════════════════
//  ANIMATION EVALUATION
// ═══════════════════════════════════════════════════════════════

static void evaluateAnimation(HumanInstance& h, float dt)
{
    h.animTime += dt;
    float t = h.animTime;

    // Reset all angles to 0
    for (int i = 0; i < NUM_BONES; i++) {
        h.bones[i].localAngleX = 0.0f;
        h.bones[i].localAngleY = 0.0f;
        h.bones[i].localAngleZ = 0.0f;
    }

    switch (h.state) {
    case HSTATE_IDLE:
    {
        // Subtle breathing and sway
        float breathe = sinf(t * 2.0f) * 1.5f;
        h.bones[BONE_SPINE].localAngleX = breathe;
        h.bones[BONE_CHEST].localAngleX = breathe * 0.5f;
        h.bones[BONE_HEAD].localAngleY = sinf(t * 0.7f) * 5.0f;

        // Arms hang with subtle sway
        h.bones[BONE_L_UPPER_ARM].localAngleX = 3.0f + sinf(t * 1.2f) * 2.0f;
        h.bones[BONE_R_UPPER_ARM].localAngleX = 3.0f + sinf(t * 1.2f + 0.5f) * 2.0f;
        h.bones[BONE_L_FOREARM].localAngleX = 5.0f;
        h.bones[BONE_R_FOREARM].localAngleX = 5.0f;
        break;
    }

    case HSTATE_WALK:
    {
        float freq = 3.5f; // walk cycle frequency
        float phase = t * freq;

        // Legs: pendulum motion
        float legSwing = 30.0f;
        h.bones[BONE_L_UPPER_LEG].localAngleX = sinf(phase) * legSwing;
        h.bones[BONE_R_UPPER_LEG].localAngleX = sinf(phase + 3.14159f) * legSwing;

        // Knees: only bend backward (positive angle = backward bend)
        float kneeL = fmaxf(0.0f, -sinf(phase) * 40.0f);
        float kneeR = fmaxf(0.0f, -sinf(phase + 3.14159f) * 40.0f);
        h.bones[BONE_L_LOWER_LEG].localAngleX = kneeL;
        h.bones[BONE_R_LOWER_LEG].localAngleX = kneeR;

        // Arms: counter-swing
        h.bones[BONE_L_UPPER_ARM].localAngleX = sinf(phase + 3.14159f) * 20.0f;
        h.bones[BONE_R_UPPER_ARM].localAngleX = sinf(phase) * 20.0f;
        h.bones[BONE_L_FOREARM].localAngleX = 15.0f + sinf(phase + 1.0f) * 10.0f;
        h.bones[BONE_R_FOREARM].localAngleX = 15.0f + sinf(phase + 1.0f + 3.14159f) * 10.0f;

        // Torso: slight twist and bob
        h.bones[BONE_SPINE].localAngleY = sinf(phase) * 3.0f;
        h.bones[BONE_CHEST].localAngleX = 2.0f; // slight forward lean
        h.bones[BONE_HEAD].localAngleX = -2.0f;  // looks slightly up

        // Hip bob
        h.bones[BONE_HIPS].localAngleX = sinf(phase * 2.0f) * 1.5f;
        break;
    }

    case HSTATE_SIT_IDLE:
    {
        // Legs bent at 90 degrees
        h.bones[BONE_L_UPPER_LEG].localAngleX = -90.0f;
        h.bones[BONE_R_UPPER_LEG].localAngleX = -90.0f;
        h.bones[BONE_L_LOWER_LEG].localAngleX = 90.0f;
        h.bones[BONE_R_LOWER_LEG].localAngleX = 90.0f;

        // Subtle idle motion
        float breathe = sinf(t * 1.8f) * 1.0f;
        h.bones[BONE_SPINE].localAngleX = breathe + 5.0f; // slight forward lean
        h.bones[BONE_HEAD].localAngleY = sinf(t * 0.5f) * 8.0f;
        h.bones[BONE_HEAD].localAngleX = sinf(t * 0.3f) * 3.0f;

        // Arms resting on thighs
        h.bones[BONE_L_UPPER_ARM].localAngleX = -35.0f;
        h.bones[BONE_R_UPPER_ARM].localAngleX = -35.0f;
        h.bones[BONE_L_FOREARM].localAngleX = -50.0f;
        h.bones[BONE_R_FOREARM].localAngleX = -50.0f;
        break;
    }

    case HSTATE_SIT_TALK:
    {
        // Legs bent at 90 degrees (same as sit idle)
        h.bones[BONE_L_UPPER_LEG].localAngleX = -90.0f;
        h.bones[BONE_R_UPPER_LEG].localAngleX = -90.0f;
        h.bones[BONE_L_LOWER_LEG].localAngleX = 90.0f;
        h.bones[BONE_R_LOWER_LEG].localAngleX = 90.0f;

        // More animated upper body
        h.bones[BONE_SPINE].localAngleX = 5.0f + sinf(t * 2.2f) * 2.0f;
        h.bones[BONE_HEAD].localAngleY = sinf(t * 1.5f) * 12.0f;
        h.bones[BONE_HEAD].localAngleX = sinf(t * 0.8f) * 5.0f;

        // One arm gesticulating
        h.bones[BONE_R_UPPER_ARM].localAngleX = -50.0f + sinf(t * 2.5f) * 15.0f;
        h.bones[BONE_R_FOREARM].localAngleX = -40.0f + sinf(t * 3.0f) * 20.0f;

        // Other arm resting
        h.bones[BONE_L_UPPER_ARM].localAngleX = -35.0f;
        h.bones[BONE_L_FOREARM].localAngleX = -50.0f;

        // Weight shift
        h.bones[BONE_HIPS].localAngleZ = sinf(t * 0.6f) * 3.0f;
        break;
    }

    case HSTATE_STAND_UP:
    {
        // Blend from sitting to standing over standUpProgress (0..1)
        float p = h.standUpProgress;
        float sitLeg = -90.0f * (1.0f - p);
        float sitKnee = 90.0f * (1.0f - p);

        h.bones[BONE_L_UPPER_LEG].localAngleX = sitLeg;
        h.bones[BONE_R_UPPER_LEG].localAngleX = sitLeg;
        h.bones[BONE_L_LOWER_LEG].localAngleX = sitKnee;
        h.bones[BONE_R_LOWER_LEG].localAngleX = sitKnee;

        h.bones[BONE_SPINE].localAngleX = 15.0f * (1.0f - p);
        h.bones[BONE_L_UPPER_ARM].localAngleX = -35.0f * (1.0f - p);
        h.bones[BONE_R_UPPER_ARM].localAngleX = -35.0f * (1.0f - p);
        h.bones[BONE_L_FOREARM].localAngleX = -50.0f * (1.0f - p);
        h.bones[BONE_R_FOREARM].localAngleX = -50.0f * (1.0f - p);
        break;
    }

    case HSTATE_SIT_DOWN:
    {
        float p = h.standUpProgress; // reused: 1 = standing, 0 = seated
        float sitLeg = -90.0f * (1.0f - p);
        float sitKnee = 90.0f * (1.0f - p);

        h.bones[BONE_L_UPPER_LEG].localAngleX = sitLeg;
        h.bones[BONE_R_UPPER_LEG].localAngleX = sitLeg;
        h.bones[BONE_L_LOWER_LEG].localAngleX = sitKnee;
        h.bones[BONE_R_LOWER_LEG].localAngleX = sitKnee;

        // Body leans forward just slightly in stand up/sit down transition
        h.bones[BONE_SPINE].localAngleX = 15.0f * (1.0f - p);
        break;
    }
    }
}

// ═══════════════════════════════════════════════════════════════
//  FORWARD KINEMATICS
// ═══════════════════════════════════════════════════════════════

static void computeWorldMatrices(HumanInstance& h)
{
    glm::mat4 rootMat = glm::mat4(1.0f);
    
    // Hip drop to sit naturally
    float hipDrop = 0.0f;
    if (h.state == HSTATE_SIT_IDLE || h.state == HSTATE_SIT_TALK || h.state == HSTATE_SIT_DOWN || h.state == HSTATE_STAND_UP) {
        float p = 0.0f;
        if (h.state == HSTATE_STAND_UP) p = h.standUpProgress;
        else if (h.state == HSTATE_SIT_DOWN) p = 1.0f - h.standUpProgress;
        
        hipDrop = -0.46f * h.heightScale * (1.0f - p); 
    }

    rootMat = glm::translate(rootMat, h.position + glm::vec3(0.0f, hipDrop, 0.0f));
    rootMat = glm::rotate(rootMat, glm::radians(h.yaw), glm::vec3(0, 1, 0));

    for (int i = 0; i < NUM_BONES; i++) {
        glm::mat4 parentMat = (h.bones[i].parent >= 0)
            ? h.worldMatrices[h.bones[i].parent]
            : rootMat;

        glm::mat4 local = glm::translate(glm::mat4(1.0f), h.bones[i].bindOffset);

        // Apply rotations: Y first, then X, then Z
        if (h.bones[i].localAngleY != 0.0f)
            local = glm::rotate(local, glm::radians(h.bones[i].localAngleY), glm::vec3(0, 1, 0));
        if (h.bones[i].localAngleX != 0.0f)
            local = glm::rotate(local, glm::radians(h.bones[i].localAngleX), glm::vec3(1, 0, 0));
        if (h.bones[i].localAngleZ != 0.0f)
            local = glm::rotate(local, glm::radians(h.bones[i].localAngleZ), glm::vec3(0, 0, 1));

        h.worldMatrices[i] = parentMat * local;
    }
}

// ═══════════════════════════════════════════════════════════════
//  FSM & WALKING
// ═══════════════════════════════════════════════════════════════

static void updateFSM(HumanInstance& h, float dt)
{
    h.stateTimer += dt;

    switch (h.state) {
    case HSTATE_IDLE:
        // Walkers: idle briefly then walk
        if (h.role == ROLE_WALKER && h.stateTimer > 2.0f + randf(0.0f, 3.0f)) {
            h.state = HSTATE_WALK;
            h.stateTimer = 0.0f;
        }
        break;

    case HSTATE_WALK:
        // Handled by updateWalking; switches to IDLE at waypoint
        break;

    case HSTATE_SIT_IDLE:
        // Randomly switch to talking
        if (h.stateTimer > 4.0f + randf(0.0f, 6.0f)) {
            h.state = HSTATE_SIT_TALK;
            h.stateTimer = 0.0f;
        }
        break;

    case HSTATE_SIT_TALK:
        // Talk for a while, then go back to idle
        if (h.stateTimer > 3.0f + randf(0.0f, 4.0f)) {
            h.state = HSTATE_SIT_IDLE;
            h.stateTimer = 0.0f;
        }
        break;

    case HSTATE_STAND_UP:
        h.standUpProgress += dt * 1.5f; // ~0.67s to stand
        if (h.standUpProgress >= 1.0f) {
            h.standUpProgress = 1.0f;
            h.state = HSTATE_WALK;
            h.stateTimer = 0.0f;
        }
        break;

    case HSTATE_SIT_DOWN:
        h.standUpProgress -= dt * 1.5f;
        if (h.standUpProgress <= 0.0f) {
            h.standUpProgress = 0.0f;
            h.state = HSTATE_SIT_IDLE;
            h.stateTimer = 0.0f;
            h.position = h.seatPos;
            h.yaw = h.seatYaw;
        }
        break;
    }
}

static void updateWalking(HumanInstance& h, float dt)
{
    if (h.state != HSTATE_WALK || h.numWaypoints < 2) return;

    glm::vec3 target(h.waypoints[h.currentWP].x, h.position.y, h.waypoints[h.currentWP].z);
    glm::vec3 diff = target - h.position;
    diff.y = 0.0f;
    float dist = glm::length(diff);

    if (dist < 0.15f) {
        // Arrived at waypoint
        h.currentWP = (h.currentWP + 1) % h.numWaypoints;

        // Walkers: brief idle at waypoint
        if (h.role == ROLE_WALKER) {
            h.state = HSTATE_IDLE;
            h.stateTimer = 0.0f;
        }
        return;
    }

    // Move towards target
    glm::vec3 dir = diff / dist;
    float step = h.walkSpeed * dt;
    if (step > dist) step = dist;

    h.position += dir * step;

    // Face movement direction
    float targetYaw = glm::degrees(atan2f(dir.x, dir.z));
    // Smoothly interpolate yaw
    float yawDiff = targetYaw - h.yaw;
    while (yawDiff > 180.0f) yawDiff -= 360.0f;
    while (yawDiff < -180.0f) yawDiff += 360.0f;
    h.yaw += yawDiff * fminf(1.0f, dt * 5.0f);
}

// ═══════════════════════════════════════════════════════════════
//  LOD SELECTION
// ═══════════════════════════════════════════════════════════════

static void updateLOD(HumanInstance& h, glm::vec3 camPos)
{
    float dist = glm::length(camPos - h.position);

    int newLOD;
    if (dist < LOD0_DIST - (h.lodLevel == 0 ? LOD_HYSTERESIS : 0.0f))
        newLOD = 0;
    else if (dist < LOD1_DIST - (h.lodLevel <= 1 ? LOD_HYSTERESIS : 0.0f))
        newLOD = 1;
    else
        newLOD = 2;

    if (newLOD != h.lodLevel) {
        h.lodLevel = newLOD;
        h.lodBlendTimer = 0.5f;
    }
    if (h.lodBlendTimer > 0.0f) h.lodBlendTimer -= 0.016f;
}

// ═══════════════════════════════════════════════════════════════
//  UPDATE (called each frame)
// ═══════════════════════════════════════════════════════════════

void updateHumans(float dt, glm::vec3 camPos)
{
    if (!humansInitialized) return;
    if (dt > 0.05f) dt = 0.05f; // clamp

    for (int i = 0; i < NUM_HUMANS; i++) {
        HumanInstance& h = humans[i];

        updateFSM(h, dt);
        updateWalking(h, dt);
        evaluateAnimation(h, dt);
        updateLOD(h, camPos);

        // Only compute full FK for LOD 0 and 1
        if (h.lodLevel <= 1) {
            computeWorldMatrices(h);
        }
    }
}

// ═══════════════════════════════════════════════════════════════
//  RENDERING HELPERS — SET MATERIAL
// ═══════════════════════════════════════════════════════════════

static void setMaterial(Shader& shader, glm::vec3 color, float shininess = 8.0f, float specStr = 0.10f)
{
    shader.use();
    shader.setInt("texMode", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.diffuse",  color);
    shader.setVec3("material.ambient",  color * 0.3f);
    shader.setVec3("material.specular", glm::vec3(specStr));
    shader.setFloat("material.shininess", shininess);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setFloat("alpha", 1.0f);
}

// ═══════════════════════════════════════════════════════════════
//  RENDERING — LOD 0 (full rigid segments)
// ═══════════════════════════════════════════════════════════════

static void drawBoneSegment(Shader& shader, glm::mat4 const& boneMat,
                            float thickness, float length, glm::vec3 color)
{
    setMaterial(shader, color);
    // Draw a cylinder from bone origin going downward (or along bone direction)
    glm::mat4 m = boneMat;
    // Translate to center of the bone (half-length down)
    m = glm::translate(m, glm::vec3(0.0f, -length * 0.5f, 0.0f));
    m = glm::scale(m, glm::vec3(thickness, length, thickness));
    shader.setMat4("model", m);
    // We'll use drawCubeColored for simplicity since it's always available
    drawCubeColored(shader, boneMat,
                    0.0f, -length * 0.5f, 0.0f,
                    0, 0, 0,
                    thickness, length, thickness,
                    color, 1.0f, 8.0f, 0.10f);
}

static void drawHumanLOD0(HumanInstance& h, Shader& shader)
{
    float s = h.heightScale;
    unsigned int skinTex = texHumanSkin;
    unsigned int fabricTex = texHumanFabric;

    // ── Helper: simple cylinder limb ──
    auto drawLimbSeg = [&](int boneIdx, float radius, glm::vec3 color, unsigned int tex, float shini = 2.0f) {
        float len = h.bones[boneIdx].length;
        if (tex != 0) {
            drawCylinderTextured(shader, h.worldMatrices[boneIdx],
                0.0f, -len * 0.5f, 0.0f, 0, 0, 0,
                radius * 2.0f, len, radius * 2.0f,
                tex, color, 2, shini, glm::vec2(2.0f));
        } else {
            setMaterial(shader, color, shini, 0.02f);
            drawCylinder(shader, h.worldMatrices[boneIdx],
                0.0f, -len * 0.5f, 0.0f, 0, 0, 0,
                radius * 2.0f, len, radius * 2.0f);
        }
    };

    // ── NECK + HEAD ──
    {
        float neckH = 0.05f * s;
        float neckR = 0.055f * s;
        if (skinTex != 0u) {
            drawCylinderTextured(shader, h.worldMatrices[BONE_HEAD],
                0.0f, neckH * 0.5f, 0.0f, 0, 0, 0,
                neckR, neckH, neckR,
                skinTex, h.skinTone, 2, 4.0f, glm::vec2(4.0f));
        } else {
            setMaterial(shader, h.skinTone, 4.0f, 0.05f);
            drawCylinder(shader, h.worldMatrices[BONE_HEAD],
                0.0f, neckH * 0.5f, 0.0f, 0, 0, 0,
                neckR, neckH, neckR);
        }
        float headY = neckH + 0.10f * s;
        if (texHumanHead != 0u) {
            drawSphereTextured(shader, h.worldMatrices[BONE_HEAD],
                0.0f, headY, 0.0f, 180.0f, -90.0f, 0.0f,
                0.16f * s, 0.20f * s, 0.18f * s,
                texHumanHead, glm::vec3(1.0f), 2, 4.0f, glm::vec2(1.0f));
        } else {
            setMaterial(shader, h.skinTone);
            drawHalfSphere(shader, h.worldMatrices[BONE_HEAD],
                0.0f, headY, 0.0f, 0, 0, 0,
                0.16f * s, 0.20f * s, 0.18f * s, h.skinTone);
        }
    }

    // ── TORSO — cylinders that fully span each bone ──
    {
        float chestLen = h.bones[BONE_CHEST].length;
        float spineLen = h.bones[BONE_SPINE].length;

        // Chest cylinder
        if (fabricTex != 0u) {
            drawCylinderTextured(shader, h.worldMatrices[BONE_CHEST],
                0.0f, chestLen * 0.5f, 0.0f, 0, 0, 0,
                0.24f * s, chestLen * 1.05f, 0.15f * s,
                fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
            // Shoulder bar — wide ellipsoid at top of chest to round off shoulders
            drawSphereTextured(shader, h.worldMatrices[BONE_CHEST],
                0.0f, chestLen, 0.0f, 0, 0, 0,
                0.28f * s, 0.08f * s, 0.16f * s,
                fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
            // Waist bridge — sphere at spine-chest junction
            drawSphereTextured(shader, h.worldMatrices[BONE_CHEST],
                0.0f, 0.0f, 0.0f, 0, 0, 0,
                0.22f * s, 0.10f * s, 0.15f * s,
                fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
        } else {
            setMaterial(shader, h.shirtColor, 2.0f, 0.02f);
            drawCylinder(shader, h.worldMatrices[BONE_CHEST],
                0.0f, chestLen * 0.5f, 0.0f, 0, 0, 0,
                0.24f * s, chestLen * 1.05f, 0.15f * s);
        }

        // Abdomen cylinder
        if (fabricTex != 0u) {
            drawCylinderTextured(shader, h.worldMatrices[BONE_SPINE],
                0.0f, spineLen * 0.5f, 0.0f, 0, 0, 0,
                0.20f * s, spineLen * 1.05f, 0.14f * s,
                fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
            // Hip bridge — sphere at spine-hips junction
            drawSphereTextured(shader, h.worldMatrices[BONE_SPINE],
                0.0f, 0.0f, 0.0f, 0, 0, 0,
                0.20f * s, 0.10f * s, 0.14f * s,
                fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
        } else {
            setMaterial(shader, h.shirtColor, 2.0f, 0.02f);
            drawCylinder(shader, h.worldMatrices[BONE_SPINE],
                0.0f, spineLen * 0.5f, 0.0f, 0, 0, 0,
                0.20f * s, spineLen * 1.05f, 0.14f * s);
        }
    }

    // ── HIPS — cylinder + hip joint spheres ──
    if (fabricTex != 0u) {
        drawCylinderTextured(shader, h.worldMatrices[BONE_HIPS],
            0.0f, -0.02f * s, 0.0f, 0, 0, 0,
            0.20f * s, 0.14f * s, 0.14f * s,
            fabricTex, h.pantsColor, 2, 2.0f, glm::vec2(2.0f));
        // Left hip joint sphere
        drawSphereTextured(shader, h.worldMatrices[BONE_L_UPPER_LEG],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.07f * s, 0.07f * s, 0.07f * s,
            fabricTex, h.pantsColor, 2, 2.0f, glm::vec2(2.0f));
        // Right hip joint sphere
        drawSphereTextured(shader, h.worldMatrices[BONE_R_UPPER_LEG],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.07f * s, 0.07f * s, 0.07f * s,
            fabricTex, h.pantsColor, 2, 2.0f, glm::vec2(2.0f));
    } else {
        setMaterial(shader, h.pantsColor, 2.0f, 0.02f);
        drawCylinder(shader, h.worldMatrices[BONE_HIPS],
            0.0f, -0.02f * s, 0.0f, 0, 0, 0,
            0.20f * s, 0.14f * s, 0.14f * s);
    }

    // ── LEGS ──
    drawLimbSeg(BONE_L_UPPER_LEG, 0.055f * s, h.pantsColor, fabricTex);
    drawLimbSeg(BONE_R_UPPER_LEG, 0.055f * s, h.pantsColor, fabricTex);
    drawLimbSeg(BONE_L_LOWER_LEG, 0.045f * s, h.pantsColor, fabricTex);
    drawLimbSeg(BONE_R_LOWER_LEG, 0.045f * s, h.pantsColor, fabricTex);
    // Knee joint spheres
    if (fabricTex != 0u) {
        drawSphereTextured(shader, h.worldMatrices[BONE_L_LOWER_LEG],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.055f * s, 0.055f * s, 0.055f * s,
            fabricTex, h.pantsColor, 2, 2.0f, glm::vec2(2.0f));
        drawSphereTextured(shader, h.worldMatrices[BONE_R_LOWER_LEG],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.055f * s, 0.055f * s, 0.055f * s,
            fabricTex, h.pantsColor, 2, 2.0f, glm::vec2(2.0f));
    }

    // FEET
    {
        glm::vec3 shoeColor(0.12f, 0.12f, 0.14f);
        if (fabricTex != 0u) {
            drawCubeTextured(shader, h.worldMatrices[BONE_L_FOOT],
                0.0f, -0.03f * s, 0.04f * s, 0, 0, 0,
                0.07f * s, 0.05f * s, 0.14f * s,
                fabricTex, shoeColor, 2, 8.0f, glm::vec2(2.0f));
            drawCubeTextured(shader, h.worldMatrices[BONE_R_FOOT],
                0.0f, -0.03f * s, 0.04f * s, 0, 0, 0,
                0.07f * s, 0.05f * s, 0.14f * s,
                fabricTex, shoeColor, 2, 8.0f, glm::vec2(2.0f));
        } else {
            drawCubeColored(shader, h.worldMatrices[BONE_L_FOOT],
                0.0f, -0.03f * s, 0.04f * s, 0, 0, 0,
                0.07f * s, 0.05f * s, 0.14f * s,
                shoeColor, 1.0f, 8.0f, 0.05f);
            drawCubeColored(shader, h.worldMatrices[BONE_R_FOOT],
                0.0f, -0.03f * s, 0.04f * s, 0, 0, 0,
                0.07f * s, 0.05f * s, 0.14f * s,
                shoeColor, 1.0f, 8.0f, 0.05f);
        }
    }

    // ── ARMS ──
    drawLimbSeg(BONE_L_UPPER_ARM, 0.045f * s, h.shirtColor, fabricTex);
    drawLimbSeg(BONE_R_UPPER_ARM, 0.045f * s, h.shirtColor, fabricTex);
    // Shoulder joint spheres (hide gap between chest and upper arm)
    if (fabricTex != 0u) {
        drawSphereTextured(shader, h.worldMatrices[BONE_L_UPPER_ARM],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.065f * s, 0.065f * s, 0.065f * s,
            fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
        drawSphereTextured(shader, h.worldMatrices[BONE_R_UPPER_ARM],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.065f * s, 0.065f * s, 0.065f * s,
            fabricTex, h.shirtColor, 2, 2.0f, glm::vec2(2.0f));
    }
    // Elbow joint spheres
    drawLimbSeg(BONE_L_FOREARM, 0.035f * s, h.skinTone, skinTex, 4.0f);
    drawLimbSeg(BONE_R_FOREARM, 0.035f * s, h.skinTone, skinTex, 4.0f);
    if (skinTex != 0u) {
        drawSphereTextured(shader, h.worldMatrices[BONE_L_FOREARM],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.045f * s, 0.045f * s, 0.045f * s,
            skinTex, h.skinTone, 2, 4.0f, glm::vec2(2.0f));
        drawSphereTextured(shader, h.worldMatrices[BONE_R_FOREARM],
            0.0f, 0.0f, 0.0f, 0, 0, 0,
            0.045f * s, 0.045f * s, 0.045f * s,
            skinTex, h.skinTone, 2, 4.0f, glm::vec2(2.0f));
    }

    // HANDS
    if (skinTex != 0u) {
        drawSphereTextured(shader, h.worldMatrices[BONE_L_HAND],
            0.0f, -h.bones[BONE_L_HAND].length * 0.5f, 0.0f, 0, 0, 0,
            0.04f * s, 0.06f * s, 0.03f * s,
            skinTex, h.skinTone, 2, 4.0f, glm::vec2(2.0f));
        drawSphereTextured(shader, h.worldMatrices[BONE_R_HAND],
            0.0f, -h.bones[BONE_R_HAND].length * 0.5f, 0.0f, 0, 0, 0,
            0.04f * s, 0.06f * s, 0.03f * s,
            skinTex, h.skinTone, 2, 4.0f, glm::vec2(2.0f));
    } else {
        setMaterial(shader, h.skinTone, 4.0f, 0.05f);
        drawHalfSphere(shader, h.worldMatrices[BONE_L_HAND],
            0.0f, -h.bones[BONE_L_HAND].length * 0.5f, 0.0f, 0, 0, 0,
            0.04f * s, 0.06f * s, 0.03f * s, h.skinTone);
        drawHalfSphere(shader, h.worldMatrices[BONE_R_HAND],
            0.0f, -h.bones[BONE_R_HAND].length * 0.5f, 0.0f, 0, 0, 0,
            0.04f * s, 0.06f * s, 0.03f * s, h.skinTone);
    }
}

//  RENDERING — LOD 1 (simplified rigid segments)
// ═══════════════════════════════════════════════════════════════

static void drawHumanLOD1(HumanInstance& h, Shader& shader)
{
    float s = h.heightScale;

    // Simplified head
    if (texHumanSkin != 0u) {
        drawSphereTextured(shader, h.worldMatrices[BONE_HEAD],
            0.0f, 0.05f * s, 0.0f, 0,0,0,
            0.10f * s, 0.12f * s, 0.10f * s, texHumanSkin, h.skinTone, 2, 4.0f, glm::vec2(1.0f));
    } else {
        setMaterial(shader, h.skinTone, 4.0f, 0.05f);
        drawHalfSphere(shader, h.worldMatrices[BONE_HEAD],
            0.0f, 0.05f * s, 0.0f, 0,0,0,
            0.10f * s, 0.12f * s, 0.10f * s, h.skinTone);
    }

    // Unified Torso
    float torsoLen = h.bones[BONE_SPINE].length + h.bones[BONE_CHEST].length;
    if (texHumanFabric != 0u) {
        drawCubeTextured(shader, h.worldMatrices[BONE_SPINE],
            0.0f, torsoLen * 0.5f, 0.0f, 0,0,0,
            0.30f * s, torsoLen, 0.16f * s, texHumanFabric, h.shirtColor, 2, 2.0f, glm::vec2(1.0f));
    } else {
        drawCubeColored(shader, h.worldMatrices[BONE_SPINE],
            0.0f, torsoLen * 0.5f, 0.0f, 0,0,0,
            0.30f * s, torsoLen, 0.16f * s, h.shirtColor, 1.0f, 2.0f, 0.02f);
    }

    // Legs
    float legLen = h.bones[BONE_L_UPPER_LEG].length + h.bones[BONE_L_LOWER_LEG].length;
    if (texHumanFabric != 0u) {
        drawCubeTextured(shader, h.worldMatrices[BONE_L_UPPER_LEG],
            0.0f, -legLen * 0.45f, 0.0f, 0,0,0,
            0.14f * s, legLen * 0.9f, 0.14f * s, texHumanFabric, h.pantsColor, 2, 2.0f, glm::vec2(1.0f));
        drawCubeTextured(shader, h.worldMatrices[BONE_R_UPPER_LEG],
            0.0f, -legLen * 0.45f, 0.0f, 0,0,0,
            0.14f * s, legLen * 0.9f, 0.14f * s, texHumanFabric, h.pantsColor, 2, 2.0f, glm::vec2(1.0f));
    } else {
        drawCubeColored(shader, h.worldMatrices[BONE_L_UPPER_LEG],
            0.0f, -legLen * 0.45f, 0.0f, 0,0,0,
            0.14f * s, legLen * 0.9f, 0.14f * s, h.pantsColor, 1.0f, 2.0f, 0.02f);
        drawCubeColored(shader, h.worldMatrices[BONE_R_UPPER_LEG],
            0.0f, -legLen * 0.45f, 0.0f, 0,0,0,
            0.14f * s, legLen * 0.9f, 0.14f * s, h.pantsColor, 1.0f, 2.0f, 0.02f);
    }
}

// ═══════════════════════════════════════════════════════════════
//  RENDERING — LOD 2 (static simplified)
// ═══════════════════════════════════════════════════════════════

static void drawHumanLOD2(HumanInstance& h, Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);
    float s = h.heightScale;

    // Just a colored pillar
    float totalH = 1.70f * s;
    float baseY = h.position.y;

    // For sitters, adjust height
    if (h.state == HSTATE_SIT_IDLE || h.state == HSTATE_SIT_TALK) {
        totalH = 0.85f * s; // only upper body visible
    }

    drawCubeColored(shader, I,
        h.position.x, baseY + totalH * 0.35f, h.position.z,
        0, h.yaw, 0,
        0.22f * s, totalH * 0.7f, 0.12f * s,
        h.shirtColor, 1.0f, 4.0f, 0.05f);

    // Head dot
    drawCubeColored(shader, I,
        h.position.x, baseY + totalH * 0.85f, h.position.z,
        0, 0, 0,
        0.10f * s, 0.10f * s, 0.10f * s,
        h.skinTone, 1.0f, 4.0f, 0.05f);
}

// ═══════════════════════════════════════════════════════════════
//  DRAW (called each frame from drawAirport)
// ═══════════════════════════════════════════════════════════════

void drawHumans(Shader& shader)
{
    if (!humansInitialized) return;

    for (int i = 0; i < NUM_HUMANS; i++) {
        HumanInstance& h = humans[i];

        switch (h.lodLevel) {
        case 0:
            drawHumanLOD0(h, shader);
            break;
        case 1:
            drawHumanLOD1(h, shader);
            break;
        case 2:
        default:
            drawHumanLOD2(h, shader);
            break;
        }
    }
}

// ═══════════════════════════════════════════════════════════════
//  INTERACTION
// ═══════════════════════════════════════════════════════════════

static bool globalHumansStanding = false;

void toggleHumansStandUp()
{
    if (!humansInitialized) return;
    
    globalHumansStanding = !globalHumansStanding;
    std::cout << (globalHumansStanding ? "Humans standing up!\n" : "Humans sitting down!\n");

    for (int i = 0; i < NUM_HUMANS; i++) {
        HumanInstance& h = humans[i];
        if (h.role == ROLE_SITTER) {
            if (globalHumansStanding) {
                // If they were sitting, start standing up
                if (h.state == HSTATE_SIT_IDLE || h.state == HSTATE_SIT_TALK || h.state == HSTATE_SIT_DOWN) {
                    h.state = HSTATE_STAND_UP;
                    h.stateTimer = 0.0f;
                    // Assign a temporary walking path around their chair so they don't just stand still
                    h.numWaypoints = 2;
                    h.waypoints[0] = {h.seatPos.x + 2.0f, h.seatPos.z + 1.0f};
                    h.waypoints[1] = {h.seatPos.x - 2.0f, h.seatPos.z - 1.0f};
                    h.currentWP = 0;
                }
            } else {
                // If they were standing/walking, start sitting down
                if (h.state == HSTATE_WALK || h.state == HSTATE_IDLE || h.state == HSTATE_STAND_UP) {
                    h.state = HSTATE_SIT_DOWN;
                    h.stateTimer = 0.0f;
                }
            }
        }
    }
}

