#pragma once
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "shader.h"

// ── Human texture globals (defined in main.cpp) ──
extern unsigned int texHumanSkin;
extern unsigned int texHumanFace;
extern unsigned int texHumanMouth;
extern unsigned int texHumanFabric;
extern unsigned int texHumanHair;
extern unsigned int texHumanHead;

// ── Constants ──
static const int   NUM_HUMANS     = 10;
static const int   NUM_BONES      = 16;
static const float LOD0_DIST      = 15.0f;
static const float LOD1_DIST      = 40.0f;
static const float LOD_HYSTERESIS = 2.0f;

// ── Ground level (must match airport.cpp GND) ──
static const float HUMAN_GND = -0.5f;  // same as GND in airport.cpp

// ── Bone indices ──
enum BoneID {
    BONE_HIPS = 0,
    BONE_SPINE,
    BONE_CHEST,
    BONE_HEAD,
    BONE_L_UPPER_ARM,
    BONE_L_FOREARM,
    BONE_L_HAND,
    BONE_R_UPPER_ARM,
    BONE_R_FOREARM,
    BONE_R_HAND,
    BONE_L_UPPER_LEG,
    BONE_L_LOWER_LEG,
    BONE_L_FOOT,
    BONE_R_UPPER_LEG,
    BONE_R_LOWER_LEG,
    BONE_R_FOOT     // == 15, but we use 15 bones (0..14)
};
// Note: BONE_R_FOOT == 15 but we actually use indices 0..14 = 15 bones.
// The enum gives us 16 values; we use 15 bones (HIPS through R_LOWER_LEG)
// and treat R_FOOT as an endpoint.

// ── Human behavioral states ──
enum HumanState {
    HSTATE_IDLE,
    HSTATE_WALK,
    HSTATE_SIT_IDLE,
    HSTATE_SIT_TALK,
    HSTATE_STAND_UP,     // transition from sitting to walking
    HSTATE_SIT_DOWN      // transition from walking back to sitting
};

// ── Human role (fixed at spawn) ──
enum HumanRole {
    ROLE_WALKER,
    ROLE_SITTER
};

// ── Single bone ──
struct HumanBone {
    int       parent;       // -1 for root
    float     length;       // bone length in world units
    glm::vec3 bindOffset;   // local offset from parent joint
    float     localAngleX;  // current animated pitch (degrees)
    float     localAngleY;  // current animated yaw   (degrees)
    float     localAngleZ;  // current animated roll  (degrees)
};

// ── Waypoint for walking ──
struct Waypoint {
    float x, z;
};

// ── Single human instance ──
struct HumanInstance {
    // Transform
    glm::vec3 position;     // world position of hips
    float     yaw;          // facing direction (degrees)
    float     heightScale;  // 0.9 – 1.1 for variety

    // State
    HumanState state;
    HumanRole  role;
    float      stateTimer;     // time in current state
    float      animTime;       // total animation accumulator

    // LOD
    int   lodLevel;            // 0, 1, or 2
    float lodBlendTimer;       // for smooth transitions

    // Walking
    Waypoint waypoints[8];
    int      numWaypoints;
    int      currentWP;        // index into waypoints
    float    walkSpeed;        // units/sec

    // Sitting
    glm::vec3 seatPos;         // position of the assigned chair
    float     seatYaw;         // facing direction when sitting

    // Appearance variety
    glm::vec3 shirtColor;
    glm::vec3 pantsColor;
    glm::vec3 skinTone;

    // Skeleton
    HumanBone bones[NUM_BONES];
    glm::mat4 worldMatrices[NUM_BONES]; // computed each frame

    // Sit-stand transition
    float     standUpProgress; // 0..1 for stand-up animation
};

// ── Public API ──
void initHumans();
void updateHumans(float dt, glm::vec3 camPos);
void drawHumans(Shader& shader);
void toggleHumansStandUp();
