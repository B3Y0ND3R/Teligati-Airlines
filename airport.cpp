#define _CRT_SECURE_NO_WARNINGS
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include "airplane.h"
#include "airport.h"
#include "humans.h"
#include "tree.h"
#include "stb_image.h"
#include <ctime>
using namespace std;

extern unsigned int texClock;

static const float GND = -0.5f;

// Door slide state – defined in main.cpp
extern float frontDoorSlide;
extern float backDoorSlide;  


void airportFillTerminalInteriorPointLightPositions(glm::vec3 out[NR_TERMINAL_INTERIOR_POINT_LIGHTS])
{
    const float cx  = 26.5f, bD = 28.0f, WT = 0.26f, bH = 5.0f;
    float fX = cx - bD * 0.5f, bkX = cx + bD * 0.5f;
    float bodyFX = fX + WT, bodyBX = bkX - WT;

    const float zoneSecX = 22.00f, zoneLobX = 32.00f;
    const float ceilBulbY = GND + bH - 0.38f;
    const float zR[3] = {-9.0f, 0.0f, 9.0f};
    float xZoneLo[3] = { bodyFX + 0.50f, zoneSecX + 0.35f, zoneLobX + 0.35f };
    float xZoneHi[3] = { zoneSecX - 0.35f, zoneLobX - 0.35f, bodyBX - 0.50f };
    int k = 0;
    for (int zone = 0; zone < 3; zone++) {
        float xS = xZoneLo[zone], xE = xZoneHi[zone];
        float m = (xE - xS) * 0.20f;
        float xa = xS + m;
        float xb = xE - m;
        for (int zi = 0; zi < 3; zi++) {
            out[k++] = glm::vec3(xa, ceilBulbY, zR[zi]);
            out[k++] = glm::vec3(xb, ceilBulbY, zR[zi]);
        }
    }
    //washroom
    {
        float wrZ0 = 10.50f, wrZ1 = 14.50f;
        float wrX0 = zoneLobX + 0.20f;
        float wrX1 = bodyBX - 0.20f;
        float wrXmid = (wrX0 + wrX1) * 0.5f;
        float menCX = (wrX0 + wrXmid) * 0.5f;
        float womCX = (wrXmid + wrX1) * 0.5f;
        float wrCZ = (wrZ0 + wrZ1) * 0.5f;
        out[k++] = glm::vec3(menCX, ceilBulbY, wrCZ);
        out[k++] = glm::vec3(womCX, ceilBulbY, wrCZ);
    }
}

static void drawPendantGlobeSphere(Shader& shader, glm::mat4 const& I,
                              float px, float py, float pz, float radius,
                              unsigned int texID, glm::vec3 const& tint,
                              glm::vec3 const& emissive, float alpha,
                              glm::vec2 const& texScale)
{
    int mode = (texMode > 0) ? texMode : 2;
    shader.use();
    shader.setInt("uvUseRemap", 0);
    shader.setInt("texMode", mode);
    shader.setInt("texUnit", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  tint * 0.40f);
    shader.setVec3("material.diffuse",  tint);
    shader.setVec3("material.specular", glm::vec3(0.88f));
    shader.setFloat("material.shininess", 112.0f);
    shader.setVec3("material.emissive", emissive);
    shader.setFloat("alpha", alpha);
    shader.setVec2("texScale", texScale);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texID);
    if (alpha < 0.999f) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    glm::mat4 m = glm::translate(I, glm::vec3(px, py, pz));
    m = glm::scale(m, glm::vec3(radius * 2.0f));
    shader.setMat4("model", m);
    glBindVertexArray(sphereTexVAO);
    glDrawElements(GL_TRIANGLES, sphereTexIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
    if (alpha < 0.999f)
        glDisable(GL_BLEND);
}

static void drawFilamentCoil(Shader& shader, glm::mat4 const& I,
                             float px, float py, float pz, glm::vec3 const& em)
{

    const float rW = 0.022f;
    const float hW = 0.042f;
    shader.use();
    shader.setInt("texMode", 0);
    shader.setBool("useObjectColor", false);
    shader.setVec3("material.ambient",  em * 0.5f);
    shader.setVec3("material.diffuse",  em);
    shader.setVec3("material.specular", glm::vec3(0.35f));
    shader.setFloat("material.shininess", 16.0f);
    shader.setVec3("material.emissive", em * 2.4f);
    shader.setFloat("alpha", 1.0f);
    drawCylinder(shader, I, px, py, pz, 0,0,0, rW * 2.0f, hW, rW * 2.0f);
    drawCylinder(shader, I, px, py, pz, 0,0,90, rW * 1.6f, hW * 0.72f, rW * 1.6f);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
}


static void drawBulbHotCore(Shader& shader, glm::mat4 const& I, float px, float py, float pz,
                            glm::vec3 const& col)
{
    shader.use();
    shader.setBool("useObjectColor", true);
    shader.setVec3("objectColor", col);
    shader.setFloat("alpha", 1.0f);
    glm::mat4 m = glm::translate(I, glm::vec3(px, py, pz));
    m = glm::scale(m, glm::vec3(0.028f));
    shader.setMat4("model", m);
    drawCube(shader, m);
    shader.setBool("useObjectColor", false);
}

static void drawCeilingWithHole(Shader& shader, glm::mat4 const& I,
    float cx, float cy, float cz, float widthX, float heightY, float depthZ,
    unsigned int tex, glm::vec3 col, float sh, float ts,
    float hx, float hz, float hw, float hd)
{
    float xMin = cx - widthX * 0.5f;
    float xMax = cx + widthX * 0.5f;
    float zMin = cz - depthZ * 0.5f;
    float zMax = cz + depthZ * 0.5f;

    float hXMin = hx - hw * 0.5f;
    float hXMax = hx + hw * 0.5f;
    float hZMin = hz - hd * 0.5f;
    float hZMax = hz + hd * 0.5f;

    if (hXMin > xMin) {
        float w = hXMin - xMin;
        drawCubeTextured(shader, I, xMin + w * 0.5f, cy, cz, 0,0,0,
                         w, heightY, depthZ, tex, col, 2, sh, glm::vec2(w/ts, depthZ/ts));
    }
    if (xMax > hXMax) {
        float w = xMax - hXMax;
        drawCubeTextured(shader, I, hXMax + w * 0.5f, cy, cz, 0,0,0,
                         w, heightY, depthZ, tex, col, 2, sh, glm::vec2(w/ts, depthZ/ts));
    }
    if (hZMin > zMin) {
        float d = hZMin - zMin;
        float mw = hXMax - hXMin;
        drawCubeTextured(shader, I, hx, cy, zMin + d * 0.5f, 0,0,0,
                         mw, heightY, d, tex, col, 2, sh, glm::vec2(mw/ts, d/ts));
    }
    if (zMax > hZMax) {
        float d = zMax - hZMax;
        float mw = hXMax - hXMin;
        drawCubeTextured(shader, I, hx, cy, hZMax + d * 0.5f, 0,0,0,
                         mw, heightY, d, tex, col, 2, sh, glm::vec2(mw/ts, d/ts));
    }
}static void drawHelicopter(Shader& shader, glm::mat4 const& I, float baseX, float baseY, float baseZ, float yaw)
{
    glm::mat4 B = glm::translate(I, glm::vec3(baseX, baseY, baseZ));
    B = glm::rotate(B, glm::radians(yaw), glm::vec3(0,1,0));

    glm::vec3 cBody   = {0.05f, 0.08f, 0.18f};
    glm::vec3 cStripe = {0.85f, 0.15f, 0.10f};
    glm::vec3 cGlass  = {0.15f, 0.50f, 0.75f};
    glm::vec3 cInt    = {0.25f, 0.23f, 0.21f};
    glm::vec3 cDash   = {0.06f, 0.06f, 0.08f};
    glm::vec3 cMetal  = {0.85f, 0.85f, 0.90f};
    glm::vec3 cNose   = {0.10f, 0.12f, 0.22f};
    glm::vec3 cWhite  = {0.92f, 0.92f, 0.94f};
    glm::vec3 cSeat   = {0.20f, 0.18f, 0.16f};
    glm::vec3 cScreen = {0.10f, 0.80f, 0.30f};
    glm::vec3 cScrBl  = {0.15f, 0.40f, 0.90f};
    glm::vec3 cScrAmb = {0.90f, 0.60f, 0.10f};
    glm::vec3 cRubber = {0.08f, 0.08f, 0.08f};

    // ═══════════ LANDING SKIDS ═══════════
    for (int s : {-1, 1}) {
        drawCylinderTextured(shader, B, 0.0f, 0.06f, s*1.10f, 0,0,90.0f, 0.05f, 4.2f, 0.05f, texHeliSkid, cMetal, 2, 64.0f, glm::vec2(8.0f, 1.0f));
        drawCylinderTextured(shader, B,-1.8f, 0.06f, s*1.10f, 0,0,0, 0.06f, 0.06f, 0.06f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B, 1.8f, 0.06f, s*1.10f, 0,0,0, 0.06f, 0.06f, 0.06f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B,-0.9f, 0.38f, s*0.58f, s*10.0f,0, 6.0f, 0.032f, 0.72f, 0.032f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B, 0.9f, 0.38f, s*0.58f, s*10.0f,0,-6.0f, 0.032f, 0.72f, 0.032f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B,-0.9f, 0.56f, s*0.54f, 90.0f,0,0, 0.028f, s*0.56f, 0.028f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B, 0.9f, 0.56f, s*0.54f, 90.0f,0,0, 0.028f, s*0.56f, 0.028f, texHeliSkid, cMetal);
    }

    // ═══════════ FUSELAGE ═══════════
    // Main tube sections using NoCaps to keep interior open
    drawCylinderNoCapsTextured(shader, B, -0.805f, 1.20f, 0.0f, 0,0,90.0f, 1.96f, 1.19f, 1.96f, texHeliBody, cBody, 32.0f, glm::vec2(4.0f, 2.0f));
    drawCylinderNoCapsTextured(shader, B, 0.75f, 1.20f, 0.0f, 0,0,90.0f, 1.96f, 0.60f, 1.96f, texHeliBody, cBody, 32.0f, glm::vec2(2.0f, 1.5f));
    
    // Roof and Floor panels
    drawCubeTextured(shader, B, 0.12f, 1.95f, 0.0f, 0,0,0, 0.72f, 0.46f, 1.96f, texHeliBody, cBody, 2, 32.0f, glm::vec2(1.0f));
    drawCubeTextured(shader, B, 0.12f, 0.35f, 0.0f, 0,0,0, 0.72f, 0.26f, 1.86f, texHeliBody, cBody, 2, 32.0f, glm::vec2(1.0f));

    // Caps
    drawHalfSphereTextured(shader, B, 1.05f, 1.20f, 0.0f, 0,0,-90.0f, 1.96f, 2.40f, 1.96f, texHeliBody, cBody);

    // Livery stripes
    for (int s : {-1, 1}) {
        drawCubeTextured(shader, B, 0.0f, 0.95f, s*0.96f, 0,0,0, 2.90f, 0.05f, 0.04f, texHeliBody, cStripe, 2, 16.0f, glm::vec2(5.0f, 1.0f));
        drawCubeTextured(shader, B,-1.45f, 0.95f, s*0.62f, 0,-s*45.0f,0, 0.80f, 0.05f, 0.04f, texHeliBody, cStripe, 2, 16.0f, glm::vec2(2.0f, 1.0f));
    }

    // ═══════════ COCKPIT WINDSHIELD ═══════════
    glDepthMask(GL_FALSE);
    drawHalfSphereTextured(shader, B,-1.40f, 1.20f, 0.0f, 0,0,90.0f, 1.96f, 1.60f, 1.96f, texHeliBody, cGlass, 32.0f, glm::vec2(1.0f), 0.35f);
    glDepthMask(GL_TRUE);
    
    drawCylinderTextured(shader, B,-1.90f, 1.25f, 0.0f, 0,0,-18.0f, 0.02f, 0.80f, 0.02f, texHeliSkid, cMetal);
    drawCubeTextured(shader, B,-1.55f, 1.76f, 0.0f, 0,0,-45.0f, 0.22f, 0.03f, 1.50f, texHeliBody, cNose);
    drawCubeTextured(shader, B,-1.84f, 0.90f, 0.0f, 0,0,0, 0.05f, 0.05f, 1.15f, texHeliBody, cNose);

    // ═══════════ SIDE DOORS ═══════════
    for (int s : {-1, 1}) {
        float zw = s * 0.98f;
        drawCubeTextured(shader, B, 0.12f, 1.70f, zw-s*0.06f, 0,0,0, 2.45f, 0.03f, 0.03f, texHeliBody, cBody);
        drawCubeTextured(shader, B, 0.12f, 1.10f, zw, 0,0,0, 2.45f, 0.03f, 0.04f, texHeliBody, cBody);

        for (float px : {-0.90f, 0.85f})
            drawCubeTextured(shader, B, px, 1.40f, zw-s*0.02f, 0,0,0, 0.04f, 0.60f, 0.04f, texHeliBody, cNose);

        glDepthMask(GL_FALSE);
        drawGlassPanel(shader, B, -0.55f, 1.40f, zw, 0,0,0,
                               0.65f, 0.58f, 0.02f, texHeliBody, cGlass, 0.35f);
        drawGlassPanel(shader, B, 0.65f, 1.40f, zw, 0,0,0,
                               0.35f, 0.58f, 0.02f, texHeliBody, cGlass, 0.35f);
        glDepthMask(GL_TRUE);

        float doorOffset = 0.65f * heliDoorAngle;
        drawCubeTextured(shader, B,-0.22f + doorOffset, 1.40f, s*0.96f, 0,0,0, 0.10f, 0.60f, 0.06f, texHeliBody, cNose);
        drawCubeTextured(shader, B, 0.47f + doorOffset, 1.40f, s*0.96f, 0,0,0, 0.10f, 0.60f, 0.06f, texHeliBody, cNose);
        
        glDepthMask(GL_FALSE);
        drawGlassPanel(shader, B, 0.125f + doorOffset, 1.40f, s*0.95f, 0,0,0,
                               0.72f, 0.58f, 0.02f, texHeliBody, cGlass, 0.35f);
        glDepthMask(GL_TRUE);

        drawCubeTextured(shader, B, 0.125f + doorOffset, 0.80f, s*0.94f, 0,0,0, 0.74f, 0.58f, 0.04f, texHeliBody, cBody);
        drawCubeTextured(shader, B, 0.12f + doorOffset, 1.72f, zw-s*0.02f, 0,0,0, 0.70f, 0.02f, 0.02f, texHeliSkid, cMetal);
        drawCubeTextured(shader, B, 0.12f + doorOffset, 0.48f, zw+s*0.01f, 0,0,0, 0.70f, 0.02f, 0.02f, texHeliSkid, cMetal);
        drawCubeTextured(shader, B,-0.16f + doorOffset, 1.15f, zw+s*0.04f, 0,0,0, 0.10f, 0.02f, 0.02f, texHeliSkid, cMetal);
        drawCylinderTextured(shader, B,-0.16f + doorOffset, 1.15f, zw+s*0.06f, 0,0,0, 0.01f, 0.08f, 0.01f, texHeliSkid, cMetal);
    }

    // ═══════════ TAIL BOOM ═══════════
    drawCylinderTextured(shader, B, 2.30f, 1.48f, 0.0f, 0,0,90.0f, 0.48f, 1.60f, 0.48f, texHeliBody, cBody, 2, 32.0f, glm::vec2(6.0f, 2.0f));
    drawCylinderTextured(shader, B, 3.50f, 1.54f, 0.0f, 0,0,90.0f, 0.26f, 1.4f, 0.26f, texHeliBody, cBody, 2, 32.0f, glm::vec2(4.0f, 1.5f));
    drawCylinderTextured(shader, B, 4.70f, 1.57f, 0.0f, 0,0,90.0f, 0.18f, 1.2f, 0.18f, texHeliBody, cBody, 2, 32.0f, glm::vec2(3.0f, 1.2f));
    drawCubeTextured(shader, B, 3.8f, 1.72f, 0.0f, 0,0,0, 2.4f, 0.03f, 0.03f, texHeliBody, cStripe);
    drawHalfSphereTextured(shader, B, 5.28f, 1.57f, 0.0f, 0,-90.0f,0, 0.17f, 0.17f, 0.17f, texHeliBody, cBody);

    drawCubeTextured(shader, B, 5.0f, 2.08f, 0.0f, 0,0,-12.0f, 0.05f, 1.0f, 0.55f, texHeliBody, cBody);
    drawTriPrism(shader, B, 5.0f, 2.65f, 0.0f, 0,0,-12.0f, 0.28f, 0.55f, 0.05f, cBody);
    drawCubeTextured(shader, B, 5.0f, 1.58f, 0.0f, 0,0,0, 0.50f, 0.05f, 1.9f, texHeliBody, cBody);
    for (int s : {-1, 1}) {
        drawTriPrism(shader, B, 5.0f, 1.58f, s*1.10f, s*90.0f,0,0, 0.24f, 0.05f, 0.50f, cBody);
        drawCubeTextured(shader, B, 5.0f, 1.72f, s*0.94f, 0,0,0, 0.05f, 0.32f, 0.05f, texHeliBody, cBody);
    }

    // ═══════════ TAIL ROTOR ═══════════
    drawCylinderTextured(shader, B, 5.10f, 2.38f, 0.14f, 90.0f,0,0, 0.06f, 0.20f, 0.06f, texHeliSkid, cMetal);
    drawCylinderTextured(shader, B, 5.10f, 2.38f, 0.28f, 0,0,0, 0.10f, 0.04f, 0.10f, texHeliSkid, cMetal);
    for (int b = 0; b < 3; b++)
        drawCubeTextured(shader, B, 5.10f, 2.38f, 0.32f, 0,0, b*120.0f + heliTurbineRot*5.0f, 0.85f, 0.05f, 0.02f, texHeliRotor, cBody, 2, 32.0f, glm::vec2(1.0f));

    // ═══════════ MAIN ROTOR ═══════════
    drawCylinderTextured(shader, B, 0.0f, 2.10f, 0.0f, 0,0,0, 0.09f, 0.60f, 0.09f, texHeliSkid, cMetal);
    drawCylinderTextured(shader, B, 0.0f, 2.30f, 0.0f, 0,0,0, 0.06f, 0.06f, 0.06f, texHeliSkid, cMetal);
    drawCylinderTextured(shader, B, 0.0f, 2.36f, 0.0f, 0,0,0, 0.24f, 0.06f, 0.24f, texHeliSkid, cMetal);
    drawDisc(shader, B, 0.0f, 2.42f, 0.0f, 0.22f, cMetal);
    for (int b = 0; b < 5; b++) {
        float a = b * 72.0f + heliTurbineRot;
        drawCubeTextured(shader, B, 0.0f, 2.40f, 0.0f, 0, a, 0, 7.5f, 0.025f, 0.26f, texHeliRotor, cBody, 2, 32.0f, glm::vec2(5.0f, 1.0f));
        drawCubeTextured(shader, B, 0.0f, 2.40f, 0.0f, 0, a, 0, 7.8f, 0.02f, 0.18f, texHeliRotor, cStripe, 2, 16.0f, glm::vec2(5.0f, 1.0f));
    }

    // ═══════════ HIGH-FIDELITY COCKPIT INTERIOR ═══════════

    // === Cabin Floor with metal texture ===
    drawCubeTextured(shader, B, 0.0f, 0.62f, 0.0f, 0,0,0, 2.8f, 0.04f, 1.6f, texMetalFrame, cInt, 2, 8.0f, glm::vec2(3.0f, 2.0f));

    // === Main Instrument Panel Frame ===
    drawCubeTextured(shader, B,-1.20f, 1.20f, 0.0f, 0,0,0, 0.04f, 0.38f, 1.50f, texMetalFrame, cDash, 2, 32.0f, glm::vec2(2.0f));
    // Removed diagonal beam (line 343)
    drawCubeColored(shader, B, -1.14f, 1.36f, 0.0f, 0,0,0,
                               0.04f, 0.08f, 1.46f, cDash, 1.0f, 16.0f, 0.1f);

    // === MFD Pilot Screen (left) – Thin cube flat on panel ===
    shader.setVec3("material.emissive", glm::vec3(0.50f));
    drawCubeTextured(shader, B, -1.18f, 1.25f, 0.40f, 0,0,0, 0.005f, 0.24f, 0.32f, texHeliMFD, cWhite, 1, 4.0f, glm::vec2(1.0f));
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    drawCubeColored(shader, B,-1.22f, 1.25f, 0.40f, 0,0,0, 0.01f, 0.26f, 0.34f, cDash, 1.0f, 16.0f, 0.1f);
 
    // === MFD Copilot Screen (right) – Thin cube flat on panel ===
    shader.setVec3("material.emissive", glm::vec3(0.50f));
    drawCubeTextured(shader, B, -1.18f, 1.25f,-0.40f, 0,0,0, 0.005f, 0.24f, 0.32f, texHeliMFD, cWhite, 1, 4.0f, glm::vec2(1.0f));
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    drawCubeColored(shader, B,-1.22f, 1.25f,-0.40f, 0,0,0, 0.01f, 0.26f, 0.34f, cDash, 1.0f, 16.0f, 0.1f);
 
    // === Center Radar/Systems Display – Thin cube flat on panel ===
    shader.setVec3("material.emissive", glm::vec3(0.40f, 0.45f, 0.50f));
    drawCubeTextured(shader, B, -1.18f, 1.20f, 0.0f, 0,0,0, 0.005f, 0.20f, 0.24f, texHeliRadar, cWhite, 1, 4.0f, glm::vec2(1.0f));
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    drawCubeColored(shader, B,-1.22f, 1.20f, 0.0f, 0,0,0, 0.01f, 0.22f, 0.26f, cDash, 1.0f, 16.0f, 0.1f);

    // === Analog Gauge Cluster Row ===
    for (int g = 0; g < 6; g++) {
        float gz2 = -0.50f + g * 0.20f;
        drawCylinder(shader, B,-1.23f, 1.05f, gz2, 90.0f,0,0, 0.06f, 0.012f, 0.06f);
        glm::vec3 gCol = (g%3 == 0) ? cScreen : (g%3 == 1) ? cScrBl : cScrAmb;
        shader.setVec3("material.emissive", gCol * 0.35f);
        drawCylinder(shader, B,-1.23f, 1.05f, gz2, 90.0f,0,0, 0.046f, 0.013f, 0.046f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
    }

    // === Warning/Status lights (engine, rotor, fuel) ===
    for (int i = 0; i < 5; i++) {
        float lz2 = -0.32f + i * 0.16f;
        glm::vec3 lc2 = (i == 2) ? glm::vec3(1.0f, 0.2f, 0.0f) : glm::vec3(0.2f, 1.0f, 0.2f);
        shader.setVec3("material.emissive", lc2 * 0.8f);
        drawCubeColored(shader, B,-1.22f, 0.90f, lz2, 0,0,0, 0.015f, 0.02f, 0.04f, lc2, 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
    }

    // === Dual Steering Sticks on a Shared Center Block ===
    {
        // Shared wide base block
        drawCubeColored(shader, B, -0.62f, 0.68f, 0.0f, 0,0,0, 0.22f, 0.12f, 1.10f, cDash, 1.0f, 16.0f, 0.1f);
        
        for (float sz : {-0.12f, 0.12f}) { // Mounted together on center console
            drawCubeTextured(shader, B,-0.62f, 0.88f, sz, -12.0f,0,0, 0.045f, 0.36f, 0.045f, texMetalFrame, cMetal, 2, 4.0f, glm::vec2(0.2f, 1.0f));
            drawCubeTextured(shader, B,-0.60f, 1.07f, sz, 0,0,0, 0.060f, 0.060f, 0.28f, texMetalFrame, cMetal, 2, 4.0f, glm::vec2(0.5f));
            for (int g : {-1, 1})
                drawCubeColored(shader, B,-0.60f, 1.07f, sz + g*0.14f, 0,0,0, 0.065f, 0.065f, 0.08f, cRubber, 1.0f, 4.0f, 0.02f);
        }
    }

    // === Center Pedestal Console Cleanup ===
    drawCubeTextured(shader, B,-0.50f, 0.80f, 0.0f, 0,0,0, 0.50f, 0.32f, 0.30f, texDarkPlastic, cDash, 2, 8.0f, glm::vec2(1.0f));
    drawCylinder(shader, B,-0.34f, 0.99f, 0.0f, 0,0,0, 0.04f, 0.04f, 0.04f);
    // Removed red-green cubes and levers (lines 405-410)
    for (int k = 0; k < 3; k++)
        drawCylinder(shader, B,-0.58f, 0.88f, -0.10f + k*0.10f, 0,0,0, 0.025f, 0.015f, 0.025f);

    // === Overhead Systems/Emergency Panel ===
    drawCubeTextured(shader, B,-0.20f, 1.74f, 0.0f, 0,0,0, 1.30f, 0.03f, 0.90f, texDarkPlastic, cDash, 2, 4.0f, glm::vec2(2.0f, 1.0f));
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 8; c++) {
            float swr = -0.80f + r * 0.38f;
            float swc = -0.34f + c * 0.10f;
            glm::vec3 swColor = ((r + c) % 3 == 0) ? glm::vec3(0.9f,0.9f,0.9f) : glm::vec3(0.3f,0.3f,0.3f);
            drawCubeColored(shader, B, swr, 1.77f, swc, 0,0,0, 0.028f, 0.020f, 0.032f, swColor, 1.0f, 8.0f, 0.1f);
        }

    // === Pilot Headset on hook ===
    drawCylinder(shader, B,-0.90f, 1.55f,-0.76f, 0.0f,0,90.0f, 0.06f, 0.28f, 0.06f);
    drawCylinder(shader, B,-0.90f, 1.55f,-0.68f, 90.0f,0,0, 0.06f, 0.20f, 0.06f);
    drawCylinder(shader, B,-0.90f, 1.55f,-0.94f, 90.0f,0,0, 0.06f, 0.20f, 0.06f);

    // Interior fully instrumented - no placeholders needed

    // ═══════════ SEATS ═══════════
    for (int s : {-1, 1}) {
        float sz = s * 0.36f;
        drawCubeTextured(shader, B, -0.42f, 0.68f, sz, 0,0,0, 0.50f, 0.05f, 0.50f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(2.0f));
        drawHalfSphere(shader, B,-0.42f, 0.72f, sz, 180.0f,0,0, 0.22f, 0.04f, 0.22f, cSeat);
        drawCubeTextured(shader, B, -0.18f, 1.04f, sz, 0.0f,0,0, 0.05f, 0.68f, 0.46f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(1.0f, 2.0f));
        drawCubeTextured(shader, B, -0.18f, 1.44f, sz, 0.0f,0,0, 0.04f, 0.12f, 0.24f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(1.0f));
        drawCubeTextured(shader, B, -0.42f, 0.84f, sz+s*0.24f, 0,0,0, 0.38f, 0.035f, 0.04f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(1.0f));
    }
    // Rear passenger bench (3-seat)
    drawCubeTextured(shader, B, 0.80f, 0.68f, 0.0f, 0,0,0, 0.52f, 0.05f, 1.50f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(2.0f, 4.0f));
    drawCubeTextured(shader, B, 1.02f, 1.04f, 0.0f, 0.0f,0,0, 0.05f, 0.68f, 1.50f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(1.0f, 4.0f));
    for (float pz : {-0.50f, 0.0f, 0.50f})
        drawCubeTextured(shader, B, 1.04f, 1.44f, pz, 0.0f,0,0, 0.04f, 0.12f, 0.24f, texChairFabric, cSeat, 2, 8.0f, glm::vec2(1.0f));
}







void drawRunway(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 asphalt  = {0.20f, 0.20f, 0.20f};
    glm::vec3 concrete = {0.58f, 0.57f, 0.55f};
    glm::vec3 white    = {1.00f, 1.00f, 1.00f};
    glm::vec3 yellow   = {0.92f, 0.80f, 0.00f};
    glm::vec3 red      = {0.90f, 0.10f, 0.10f};
    glm::vec3 green    = {0.10f, 0.88f, 0.15f};
    glm::vec3 dkGrey   = {0.25f, 0.25f, 0.25f};

    const float SH_ASP  = 1.0f,  SP_ASP  = 0.02f;
    const float SH_CONC = 4.0f,  SP_CONC = 0.05f;
    const float SH_MRK  = 4.0f,  SP_MRK  = 0.08f;

    float ry = GND + 0.02f, rL = 80.0f, rW = 10.0f;

    //runway
    drawCubeTextured(shader, I, 0, ry, 0, 0,0,0, rW, 0.04f, rL, texRunway, asphalt, 2, SH_ASP, glm::vec2(rW/4.0f, rL/4.0f));

    for (int s : {-1, 1}) {
        drawCubeTextured(shader, I, 0, GND+0.01f, s*(rL/2+3.0f), 0,0,0,
                        rW+4.0f, 0.03f, 6.0f, texConcrete, concrete, 2, SH_CONC, glm::vec2((rW+4.0f)/2.0f, 3.0f));
        drawCubeTextured(shader, I, s*(rW/2+2.0f), GND+0.01f, 0, 0,0,0,
                        4.0f, 0.03f, rL, texConcrete, concrete, 2, SH_CONC, glm::vec2(1.0f, 20.0f));
        drawCubeColored(shader, I, s*(rW/2-0.2f), ry+0.03f, 0, 0,0,0,
                        0.15f, 0.01f, rL-2.0f, white, 1.0f, SH_MRK, SP_MRK);
        float lZ = s*(rL/2+0.2f);
        glm::vec3 lc = (s==-1) ? green : red;
        for (int lx=-2; lx<=2; lx++) {
            drawCubeColored(shader, I, lx*2.0f, GND+0.25f, lZ, 0,0,0,
                            0.08f, 0.5f, 0.08f, dkGrey, 1.0f, 4.0f, 0.1f);
            drawCubeColored(shader, I, lx*2.0f, GND+0.52f, lZ, 0,0,0,
                            0.20f, 0.12f, 0.10f, lc, 1.0f, 4.0f, 0.1f);
        }
    }

    float dashLen = 2.5f, dashStep = 5.5f;
    for (int i=-7; i<=7; i++)
        drawCubeColored(shader, I, 0, ry+0.03f, i*dashStep, 0,0,0,
                        0.12f, 0.01f, dashLen, white, 1.0f, SH_MRK, SP_MRK);

    for (int s : {-1, 1}) {
        float z0 = s*(rL/2-4.5f);
        for (int b : {-2,-1,1,2})
            drawCubeColored(shader, I, b*1.5f, ry+0.03f, z0, 0,0,0,
                            0.5f, 0.01f, 4.5f, white, 1.0f, SH_MRK, SP_MRK);
        for (int row=1; row<=3; row++) {
            float z = s*(rL/2-12.0f-row*4.5f);
            for (int sx : {-1,1})
                drawCubeColored(shader, I, sx*3.5f, ry+0.03f, z, 0,0,0,
                                1.2f, 0.01f, 2.0f, white, 1.0f, SH_MRK, SP_MRK);
        }
    }

    drawCubeTextured(shader, I, rW/2+3.5f, ry, 0, 0,0,0,
                    7.0f, 0.04f, 5.0f, texRunway, asphalt, 2, SH_ASP, glm::vec2(1.75f, 1.25f));
    for (int i=0; i<4; i++)
        drawCubeColored(shader, I, rW/2+1.0f+i*2.0f, ry+0.03f, 0, 0,0,0,
                        1.2f, 0.01f, 0.12f, yellow, 1.0f, SH_MRK, SP_MRK);

    //terminal concrete 
    drawCubeTextured(shader, I, 24.0f, GND+0.01f, 0.0f, 0,0,0,
                    30.0f, 0.03f, 34.0f, texConcrete, concrete, 2, SH_CONC, glm::vec2(7.5f, 8.5f));

    drawCubeTextured(shader, I, 12.25f, GND+0.01f, -21.0f, 0,0,0,
                    5.5f, 0.03f, 12.0f, texConcrete, concrete, 2, SH_CONC, glm::vec2(2.75f, 3.0f));
    //apron
    drawCubeColored(shader, I, 14.0f, GND+0.038f, 0, 0,0,0,
                    0.12f, 0.01f, 30.0f, yellow, 1.0f, SH_MRK, SP_MRK);
    for (int i : {-1,1})
        drawCubeColored(shader, I, 14.0f, GND+0.038f, i*9.0f, 0,0,0,
                        0.12f, 0.01f, 6.0f, yellow, 1.0f, SH_MRK, SP_MRK);
    for (int b : {-1,1})
        drawCubeColored(shader, I, rW/2+0.4f, ry+0.03f, b*0.4f, 0,0,0,
                        0.15f, 0.01f, 5.1f, yellow, 1.0f, SH_MRK, SP_MRK);

    // Runway edge lamp posts — 4 per side, concrete-textured shaft, emissive circular lens
    glm::vec3 rLampBaseCol = glm::vec3(0.28f, 0.28f, 0.30f);
    glm::vec3 rWarmGlow    = glm::vec3(1.00f, 0.92f, 0.62f);
    float runwayLampZ[]    = { -35.0f, -15.0f, 5.0f, 25.0f };
    for (int side : {-1, 1}) {
        float lpX = side * 8.0f;
        for (int ri = 0; ri < 4; ri++) {
            float lpZ = runwayLampZ[ri];
            float curY = GND;

            // Base footing
            {   float h = 0.16f;
                drawCubeTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                 0.30f, h, 0.30f, texConcrete, rLampBaseCol, 2, SH_CONC,
                                 glm::vec2(0.3f, 0.15f));
                curY += h; }

            // Transition ring
            {   float h = 0.08f;
                shader.setInt("texMode", 0);
                shader.setBool("useObjectColor", false);
                shader.setVec3("material.diffuse",  rLampBaseCol);
                shader.setVec3("material.ambient",  rLampBaseCol * 0.3f);
                shader.setVec3("material.specular", glm::vec3(0.55f, 0.57f, 0.60f));
                shader.setFloat("material.shininess", 32.0f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                shader.setFloat("alpha", 1.0f);
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.10f, h, 0.10f);
                curY += h; }

            // Lower shaft
            {   float h = 2.10f;
                drawCylinderTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                     0.130f, h, 0.130f, texConcrete, rLampBaseCol, 2, SH_CONC,
                                     glm::vec2(0.4f, h * 0.5f));
                curY += h; }

            // Mid collar
            {   float h = 0.09f;
                shader.setInt("texMode", 0);
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.10f, h, 0.10f);
                curY += h; }

            // Upper shaft
            {   float h = 2.08f;
                drawCylinderTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                     0.096f, h, 0.096f, texConcrete, rLampBaseCol, 2, SH_CONC,
                                     glm::vec2(0.3f, h * 0.5f));
                curY += h; }

            // Top collar
            {   float h = 0.08f;
                shader.setInt("texMode", 0);
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.075f, h, 0.075f);
                curY += h; }

            // Arm along X axis towards center
            {   float armLen = 0.50f;
                float rotZ = (side == 1) ? -90.0f : 90.0f;
                float armCX = lpX - side * armLen * 0.5f;
                drawCylinder(shader, I, armCX, curY, lpZ, 0, 0, rotZ, 0.032f, armLen, 0.032f); }

            // Housing disc at arm tip
            float headX = lpX - side * 0.50f, headY = curY;
            {   float h = 0.07f;
                drawCylinder(shader, I, headX, headY - h*0.5f, lpZ, 0,0,0, 0.24f, h, 0.24f); }

            // Emissive circular lens
            shader.setVec3("material.emissive", rWarmGlow * 0.80f);
            {   float h = 0.015f;
                drawCylinder(shader, I, headX, headY - 0.07f - h*0.5f, lpZ, 0,0,0, 0.20f, h, 0.20f); }
            shader.setVec3("material.emissive", glm::vec3(0.0f));
        }
    }
}


void getCurrentTime(int& h, int& m, int& s) {
    std::time_t now = std::time(nullptr);
    std::tm* ltm = std::localtime(&now);
    if (ltm) {
        h = ltm->tm_hour;
        m = ltm->tm_min;
        s = ltm->tm_sec;
    } else {
        h = m = s = 0;
    }
}

void drawAnalogClock(Shader& shader, glm::mat4 parentTrans) {
    int h, m, s;
    getCurrentTime(h, m, s);
    h %= 12;

    float angleSec = s * 6.0f;
    float angleMin = (m * 60.0f + s) * 0.1f;
    float angleHour = (h * 3600.0f + m * 60.0f + s) / 120.0f;

    glm::mat4 I = glm::mat4(1.0f);
    glm::vec3 clockCenter = glm::vec3(31.90f, 3.2f, 0.0f);

    // Clock Face (clock.jpg)
    drawCubeTextured(shader, parentTrans, clockCenter.x, clockCenter.y, clockCenter.z, 0,0,0,
                     0.02f, 1.20f, 1.20f, texClock, glm::vec3(1.0f), 2, 32.0f, glm::vec2(1.0f));

    // Hands Pivot
    float handX = clockCenter.x - 0.02f; 
    
    auto drawHand = [&](float angle, float length, float thick, glm::vec3 col, float zOffset) {
        glm::mat4 mHand = glm::translate(parentTrans, glm::vec3(handX - zOffset, clockCenter.y, clockCenter.z));
        // Rotate around X axis (Y-Z plane). Clockwise is standard positive rotation Y -> Z (+X axis).
        mHand = glm::rotate(mHand, glm::radians(angle), glm::vec3(1, 0, 0));
        mHand = glm::translate(mHand, glm::vec3(0, length * 0.5f, 0));
        drawCubeColored(shader, mHand, 0, 0, 0, 0,0,0, 0.012f, length, thick, col, 1.0f, 16.0f, 0.1f);
    };

    drawHand(angleHour, 0.35f, 0.06f, glm::vec3(0.05f, 0.05f, 0.05f), 0.005f); // Hour
    drawHand(angleMin,  0.50f, 0.045f, glm::vec3(0.12f, 0.12f, 0.12f), 0.010f); // Minute
    drawHand(angleSec,  0.55f, 0.02f,  glm::vec3(0.9f, 0.1f, 0.1f),   0.015f); // Second
}

void drawTerminalBuilding(Shader& shader, float stallDoorAngle[6], float chairAngle[20])
{
    glm::mat4 I = glm::mat4(1.0f);

  
    glm::vec3 cwall  = {0.88f, 0.85f, 0.82f};
    glm::vec3 gframe = {0.13f, 0.13f, 0.16f};

    glm::vec3 glass  = {0.20f, 0.68f, 0.88f};
    glm::vec3 spand  = {0.70f, 0.68f, 0.66f};
    glm::vec3 col_c  = {0.63f, 0.61f, 0.59f};
    glm::vec3 accent = {0.10f, 0.35f, 0.68f};
    glm::vec3 roof_c = {0.40f, 0.42f, 0.46f};
    glm::vec3 steel  = {0.58f, 0.60f, 0.64f};
    glm::vec3 conc   = {0.60f, 0.58f, 0.56f};
    glm::vec3 signBg = {0.08f, 0.22f, 0.55f};
    glm::vec3 signFg = {0.95f, 0.95f, 0.98f};
    glm::vec3 sill_c = {0.68f, 0.66f, 0.64f};

    const float SH_WALL  = 8.0f,  SP_WALL  = 0.08f;
    const float SH_CONC  = 4.0f,  SP_CONC  = 0.06f;
    const float SH_FRAME = 12.0f, SP_FRAME = 0.18f;
    const float SH_GLASS = 96.0f, SP_GLASS = 0.28f;
    const float SH_STEEL = 32.0f, SP_STEEL = 0.40f;

  
    float cx  = 26.5f, cz = 0.0f;
    float bW  = 30.0f;  
    float bH  =  5.0f; 
    float bD  = 28.0f;  
    float WT  =  0.26f; 

    float fX  = cx - bD*0.5f;   
    float bkX = cx + bD*0.5f;   


    float bodyFX = fX  + WT;   
    float bodyBX = bkX - WT;  
    float bodyCX = (bodyFX + bodyBX) * 0.5f; 
    float bodyDX = bodyBX - bodyFX;           



    const float WIN_H = 0.82f;
    const float WIN_W = 1.40f;  

    float yBot = GND;                 
    float yS0  = GND + 0.40f;       
    float yH0  = yS0  + WIN_H;       
    float yS1  = yH0  + 0.80f;       
    float yH1  = yS1  + WIN_H;      
    float yS2  = yH1  + 0.76f;       
    float yH2  = yS2  + WIN_H;      
    float yTop = GND  + bH;        


    float rowY[3] = {(yS0+yH0)*0.5f, (yS1+yH1)*0.5f, (yS2+yH2)*0.5f};


    float yDoor = yBot + 0.20f;  


    const int NW = 12;
    float winZ[NW] = {-13.5f,-11.0f,-8.5f,-6.0f,-3.5f,-1.0f,
                        1.0f,  3.5f, 6.0f, 8.5f,11.0f,13.5f};
  
    bool isDoor[NW] = {false,false,false,false,false,true,
                        true, false,false,false,false,false};


    struct Pier { float zL, zR; };
    Pier piers[13] = {
        {-15.0f,-14.2f},{-12.8f,-11.7f},{-10.3f, -9.2f},
        { -7.8f, -6.7f},{ -5.3f, -4.2f},{ -2.8f, -1.7f},
        { -0.3f, +0.3f},{ +1.7f, +2.8f},{ +4.2f, +5.3f},
        { +6.7f, +7.8f},{ +9.2f,+10.3f},{+11.7f,+12.8f},
        {+14.2f,+15.0f}
    };
    const int NP = 13;


    auto hStrip = [&](float faceX, float inward, float stripY, float stripH,
                      unsigned int texID, float stripW = 0.0f, float tsYScale = 0.0f) {
        float cx_ = faceX + inward * WT * 0.5f;
        float w   = (stripW > 0.0f) ? stripW : bW;
        float tsV = (tsYScale > 0.0f) ? tsYScale : fmaxf(1.5f, stripH * 2.0f);
        drawCubeTextured(shader, I, cx_, stripY, cz, 0,0,0,
                        WT, stripH, w, texID, cwall, 2, SH_WALL, glm::vec2(w/2.0f, tsV));
    };


    auto hRowPiers = [&](float faceX, float inward,
                         float rowY0, float rowY1,
                         int row, unsigned int texID) {
        float h   = rowY1 - rowY0;
        float cY  = (rowY0 + rowY1) * 0.5f;
        float cx_ = faceX + inward * WT * 0.5f;
        for (int p = 0; p < NP; p++) {
            float pW = piers[p].zR - piers[p].zL;
            float pZ = (piers[p].zL + piers[p].zR) * 0.5f;

            drawCubeTextured(shader, I, cx_, cY, cz+pZ, 0,0,0,
                            WT, h, pW, texID, cwall, 2, SH_WALL, glm::vec2(pW/2.0f, h/2.0f));
        }
    };


    auto glassPane = [&](float faceX, float inward,
                         float wY, float wZ,
                         float wH, float wW, float alpha = 0.82f) {

        float cx_ = faceX + inward * WT * 0.5f;

        glDepthMask(GL_FALSE);
        drawGlassPanel(shader, I, cx_, wY, cz+wZ, 0,0,0,
                        WT * 0.70f, wH, wW, texHeliBody, glass, 0.35f);
        glDepthMask(GL_TRUE);

        float rt = 0.04f;
        float rx = faceX + inward * 0.07f;   
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);          

        drawCubeColored(shader, I, rx, wY+wH*0.5f+rt*0.5f, cz+wZ, 0,0,0,
                               0.06f, rt, wW+rt, gframe, 1.0f, SH_FRAME, SP_FRAME);

        drawCubeColored(shader, I, rx, wY-wH*0.5f-rt*0.5f, cz+wZ, 0,0,0,
                        0.06f, rt, wW+rt, gframe, 1.0f, SH_FRAME, SP_FRAME);

        drawCubeColored(shader, I, rx, wY, cz+wZ-wW*0.5f-rt*0.5f, 0,0,0,
                        0.06f, wH, rt, gframe, 1.0f, SH_FRAME, SP_FRAME);

        drawCubeColored(shader, I, rx, wY, cz+wZ+wW*0.5f+rt*0.5f, 0,0,0,
                        0.06f, wH, rt, gframe, 1.0f, SH_FRAME, SP_FRAME);
        glDisable(GL_POLYGON_OFFSET_FILL);
    };


    drawCubeTextured(shader, I, cx, GND+0.12f, cz, 0,0,0,
                    bD, 0.24f, bW, texConcrete, conc, 2, SH_CONC, glm::vec2(bD/4.0f, bW/4.0f));


    {
        float ibZ = bW - 2.0f*WT - 0.02f;
        float ibY = bH;
        float ibCY = GND + ibY * 0.5f;

        float holeX = 16.5f;
        float holeZ = 13.0f;
        float holeW = 5.5f;
        float holeD = 2.8f;

        drawCeilingWithHole(shader, I, bodyCX, GND+bH-0.10f, cz,
                            bodyDX - 0.02f, 0.18f, ibZ, texCeil, cwall, SH_WALL, 2.0f,
                            holeX, holeZ, holeW, holeD);

        drawCubeTextured(shader, I, bodyCX, GND+0.27f, cz, 0,0,0,
                        bodyDX - 0.02f, 0.08f, ibZ, texFloor, glm::vec3(1.0f), 2, SH_WALL,
                        glm::vec2(bodyDX/2.0f, ibZ/2.0f));

        {
            float cx_ = bodyFX + WT * 0.5f;

            {
                float hRow0 = yH0 - yS0;
                float cY0   = (yS0 + yH0) * 0.5f;
                for (int p = 0; p < NP; p++) {
                    if (p == 6) continue;
                    float pW = piers[p].zR - piers[p].zL;
                    float pZ = (piers[p].zL + piers[p].zR) * 0.5f;
                    drawCubeTextured(shader, I, cx_, cY0, cz + pZ, 0, 0, 0,
                                     WT, hRow0, pW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(pW / 2.0f, hRow0 / 2.0f));
                }
                const float doorHalf = 0.90f;
                const float winHalf  = WIN_W * 0.5f;
                float lLo = -1.0f - winHalf;
                float lHi = -doorHalf;
                float rLo = doorHalf;
                float rHi = 1.0f + winHalf;
                float lW = lHi - lLo;
                float rW = rHi - rLo;
                if (lW > 0.02f)
                    drawCubeTextured(shader, I, cx_, cY0, cz + (lLo + lHi) * 0.5f, 0, 0, 0,
                                     WT, hRow0, lW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(lW / 2.0f, hRow0 / 2.0f));
                if (rW > 0.02f)
                    drawCubeTextured(shader, I, cx_, cY0, cz + (rLo + rHi) * 0.5f, 0, 0, 0,
                                     WT, hRow0, rW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(rW / 2.0f, hRow0 / 2.0f));
            }
            hRowPiers(bodyFX, +1.0f, yS1, yH1, 1, texWall2);
            hRowPiers(bodyFX, +1.0f, yS2, yH2, 2, texWall2);

            hStrip(bodyFX, +1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, ibZ, (yS1-yH0)/2.0f);
            hStrip(bodyFX, +1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, ibZ, (yS2-yH1)/2.0f);
            hStrip(bodyFX, +1.0f, (yH2+yTop)*0.5f, yTop-yH2, texWall2, ibZ, (yTop-yH2)/2.0f);

            {
                float h  = yS0 - yBot;
                float cY = (yBot + yS0) * 0.5f;
                float w  = ibZ * 0.5f - 1.9f;  
                drawCubeTextured(shader, I, cx_, cY,
                                 cz + (-ibZ*0.5f + (-1.9f))*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(w/2.0f, h/2.0f));
                drawCubeTextured(shader, I, cx_, cY, cz, 0,0,0,
                                 WT, h, 0.20f, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(0.10f, h/2.0f));
                drawCubeTextured(shader, I, cx_, cY,
                                 cz + (1.9f + ibZ*0.5f)*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(w/2.0f, h/2.0f));
            }
        }


        {
            float cx_ = bodyBX - WT * 0.5f;

            {
                float hRow0 = yH0 - yS0;
                float cY0   = (yS0 + yH0) * 0.5f;
                for (int p = 0; p < NP; p++) {
                    if (p == 6) continue;
                    float pW = piers[p].zR - piers[p].zL;
                    float pZ = (piers[p].zL + piers[p].zR) * 0.5f;
                    drawCubeTextured(shader, I, cx_, cY0, cz + pZ, 0, 0, 0,
                                     WT, hRow0, pW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(pW / 2.0f, hRow0 / 2.0f));
                }
                const float doorHalf = 0.90f;
                const float winHalf  = WIN_W * 0.5f;
                float lLo = -1.0f - winHalf;
                float lHi = -doorHalf;
                float rLo = doorHalf;
                float rHi = 1.0f + winHalf;
                float lW = lHi - lLo;
                float rW = rHi - rLo;
                if (lW > 0.02f)
                    drawCubeTextured(shader, I, cx_, cY0, cz + (lLo + lHi) * 0.5f, 0, 0, 0,
                                     WT, hRow0, lW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(lW / 2.0f, hRow0 / 2.0f));
                if (rW > 0.02f)
                    drawCubeTextured(shader, I, cx_, cY0, cz + (rLo + rHi) * 0.5f, 0, 0, 0,
                                     WT, hRow0, rW, texWall2, cwall, 2, SH_WALL,
                                     glm::vec2(rW / 2.0f, hRow0 / 2.0f));
            }
            hRowPiers(bodyBX, -1.0f, yS1, yH1, 1, texWall2);
            hRowPiers(bodyBX, -1.0f, yS2, yH2, 2, texWall2);
            hStrip(bodyBX, -1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, ibZ, (yS1-yH0)/2.0f);
            hStrip(bodyBX, -1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, ibZ, (yS2-yH1)/2.0f);
            hStrip(bodyBX, -1.0f, (yH2+yTop)*0.5f, yTop-yH2, texWall2, ibZ, (yTop-yH2)/2.0f);
            
            {
                float h = yS0 - yBot;
                float cY = (yBot + yS0) * 0.5f;
                float bSegs[][2] = {{-ibZ*0.5f,-0.9f},{0.9f,ibZ*0.5f}};
                for (auto& seg : bSegs) {
                    float sw = seg[1] - seg[0];
                    if (sw > 0.05f)
                        drawCubeTextured(shader, I, cx_, cY,
                                         cz + (seg[0]+seg[1])*0.5f, 0,0,0,
                                         WT, h, sw, texWall2, cwall, 2, SH_WALL,
                                         glm::vec2(sw/2.0f, h/2.0f));
                }
            }
        }
    }


    {
        // Bottom strip (yBot..yS0) at front wall.
        // Pocket zone: z from ±doorEdge outward by pocketW.  At slit height (yDoor..yS0)
        // the wall is replaced by thin outer+inner face slabs (sandwiching the glass slit).
        // Below slit height (yBot..yDoor) the wall stays solid (sill).
        const float doorEdge   = 0.9f;
        const float pocketW    = 1.80f * 0.5f - 0.08f;  // 0.82
        const float pocketEdge = doorEdge + pocketW;     // 1.72
        const float WT_face    = 0.03f;                  // slab face thickness
        float cx_ = fX + WT * 0.5f;

        // Solid wall: z -15 .. -pocketEdge (full height yBot..yS0)
        {
            float lo = -15.0f, hi = -pocketEdge, w = hi - lo;
            float h = yS0 - yBot, cY = (yBot + yS0) * 0.5f;
            if (w > 0.01f)
                drawCubeTextured(shader, I, cx_, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,h/2));
        }
        // Solid wall: z pocketEdge .. 15 (full height yBot..yS0)
        {
            float lo = pocketEdge, hi = 15.0f, w = hi - lo;
            float h = yS0 - yBot, cY = (yBot + yS0) * 0.5f;
            if (w > 0.01f)
                drawCubeTextured(shader, I, cx_, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,h/2));
        }
        // Pocket zone: sill solid (yBot..yDoor) + thin face slabs (yDoor..yS0)
        for (int side : {-1, 1}) {
            float pLo = side < 0 ? -pocketEdge : doorEdge;
            float pHi = side < 0 ? -doorEdge   : pocketEdge;
            float pCZ = cz + (pLo + pHi) * 0.5f;
            float pW  = pHi - pLo;  // = pocketW = 0.82
            // Sill – solid full thickness
            if (yDoor > yBot) {
                float h = yDoor - yBot, cY = (yBot + yDoor) * 0.5f;
                drawCubeTextured(shader, I, cx_, cY, pCZ, 0,0,0,
                                 WT, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
            }
            // Slit height – thin outer face
            if (yS0 > yDoor) {
                float h = yS0 - yDoor, cY = (yDoor + yS0) * 0.5f;
                drawCubeTextured(shader, I, fX + WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
                drawCubeTextured(shader, I, fX + WT - WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
            }
        }
    }

    hStrip(fX, +1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, 0.0f, (yS1-yH0)/2.0f);

    hStrip(fX, +1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, 0.0f, (yS2-yH1)/2.0f);

    {   
        float h=yTop-yH2, cY=(yH2+yTop)*0.5f;
        float cx_=fX+WT*0.5f;
        drawCubeTextured(shader, I, cx_, cY, cz, 0,0,0,
                        WT, h, bW, texWall, accent, 2, SH_WALL, glm::vec2(bW/2.0f, h/2.0f));
    }


    {
        float rowH = yH0 - yS0;
        float cY   = (yS0 + yH0) * 0.5f;
        float fx_cx = fX + WT * 0.5f;
        const float fDoorW = 1.80f;
        const float fDoorZ = 0.0f;
        for (int p = 0; p < NP; p++) {
            float pZ = (piers[p].zL + piers[p].zR) * 0.5f;
            float pW2 = piers[p].zR - piers[p].zL;
            bool skipPier = (pZ > fDoorZ - fDoorW * 0.5f - 0.2f &&
                              pZ < fDoorZ + fDoorW * 0.5f + 0.2f);
            if (!skipPier)
                drawCubeTextured(shader, I, fx_cx, cY, cz + pZ, 0, 0, 0,
                                 WT, rowH, pW2, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(pW2 / 2.0f, rowH / 2.0f));
        }
        {
            // Pocket zone: thin outer+inner face slabs sandwich the glass slit.
            // This keeps the wall looking solid while providing the channel the glass slides into.
            const float doorHalf   = 0.90f;
            const float pocketW    = fDoorW * 0.5f - 0.08f;  // 0.82
            const float pocketEdge = doorHalf + pocketW;      // 1.72
            const float winHalf    = WIN_W * 0.5f;
            const float WT_face    = 0.03f;
            // Any solid wall residual beyond the pocket zone
            {
                float lo = -1.0f - winHalf, hi = -pocketEdge, w = hi - lo;
                if (w > 0.02f)
                    drawCubeTextured(shader, I, fx_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                     WT, rowH, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,rowH/2));
            }
            {
                float lo = pocketEdge, hi = 1.0f + winHalf, w = hi - lo;
                if (w > 0.02f)
                    drawCubeTextured(shader, I, fx_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                     WT, rowH, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,rowH/2));
            }
            // Pocket zone faces (slit is the gap between them at door height)
            for (int side : {-1, 1}) {
                float pCZ = cz + side * (doorHalf + pocketW * 0.5f);  // ±1.31
                // outer face (exterior side)
                drawCubeTextured(shader, I, fX + WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, rowH, pocketW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(pocketW/2, rowH/2));
                // inner face (interior side)
                drawCubeTextured(shader, I, fX + WT - WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, rowH, pocketW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(pocketW/2, rowH/2));
            }
        }
    }
    hRowPiers(fX, +1.0f, yS1, yH1, 1, texWall2);
    hRowPiers(fX, +1.0f, yS2, yH2, 2, texWall2);


    {
        const float colW = 0.60f, colD = 0.35f;
        const float colH = bH + 0.30f;
        const glm::vec3 colC  = glm::vec3(0.90f, 0.88f, 0.85f);
        const glm::vec2 colTS = glm::vec2(colW, colH);


        const int NFC = 4;
        float colZ[NFC] = {-15.0f,-10.0f,10.0f,15.0f};


        const int NSC = 7;
        float sideStep_ = (bD - WT*2.0f - 2.0f) / (10.0f - 1.0f);  
        float sideX0_   = bodyFX + 1.0f;
        float colXS[NSC] = {
            fX,
            sideX0_ + 0.5f * sideStep_,   
            sideX0_ + 2.5f * sideStep_,   
            sideX0_ + 4.5f * sideStep_,   
            sideX0_ + 6.5f * sideStep_,   
            sideX0_ + 8.5f * sideStep_,  
            bkX
        };


        for (int c = 0; c < NFC; c++)
            drawCubeTextured(shader, I, fX - colD*0.5f, GND+colH*0.5f, cz+colZ[c], 0,0,0,
                            colD, colH, colW, texMarble, colC, 2, SH_STEEL, colTS);

  
        for (int c = 0; c < NFC; c++)
            drawCubeTextured(shader, I, bkX + colD*0.5f, GND+colH*0.5f, cz+colZ[c], 0,0,0,
                            colD, colH, colW, texMarble, colC, 2, SH_STEEL, colTS);

        
        for (int c = 0; c < NSC; c++)
            drawCubeTextured(shader, I, colXS[c], GND+colH*0.5f, cz-bW*0.5f-colD*0.5f, 0,0,0,
                            colW, colH, colD, texMarble, colC, 2, SH_STEEL, colTS);

       
        for (int c = 0; c < NSC; c++)
            drawCubeTextured(shader, I, colXS[c], GND+colH*0.5f, cz+bW*0.5f+colD*0.5f, 0,0,0,
                            colW, colH, colD, texMarble, colC, 2, SH_STEEL, colTS);
    }


    {
        float bk_cx = bkX - WT * 0.5f;
        float bkDoorW = 1.80f;
        float bkDoorZ[3] = {-7.0f, 0.0f, 7.0f};

       
        // Bottom strip with pocket slit at door height (same treatment as front wall).
        const float bkDoorEdge   = bkDoorW * 0.5f;          // 0.90
        const float bkPocketW    = bkDoorW * 0.5f - 0.08f;  // 0.82
        const float bkPocketEdge = bkDoorEdge + bkPocketW;  // 1.72
        const float gapEdge      = bkDoorW * 0.5f + 0.10f;  // 1.00 (existing gap padding)
        const float WT_face      = 0.03f;

        // Solid: z -15 .. -bkPocketEdge
        {
            float lo = -15.0f, hi = -bkPocketEdge, w = hi - lo;
            float h = yS0 - yBot, cY = (yBot + yS0)*0.5f;
            if (w > 0.01f)
                drawCubeTextured(shader, I, bk_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,h/2));
        }
        // Solid: z bkPocketEdge .. 15
        {
            float lo = bkPocketEdge, hi = 15.0f, w = hi - lo;
            float h = yS0 - yBot, cY = (yBot + yS0)*0.5f;
            if (w > 0.01f)
                drawCubeTextured(shader, I, bk_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                 WT, h, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,h/2));
        }
        // Pocket zone per side: sill solid + thin face slabs at slit height
        for (int side : {-1, 1}) {
            float pLo = side < 0 ? -bkPocketEdge : gapEdge;
            float pHi = side < 0 ? -gapEdge      : bkPocketEdge;
            float pCZ = cz + (pLo + pHi) * 0.5f;
            float pW  = pHi - pLo;
            // Sill solid (yBot..yDoor)
            if (yDoor > yBot) {
                float h = yDoor - yBot, cY = (yBot + yDoor)*0.5f;
                drawCubeTextured(shader, I, bk_cx, cY, pCZ, 0,0,0,
                                 WT, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
            }
            // Thin face slabs at slit height (yDoor..yS0) – outer+inner sandwich
            if (yS0 > yDoor) {
                float h = yS0 - yDoor, cY = (yDoor + yS0)*0.5f;
                // outer face (exterior/positive-X side of back wall)
                drawCubeTextured(shader, I, bkX - WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
                // inner face (interior/negative-X side of back wall)
                drawCubeTextured(shader, I, bkX - WT + WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, h, pW, texWall2, cwall, 2, SH_WALL, glm::vec2(pW/2,h/2));
            }
        }
    }
  
    hStrip(bkX, -1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, 0.0f, (yS1-yH0)/2.0f);
    hStrip(bkX, -1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, 0.0f, (yS2-yH1)/2.0f);
    {   float h=yTop-yH2, cY=(yH2+yTop)*0.5f;
        float cx_=bkX-WT*0.5f;
        drawCubeTextured(shader, I, cx_, cY, cz, 0,0,0,
                        WT, h, bW, texWall, accent, 2, SH_WALL, glm::vec2(bW/2.0f, h/2.0f));
    }

    {
        float rowH = yH0 - yS0;
        float cY   = (yS0 + yH0) * 0.5f;
        float bk_cx = bkX - WT * 0.5f;
        float bkDoorW = 1.80f;
        float bkDoorZ[1] = {0.0f};
   
        for (int p = 0; p < NP; p++) {
            float pZ = (piers[p].zL + piers[p].zR) * 0.5f;
            float pW2 = piers[p].zR - piers[p].zL;
            bool skipPier = false;
            for (int d = 0; d < 1; d++) {
                if (pZ > bkDoorZ[d] - bkDoorW*0.5f - 0.2f && pZ < bkDoorZ[d] + bkDoorW*0.5f + 0.2f)
                    skipPier = true;
            }
            if (!skipPier)
                drawCubeTextured(shader, I, bk_cx, cY, cz+pZ, 0,0,0,
                                WT, rowH, pW2, texWall2, cwall, 2, SH_WALL, glm::vec2(pW2/2.0f, rowH/2.0f));
        }
       
        {
            // Pocket zone: thin outer+inner face slabs (same treatment as front wall).
            const float doorHalf   = 0.90f;
            const float pocketW    = bkDoorW * 0.5f - 0.08f;  // 0.82
            const float pocketEdge = doorHalf + pocketW;       // 1.72
            const float winHalf    = WIN_W * 0.5f;
            const float WT_face    = 0.03f;
            // Solid residuals beyond pocket
            {
                float lo = -1.0f - winHalf, hi = -pocketEdge, w = hi - lo;
                if (w > 0.02f)
                    drawCubeTextured(shader, I, bk_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                     WT, rowH, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,rowH/2));
            }
            {
                float lo = pocketEdge, hi = 1.0f + winHalf, w = hi - lo;
                if (w > 0.02f)
                    drawCubeTextured(shader, I, bk_cx, cY, cz+(lo+hi)*0.5f, 0,0,0,
                                     WT, rowH, w, texWall2, cwall, 2, SH_WALL, glm::vec2(w/2,rowH/2));
            }
            // Pocket zone: thin face slabs sandwiching the glass slit
            for (int side : {-1, 1}) {
                float pCZ = cz + side * (doorHalf + pocketW * 0.5f);  // ±1.31
                // outer face (exterior/positive-X side of back wall)
                drawCubeTextured(shader, I, bkX - WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, rowH, pocketW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(pocketW/2, rowH/2));
                // inner face
                drawCubeTextured(shader, I, bkX - WT + WT_face*0.5f, cY, pCZ, 0,0,0,
                                 WT_face, rowH, pocketW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(pocketW/2, rowH/2));
            }
        }
    }

    hRowPiers(bkX, -1.0f, yS1, yH1, 1, texWall2);
    hRowPiers(bkX, -1.0f, yS2, yH2, 2, texWall2);

    for (int s : {-1, 1}) {
        float faceZ  = cz + s*(bW*0.5f);  
        float inZ    = -(float)s;          
        float panCZ  = faceZ + inZ*(WT*0.5f);

        float sideH[4] = {yS0-yBot, yS1-yH0, yS2-yH1, yTop-yH2};
        float sideCY[4]= {(yBot+yS0)*0.5f,(yH0+yS1)*0.5f,(yH1+yS2)*0.5f,(yH2+yTop)*0.5f};
    
        unsigned int sideTex[3] = {texWall2, texWall2, texWall2};
        for (int i=0; i<3; i++) {
            float sw_ = bD-WT*2.0f-0.02f;
           
            float tsV = sideH[i]/2.0f;
            drawCubeTextured(shader, I, cx, sideCY[i], panCZ, 0,0,0,
                            sw_, sideH[i], WT, sideTex[i], cwall, 2, SH_WALL, glm::vec2(sw_/2.0f, tsV));
        }
        
        for (int r=0; r<3; r++) {
            float h = WIN_H, cY = rowY[r];
            int NWS = 10;
            float sideSpan = bD - WT*2.0f - 2.0f;
            float sideStep = sideSpan / (float)(NWS - 1);
            float sideX0   = bodyFX + 1.0f;
          
            unsigned int pierTex = texWall2;
            for (int p = 0; p <= NWS; p++) {
                float px = (p == 0) ? bodyFX+0.01f : (p == NWS) ? bodyBX-0.01f
                           : sideX0 + ((float)p - 0.5f)*sideStep;
                float pw = (p==0||p==NWS) ? 0.80f : 0.60f;
                drawCubeTextured(shader, I, px, cY, panCZ, 0,0,0,
                                pw, h, WT, pierTex, cwall, 2, SH_WALL, glm::vec2(pw/2.0f, h/2.0f));
            }
            
        }
        
        float sa_w = bD-WT*2.0f-0.02f;
        drawCubeTextured(shader, I, cx, (yH2+yTop)*0.5f, panCZ, 0,0,0,
                        sa_w, yTop-yH2, WT, texWall, accent, 2, SH_WALL, glm::vec2(sa_w/2.0f, (yTop-yH2)/2.0f));
    }

    //entrance canopy
    float canoX  = bkX + 2.8f;   
    float canoY  = yH0 + 1.50f;  
    float canoWz = 12.0f, canoDx = 5.6f;
    drawCubeTextured(shader, I, canoX, canoY+0.10f, cz, 0,0,0,
                     canoDx, 0.18f, canoWz, texConcrete, accent, 2, SH_CONC,
                     glm::vec2(canoDx * 0.5f, canoWz * 0.5f));
    drawCubeColored(shader, I, canoX, canoY-0.04f, cz, 0,0,0,
                    canoDx, 0.05f, canoWz+0.1f, steel, 1.0f, SH_STEEL, SP_STEEL);
    
    {
        auto setCyl = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };
        float colH  = canoY - GND;
        float colCY = GND + colH * 0.5f;
        for (int s : {-1,1})
            for (int row : {0,1}) {
                float colX = bkX + 0.40f + row * 2.4f;
                float colZ = cz + s * 4.5f;
                setCyl(steel, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, colX, colCY, colZ, 0,0,0, 0.14f, colH, 0.14f);
                drawCubeColored(shader, I, colX, canoY-0.04f, colZ, 0,0,0,
                                0.22f, 0.06f, 0.22f, steel, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, colX, GND+0.04f, colZ, 0,0,0,
                                0.24f, 0.07f, 0.24f, col_c, 1.0f, SH_CONC, SP_CONC);
            }
    }
   
    float signFaceX = canoX + canoDx*0.5f - 0.05f;
    drawCubeColored(shader, I, signFaceX, canoY+0.10f, cz, 0,0,0,
                    0.10f, 0.35f, 9.0f, signBg, 1.0f, SH_WALL, SP_WALL);
    for (int t=-3; t<=3; t++)
        drawCubeColored(shader, I, signFaceX+0.07f, canoY+0.10f, cz+t*1.2f, 0,0,0,
                        0.04f, 0.12f, 0.70f, signFg, 1.0f, 4.0f, 0.05f);

    
    {
        glm::vec3 frm = {0.22f, 0.23f, 0.26f};
       
        float dX      = bkX + 0.03f;  
        float bkDoorW = 1.80f;
        float dBot2   = yDoor, dTop2 = yH0;
        float dH2     = dTop2 - dBot2;
        float doorCY2 = GND + dH2 * 0.5f + 0.06f;
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);
        
        drawCubeColored(shader, I, dX, doorCY2, cz - (bkDoorW*0.5f + 0.05f), 0,0,0,
                        WT+0.06f, dH2+0.12f, 0.09f, frm, 1.0f, 16.0f, 0.35f);
        
        drawCubeColored(shader, I, dX, doorCY2, cz + (bkDoorW*0.5f + 0.05f), 0,0,0,
                        WT+0.06f, dH2+0.12f, 0.09f, frm, 1.0f, 16.0f, 0.35f);
        
        drawCubeColored(shader, I, dX, dTop2 + 0.05f, cz, 0,0,0,
                        WT+0.06f, 0.09f, bkDoorW+0.22f, frm, 1.0f, 16.0f, 0.35f);
        
        drawCubeColored(shader, I, dX, GND + 0.015f, cz, 0,0,0,
                        WT+0.06f, 0.04f, bkDoorW+0.22f, frm, 1.0f, 16.0f, 0.35f);
        glDisable(GL_POLYGON_OFFSET_FILL);
        
        float lW2 = bkDoorW * 0.5f - 0.08f;
        // Move glass X from outside wall (dX=bkX+0.03) to inside wall centre as door opens
        float glassXb = dX + (bkX - WT * 0.5f - dX) * backDoorSlide;
        glDepthMask(GL_FALSE);
        for (int lf : {-1,1}) {
            float lfZ = cz + lf * (lW2 * 0.5f + 0.05f + lW2 * backDoorSlide);
            drawGlassPanel(shader, I, glassXb, dBot2 + dH2*0.5f, lfZ, 0,0,0,
                            0.05f, dH2-0.07f, lW2, texHeliBody, glass, 0.35f);
        }
        glDepthMask(GL_TRUE);
       
        drawCubeColored(shader, I, bkX+0.65f, GND+0.07f, cz, 0,0,0,
                               1.30f, 0.12f, bkDoorW+0.40f, col_c, 1.0f, SH_CONC, SP_CONC);
        
        for (int s=1; s<=3; s++)
            drawCubeTextured(shader, I, bkX+0.10f+s*0.40f, GND+s*0.07f-0.035f, cz, 0,0,0,
                             0.40f, 0.07f, 10.0f, texConcrete, conc, 2, SH_CONC,
                             glm::vec2(5.0f, 1.0f));
        
        auto setCyl2 = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };
        glm::vec3 bollY = {0.92f, 0.82f, 0.08f};
        float bollX = bkX + 1.65f;
        float bollZs[8] = {-8.0f,-5.5f,-3.0f,-1.0f,1.0f,3.0f,5.5f,8.0f};
        for (float bz : bollZs) {
            setCyl2(bollY, 12.0f, 0.45f);
            drawCylinder(shader, I, bollX, GND+0.32f, bz, 0,0,0, 0.18f, 0.64f, 0.18f);
            drawCubeColored(shader, I, bollX, GND+0.66f, bz, 0,0,0,
                            0.22f, 0.07f, 0.22f, bollY, 1.0f, 8.0f, 0.35f);
        }
    }

    //front gate
    {
        auto setCylFG = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };

        glm::vec3 hedgeGn  = {0.14f, 0.48f, 0.12f};
        glm::vec3 grassGn  = {0.22f, 0.56f, 0.18f};
        glm::vec3 flowerR  = {0.90f, 0.20f, 0.25f};
        glm::vec3 flowerY  = {0.95f, 0.85f, 0.10f};
        glm::vec3 trunkBrn = {0.40f, 0.26f, 0.14f};
        glm::vec3 foliage  = {0.16f, 0.52f, 0.14f};
        glm::vec3 planterC = {0.55f, 0.53f, 0.50f};
        glm::vec3 flagPole = {0.60f, 0.62f, 0.66f};
        glm::vec3 flagRed  = {0.85f, 0.12f, 0.12f};
        glm::vec3 flagBlu  = {0.10f, 0.30f, 0.70f};
        glm::vec3 roadGrey = {0.30f, 0.30f, 0.30f};
        glm::vec3 curbC    = {0.70f, 0.68f, 0.66f};
        glm::vec3 archC    = {0.72f, 0.74f, 0.78f};
        glm::vec3 goldC    = {0.85f, 0.72f, 0.22f};

        float gateX = fX - 3.5f; 

        
        float archX = bkX + 8.0f;
        float archH = 3.80f;
        float archSpan = 10.0f;
        
        for (int s : {-1, 1}) {
            float pz = cz + s * archSpan * 0.5f;
            drawCubeTextured(shader, I, archX, GND+0.25f, pz, 0,0,0,
                            0.70f, 0.50f, 0.70f, texWall, conc, 2, SH_CONC, glm::vec2(0.35f, 0.25f));
            setCylFG(archC, SH_STEEL, SP_STEEL);
            drawCylinder(shader, I, archX, GND+archH*0.5f+0.25f, pz, 0,0,0,
                         0.22f, archH-0.50f, 0.22f);
            drawCubeColored(shader, I, archX, GND+archH+0.10f, pz, 0,0,0,
                            0.50f, 0.20f, 0.50f, archC, 1.0f, SH_STEEL, SP_STEEL);
        }
      
        drawCubeTextured(shader, I, archX, GND+archH+0.35f, cz, 0,0,0,
                        0.60f, 0.30f, archSpan+0.60f, texWall, archC, 2, SH_STEEL, glm::vec2(0.30f, (archSpan+0.6f)/2.0f));
        
        drawCubeColored(shader, I, archX+0.32f, GND+archH+0.35f, cz, 0,0,0,
                        0.08f, 0.18f, 6.0f, signBg, 1.0f, SH_WALL, SP_WALL);
        shader.setVec3("material.emissive", goldC * 0.60f);
        for (int t = -4; t <= 4; t++)
            drawCubeColored(shader, I, archX+0.37f, GND+archH+0.35f, cz+t*0.60f, 0,0,0,
                            0.04f, 0.10f, 0.40f, goldC, 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
        
        for (int s : {-1, 1}) {
            float pz = cz + s * archSpan * 0.5f;
            drawHalfSphere(shader, I, archX, GND+archH+0.50f, pz, 0,0,0,
                           0.18f, 0.18f, 0.18f, glm::vec3(0.95f,0.92f,0.80f));
        }

       
        for (int s : {-1, 1}) {
            for (int f = 0; f < 3; f++) {
                float fpZ = cz + s * (6.0f + f * 2.5f);
                float fpX = bkX + 5.5f;
                setCylFG(flagPole, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, fpX, GND+2.0f, fpZ, 0,0,0, 0.05f, 4.0f, 0.05f);
                drawCubeTextured(shader, I, fpX, GND+0.08f, fpZ, 0,0,0,
                                 0.20f, 0.16f, 0.20f, texConcrete, conc, 2, SH_CONC,
                                 glm::vec2(0.1f, 0.1f));
                drawHalfSphere(shader, I, fpX, GND+4.02f, fpZ, 0,0,0,
                               0.06f, 0.06f, 0.06f, goldC);
            }
        }
        drawFlags(shader);

        
        for (int s : {-1, 1}) {
            float hedgeZ = cz + s * 4.5f;
            extern unsigned int texLeaf;
            drawCubeTextured(shader, I, bkX+6.0f, GND+0.35f, hedgeZ, 0,0,0,
                             5.0f, 0.60f, 0.60f, texLeaf, hedgeGn, 2, 4.0f, glm::vec2(2.5f, 0.3f));
            drawCubeTextured(shader, I, bkX+6.0f, GND+0.06f, hedgeZ, 0,0,0,
                             5.2f, 0.10f, 0.70f, texConcrete, planterC, 2, SH_CONC,
                             glm::vec2(2.6f, 0.35f));
        }

        // planter boxes removed

        // Dummy trees removed — fractal trees from tree.cpp placed at these positions

        float roadY = GND + 0.01f;
        float forecourtCX = bkX + 3.5f;   
        drawCubeTextured(shader, I, forecourtCX, GND+0.008f, cz, 0,0,0,
                         7.0f, 0.02f, 20.0f, texConcrete, conc, 2, SH_CONC,
                         glm::vec2(3.5f, 10.0f));
        drawCubeTextured(shader, I, bkX+10.0f, roadY, cz, 0,0,0,
                         6.0f, 0.02f, 20.0f, texRunway, roadGrey, 2, SH_CONC,
                         glm::vec2(3.0f, 10.0f));
        for (int s : {-1, 1})
            drawCubeColored(shader, I, bkX+10.0f, GND+0.08f, cz+s*10.2f, 0,0,0,
                            6.0f, 0.14f, 0.25f, curbC, 1.0f, SH_CONC, SP_CONC);
        for (int d = -4; d <= 4; d++)
            drawCubeColored(shader, I, bkX+10.0f, roadY+0.02f, cz+d*2.2f, 0,0,0,
                            0.10f, 0.01f, 1.00f, glm::vec3(1.0f), 1.0f, 4.0f, 0.05f);
        for (int z2 = -3; z2 <= 3; z2++)
            drawCubeColored(shader, I, bkX+8.5f, roadY+0.02f, cz+z2*0.60f, 0,0,0,
                            2.00f, 0.01f, 0.30f, glm::vec3(1.0f), 1.0f, 4.0f, 0.05f);

        float taxiX = bkX + 10.0f;
        setCylFG(flagPole, SH_STEEL, SP_STEEL);
        drawCylinder(shader, I, taxiX, GND+1.20f, cz+8.0f, 0,0,0, 0.05f, 2.40f, 0.05f);
        drawCubeColored(shader, I, taxiX, GND+2.20f, cz+8.0f, 0,0,0,
                        0.06f, 0.40f, 0.80f, glm::vec3(0.95f,0.85f,0.10f), 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.95f,0.85f,0.10f) * 0.50f);
        drawCubeColored(shader, I, taxiX+0.04f, GND+2.20f, cz+8.0f, 0,0,0,
                        0.03f, 0.25f, 0.60f, glm::vec3(0.95f,0.85f,0.10f), 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));

        for (int li = 0; li < 6; li++) {
            float lx2 = bkX + 3.0f + li * 1.5f;
            for (int s : {-1, 1}) {
                float lz2 = cz + s * 2.5f;
                setCylFG(conc, SH_CONC, SP_CONC);
                drawCylinder(shader, I, lx2, GND+0.22f, lz2, 0,0,0, 0.08f, 0.40f, 0.08f);
                drawHalfSphere(shader, I, lx2, GND+0.44f, lz2, 0,0,0,
                               0.12f, 0.08f, 0.12f, glm::vec3(0.95f,0.92f,0.80f));
            }
        }

        //parking area 
        glm::vec3 parkGrey = glm::vec3(0.35f, 0.35f, 0.38f);
        glm::vec3 lineWht  = glm::vec3(0.90f);
        float parkX = bkX + 18.0f;  
        drawCubeTextured(shader, I, parkX, GND+0.005f, cz, 0,0,0,
                         10.0f, 0.01f, 24.0f, texRunway, parkGrey, 2, SH_CONC,
                         glm::vec2(5.0f, 12.0f));
        for (int row : {-1, 1}) {
            float rowZ = cz + row * 6.0f;
            for (int sp = -4; sp <= 4; sp++) {
                float spX = parkX - 4.0f + sp * 1.1f;
                drawCubeColored(shader, I, spX, GND+0.02f, rowZ, 0,0,0,
                                0.04f, 0.005f, 1.80f, lineWht, 1.0f, 4.0f, 0.05f);
            }
            drawCubeColored(shader, I, parkX, GND+0.02f, rowZ - row*0.90f, 0,0,0,
                            9.0f, 0.005f, 0.04f, lineWht, 1.0f, 4.0f, 0.05f);
        }
        for (int d = -4; d <= 4; d++)
            drawCubeColored(shader, I, parkX - 4.0f + d*1.1f, GND+0.02f, cz, 0,0,0,
                            0.04f, 0.005f, 0.60f, glm::vec3(0.95f,0.80f,0.10f), 1.0f, 4.0f, 0.05f);
        // glm::vec3 carColors[6] = {
        //     {0.85f,0.15f,0.15f}, {0.15f,0.35f,0.85f}, {0.90f,0.90f,0.90f},
        //     {0.20f,0.20f,0.20f}, {0.10f,0.55f,0.20f}, {0.80f,0.70f,0.20f}
        // };
        // for (int ci = 0; ci < 6; ci++) {
        //     float cX = parkX - 3.5f + ci * 1.6f;
        //     float cZoff = (ci % 2 == 0) ? -6.0f : 6.0f;
        //     drawCubeColored(shader, I, cX, GND+0.28f, cz+cZoff, 0,0,0,
        //                     0.80f, 0.50f, 1.50f, carColors[ci], 1.0f, 8.0f, 0.15f);
        //     drawCubeColored(shader, I, cX, GND+0.58f, cz+cZoff, 0,0,0,
        //                     0.60f, 0.28f, 1.00f, carColors[ci]*0.85f, 1.0f, 8.0f, 0.15f);
        //     for (int ws : {-1,1}) {
        //         for (int wf : {-1,1}) {
        //             setCylFG(glm::vec3(0.12f), 4.0f, 0.08f);
        //             drawCylinder(shader, I, cX+ws*0.35f, GND+0.10f, cz+cZoff+wf*0.55f,
        //                          0,0,glm::radians(90.0f), 0.10f, 0.08f, 0.10f);
        //         }
        //     }
        // }
        // Reusable lamp-post draw lambda
        auto drawLampPost = [&](float lpX, float lpZ, float dirZ) {
            glm::vec3 baseCol  = glm::vec3(0.28f, 0.28f, 0.30f);
            glm::vec3 warmGlow = glm::vec3(1.00f, 0.92f, 0.62f);
            glm::vec3 lampCol  = glm::vec3(0.96f, 0.94f, 0.80f);

            float curY = GND;

            // 1. Square base footing
            {   float h = 0.16f;
                drawCubeTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                 0.30f, h, 0.30f, texConcrete, baseCol, 2, SH_CONC,
                                 glm::vec2(0.3f, 0.15f));
                curY += h; }

            // 2. Transition ring (wide)
            setCylFG(steel, SH_STEEL, SP_STEEL);
            {   float h = 0.08f;
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.10f, h, 0.10f);
                curY += h; }

            // 3. Lower shaft — concrete textured
            {   float h = 2.10f;
                drawCylinderTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                     0.130f, h, 0.130f, texConcrete, baseCol, 2, SH_CONC,
                                     glm::vec2(0.4f, h * 0.5f));
                curY += h; }

            // 4. Mid collar ring
            setCylFG(steel, SH_STEEL, SP_STEEL);
            {   float h = 0.09f;
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.10f, h, 0.10f);
                curY += h; }

            // 5. Upper shaft — thinner, concrete textured
            {   float h = 2.08f;
                drawCylinderTextured(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0,
                                     0.096f, h, 0.096f, texConcrete, baseCol, 2, SH_CONC,
                                     glm::vec2(0.3f, h * 0.5f));
                curY += h; }

            // 6. Top collar
            setCylFG(steel, SH_STEEL, SP_STEEL);
            {   float h = 0.08f;
                drawCylinder(shader, I, lpX, curY + h*0.5f, lpZ, 0,0,0, 0.075f, h, 0.075f);
                curY += h; }

            // 7. Horizontal arm along dirZ
            {   float armLen = 0.50f;
                float rotX   = dirZ * 90.0f;
                float armCZ  = lpZ + dirZ * armLen * 0.5f;
                drawCylinder(shader, I, lpX, curY, armCZ, rotX, 0, 0, 0.032f, armLen, 0.032f);
            }

            // 8. Lamp housing disc at arm tip
            float headZ = lpZ + dirZ * 0.50f;
            float headY = curY;
            setCylFG(baseCol, SH_CONC, SP_CONC);
            {   float h = 0.07f;
                drawCylinder(shader, I, lpX, headY - h*0.5f, headZ, 0,0,0, 0.24f, h, 0.24f);
            }

            // 9. Emissive circular lens
            shader.setVec3("material.emissive", warmGlow * 0.80f);
            {   float h = 0.015f;
                drawCylinder(shader, I, lpX, headY - 0.07f - h*0.5f, headZ, 0,0,0, 0.20f, h, 0.20f);
            }
            shader.setVec3("material.emissive", glm::vec3(0.0f));

            // Reset
            setCylFG(steel, SH_STEEL, SP_STEEL);
        };

        for (int lp = 0; lp < 3; lp++) {
            float lpX = parkX - 4.0f + lp * 4.0f;
            for (int s : {-1, 1}) {
                // if s=1 (pos Z), rotate inward to point -Z (dirZ=-1)
                // if s=-1 (neg Z), stay pointing inward to point +Z (dirZ=1)
                float dirZ = (s == 1) ? -1.0f : 1.0f;
                drawLampPost(lpX, cz + s * 10.5f, dirZ);
            }
        }
    }

    float rholeX = 16.5f;
    float rholeZ = 13.0f;
    float rholeW = 5.5f;
    float rholeD = 2.8f;
    drawCeilingWithHole(shader, I, cx, yTop+0.22f, cz,
                        bD+0.6f, 0.40f, bW+0.6f, texConcrete, conc, SH_CONC, 4.0f,
                        rholeX, rholeZ, rholeW, rholeD);
    drawCubeTextured(shader, I, fX -0.16f, yTop+0.67f, cz, 0,0,0, 0.32f,0.50f,bW+0.7f,texWall,cwall,2,SH_WALL,glm::vec2((bW+0.7f)/2.0f, 0.25f));
    drawCubeTextured(shader, I, bkX+0.16f, yTop+0.67f, cz, 0,0,0, 0.32f,0.50f,bW+0.7f,texWall,cwall,2,SH_WALL,glm::vec2((bW+0.7f)/2.0f, 0.25f));
    for (int s:{-1,1})
        drawCubeTextured(shader, I, cx, yTop+0.67f, cz+s*(bW*0.5f+0.20f), 0,0,0,
                        bD+0.70f,0.50f,0.32f,texWall,cwall,2,SH_WALL,glm::vec2((bD+0.7f)/2.0f, 0.25f));

    glm::vec3 hvac = {0.45f,0.47f,0.50f};
    float hvacY = yTop+0.60f;
    float hvacZ5[5]={-11.0f,-5.5f,0.0f,5.5f,11.0f};
    for (int i=0; i<5; i++) {
        drawCubeTextured(shader, I, cx, hvacY+0.35f, hvacZ5[i], 0,0,0,
                        4.5f,0.70f,2.0f, texWall, hvac, 2, 8.0f, glm::vec2(2.0f, 0.5f));
        drawCubeColored(shader, I, cx, hvacY+0.80f, hvacZ5[i], 0,0,0,
                        1.8f,0.30f,1.8f, steel, 1.0f, SH_STEEL, SP_STEEL);
    }
    drawCubeTextured(shader, I, cx+1.0f, yTop+1.10f, cz, 0,0,0,
                    5.5f,1.30f,8.0f, texWall, hvac, 2, 8.0f, glm::vec2(3.0f, 4.0f));

    //helipad
    {
        float hpX = fX + 4.50f;
        float hpY = yTop + 0.423f;

        glm::vec3 white  = glm::vec3(1.00f, 1.00f, 1.00f);
        glm::vec3 hpConc = glm::vec3(0.60f, 0.58f, 0.56f);  
        const float tH   = 0.005f;   

        for (int s : {-1, 1}) {
            float hz = cz + s * 10.0f;

            drawDisc(shader, I, hpX, hpY,           hz, 2.4f, white);
            drawDisc(shader, I, hpX, hpY + 0.003f,  hz, 2.0f, hpConc);
            float hH = hpY + 0.006f;
            drawCubeColored(shader, I, hpX - 0.55f, hH, hz, 0,0,0,
                            0.28f, tH, 1.80f, white, 1.0f, 1.0f, 0.0f);
            drawCubeColored(shader, I, hpX + 0.55f, hH, hz, 0,0,0,
                            0.28f, tH, 1.80f, white, 1.0f, 1.0f, 0.0f);
            drawCubeColored(shader, I, hpX,          hH, hz, 0,0,0,
                            1.40f, tH, 0.28f, white, 1.0f, 1.0f, 0.0f);
        }
    }


    {
        glm::vec3 bInner  = {0.82f, 0.83f, 0.86f};   
        glm::vec3 bOuter  = {0.70f, 0.71f, 0.74f};   
        glm::vec3 bootCol = {0.38f, 0.40f, 0.44f};   
        glm::vec3 noseCol = {0.28f, 0.30f, 0.34f};   

        float bH2   = 2.20f;           
        float bW2   = 1.25f;          
        float bBot  = GND + 0.24f;     
        float bCY   = bBot + bH2*0.5f; 
        float bRoof = bCY + bH2*0.5f + 0.06f;

        float gZ3[2] = {-9.0f, 9.0f};   

        auto setCyl3 = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };

        for (int g = 0; g < 2; g++) {
            float gz = gZ3[g];

            float bootD = 0.90f;
            float bootX = fX - bootD*0.5f - 0.02f;
            drawCubeTextured(shader, I, bootX, bCY, gz, 0,0,0,
                            bootD, bH2+0.22f, bW2+0.38f, texConcrete, bootCol, 2, 8.0f,
                            glm::vec2(bootD/2.0f, (bH2+0.22f)/2.0f));
            for (int rb = -1; rb <= 1; rb++)
                drawCubeColored(shader, I, bootX-bootD*0.5f-0.02f, bCY+rb*0.40f, gz, 0,0,0,
                                0.05f, 0.07f, bW2+0.42f, bootCol*0.65f, 1.0f, 4.0f, 0.06f);

            float inD  = 3.10f;
            float inCX = bootX - bootD*0.5f - inD*0.5f;
            drawCubeTextured(shader, I, inCX, bCY, gz, 0,0,0,
                            inD, bH2, bW2, texWall, bInner, 2, 8.0f, glm::vec2(inD/2.0f, bH2/2.0f));
            drawCubeTextured(shader, I, inCX, bRoof, gz, 0,0,0,
                            inD+0.05f, 0.10f, bW2+0.06f, texConcrete, roof_c, 2, SH_CONC,
                            glm::vec2((inD+0.05f)/2.0f, (bW2+0.06f)/2.0f));
            glDepthMask(GL_FALSE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(bW2*0.5f+0.01f);
                drawGlassPanel(shader, I, inCX, bCY+0.22f, wZ, 0,0,0,
                                inD-0.40f, 0.52f, 0.04f, texHeliBody, glass, 0.35f);
            }
            glDepthMask(GL_TRUE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(bW2*0.5f+0.01f);
                drawCubeColored(shader, I, inCX, bCY+0.22f, wZ, 0,0,0,
                               inD-0.38f, 0.54f, 0.03f, gframe, 1.0f, SH_FRAME, SP_FRAME);
            }

            float outD  = 3.10f;
            float outCX = inCX - inD*0.5f - outD*0.5f;
            float outCY = bCY - 0.10f;            
            float outW  = bW2 - 0.12f;
            drawCubeTextured(shader, I, outCX, outCY, gz, 0,0,0,
                            outD, bH2-0.20f, outW, texWall, bOuter, 2, 8.0f, glm::vec2(outD/2.0f, (bH2-0.20f)/2.0f));
            drawCubeTextured(shader, I, outCX, bRoof-0.06f, gz, 0,0,0,
                            outD+0.05f, 0.10f, outW+0.06f, texConcrete, roof_c, 2, SH_CONC,
                            glm::vec2((outD+0.05f)/2.0f, (outW+0.06f)/2.0f));
            glDepthMask(GL_FALSE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(outW*0.5f+0.01f);
                drawGlassPanel(shader, I, outCX, outCY+0.18f, wZ, 0,0,0,
                                outD-0.50f, 0.44f, 0.04f, texHeliBody, glass, 0.35f);
            }
            glDepthMask(GL_TRUE);

            float legH  = bBot - GND;
            float legCY = GND + legH*0.5f;
            float legXA = inCX  + inD*0.5f  - 0.50f;
            float legXB = outCX - outD*0.5f + 0.50f;
            for (float lx : {legXA, legXB}) {
                setCyl3(col_c, SH_CONC, SP_CONC);
                drawCylinder(shader, I, lx, legCY, gz, 0,0,0, 0.16f, legH, 0.16f);
                drawCubeColored(shader, I, lx, GND+0.04f, gz, 0,0,0,
                               0.30f, 0.07f, 0.30f, col_c, 1.0f, SH_CONC, SP_CONC);
            }

            float noseX = outCX - outD*0.5f;
            drawCubeColored(shader, I, noseX-0.07f, outCY, gz, 0,0,0,
                            0.14f, bH2-0.20f, outW, noseCol, 1.0f, 8.0f, 0.22f);
            glDepthMask(GL_FALSE);
            drawGlassPanel(shader, I, noseX-0.11f, outCY+0.05f, gz, 0,0,0,
                            0.06f, (bH2-0.20f)*0.55f, outW*0.55f, texHeliBody, glass, 0.35f);
            glDepthMask(GL_TRUE);
            drawCubeColored(shader, I, noseX-0.38f, bBot-0.04f, gz, 0,0,0,
                               0.76f, 0.07f, bW2+0.22f, col_c, 1.0f, SH_CONC, SP_CONC);
        }
    }

    {
        glm::vec3 warmW = {1.0f, 0.95f, 0.80f};
        shader.setVec3("material.emissive", warmW * 0.85f);
        float fixY = yTop - 0.18f;
        float fixZ[5] = {-11.0f, -5.5f, 0.0f, 5.5f, 11.0f};
        for (int i = 0; i < 5; i++)
            drawCubeColored(shader, I, cx, fixY, cz+fixZ[i], 0,0,0,
                            3.5f, 0.06f, 0.70f, warmW, 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
    }

//term innt
    {
        auto setCylI = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };

        glm::vec3 tileA  = {0.78f, 0.81f, 0.85f};
        glm::vec3 tileB  = {0.90f, 0.88f, 0.84f};
        glm::vec3 tileC  = {0.84f, 0.83f, 0.80f};
        glm::vec3 marb   = {0.97f, 0.96f, 0.95f};
        glm::vec3 cntr   = {0.85f, 0.85f, 0.85f};
        glm::vec3 seatA  = {0.18f, 0.35f, 0.68f};
        glm::vec3 sfram  = {0.42f, 0.44f, 0.48f};
        glm::vec3 beltC  = {0.20f, 0.20f, 0.22f};
        glm::vec3 darkS  = {0.10f, 0.12f, 0.16f};
        glm::vec3 partC  = {0.88f, 0.86f, 0.84f};
        glm::vec3 glsSec = {0.50f, 0.72f, 0.88f};
        glm::vec3 frmSec = {0.18f, 0.20f, 0.24f};
        glm::vec3 scrGn  = {0.05f, 0.88f, 0.28f};
        glm::vec3 scrBl  = {0.10f, 0.46f, 0.92f};
        glm::vec3 wrmCol = {0.92f, 0.90f, 0.88f};

        float intFloor = GND + 0.08f;
        float intZmax  = 14.50f;          
        float zoneSecX = 22.00f;        
        float zoneLobX = 32.00f;      

        auto drawStaticBackpack = [&](glm::mat4 M, float x, float y, float z, float angle) {
            glm::vec3 bpBody = glm::vec3(0.25f, 0.30f, 0.35f);
            glm::vec3 bpDark = bpBody * 0.7f;
            glm::vec3 bpAccent = glm::vec3(0.45f, 0.15f, 0.10f);
            glm::vec3 strapC = glm::vec3(0.20f, 0.22f, 0.25f);
            float rad = glm::radians(angle);
            float sa = sin(rad), ca = cos(rad);

            // Main body
            drawCubeTextured(shader, M, x, y+0.12f, z, 0,angle,0,
                            0.16f, 0.24f, 0.10f, texBackpack, bpBody, 2, 4.0f, glm::vec2(1.0f));

            // Top flap (rounded look via slightly tilted cube)
            drawCubeTextured(shader, M, x, y+0.26f, z, 5.0f,angle,0,
                            0.17f, 0.04f, 0.11f, texBackpack, bpDark, 2, 4.0f, glm::vec2(0.8f));

            // Front pocket
            float fpOff = 0.055f;
            drawCubeTextured(shader, M, x - fpOff*sa, y+0.08f, z - fpOff*ca, 0,angle,0,
                            0.12f, 0.14f, 0.03f, texBackpack, bpAccent, 2, 4.0f, glm::vec2(0.6f));
            // Pocket zipper line
            drawCubeColored(shader, M, x - fpOff*sa, y+0.12f, z - fpOff*ca, 0,angle,0,
                            0.10f, 0.005f, 0.031f, strapC, 1.0f, 16.0f, 0.3f);

            // Shoulder straps (two curved strips on the back)
            float stOff = 0.055f;
            for (int s : {-1, 1}) {
                float sx = x + s * 0.06f * ca + stOff * sa;
                float sz = z - s * 0.06f * sa + stOff * ca;
                drawCubeTextured(shader, M, sx, y+0.14f, sz, -8.0f,angle,0,
                                0.025f, 0.20f, 0.015f, texBackpack, strapC, 2, 4.0f, glm::vec2(0.3f, 1.0f));
            }

            // Top carry handle
            drawCubeTextured(shader, M, x, y+0.29f, z, 0,angle,0,
                            0.06f, 0.015f, 0.02f, texBackpack, strapC, 2, 8.0f, glm::vec2(0.3f));

            // Side pockets (small bulges)
            for (int s : {-1, 1}) {
                float spx = x + s * 0.085f * ca;
                float spz = z - s * 0.085f * sa;
                drawCubeTextured(shader, M, spx, y+0.08f, spz, 0,angle,0,
                                0.02f, 0.10f, 0.08f, texBackpack, bpDark, 2, 4.0f, glm::vec2(0.4f));
            }

            // Bottom reinforcement strip
            drawCubeColored(shader, M, x, y+0.005f, z, 0,angle,0,
                            0.16f, 0.01f, 0.10f, bpDark*0.6f, 1.0f, 4.0f, 0.05f);
        };


        drawCubeColored(shader, I, (bodyFX+zoneSecX)*0.5f, GND+0.05f, cz, 0,0,0,
                        zoneSecX-bodyFX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileA, 1.0f, 24.0f, 0.22f);
        drawCubeColored(shader, I, (zoneSecX+zoneLobX)*0.5f, GND+0.05f, cz, 0,0,0,
                        zoneLobX-zoneSecX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileB, 1.0f, 24.0f, 0.22f);
        drawCubeColored(shader, I, (zoneLobX+bodyBX)*0.5f, GND+0.05f, cz, 0,0,0,
                        bodyBX-zoneLobX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileC, 1.0f, 24.0f, 0.22f);

        float colH  = bH - 0.25f;
        float colCY = GND + colH * 0.5f;
        float colXp[2] = {zoneSecX, zoneLobX};
        float colZp[4] = {-10.0f, -3.0f, 3.0f, 10.0f};
        for (int ci = 0; ci < 2; ci++) for (int cj = 0; cj < 4; cj++) {
            setCylI(conc, SH_CONC, SP_CONC);
            drawCylinder(shader, I, colXp[ci], colCY, colZp[cj], 0,0,0, 0.26f, colH, 0.26f);
            drawCubeColored(shader, I, colXp[ci], GND+colH+0.04f, colZp[cj], 0,0,0,
                            0.40f, 0.06f, 0.40f, conc, 1.0f, SH_CONC, SP_CONC);
            drawCubeColored(shader, I, colXp[ci], intFloor+0.06f, colZp[cj], 0,0,0,
                            0.42f, 0.10f, 0.42f, conc, 1.0f, SH_CONC, SP_CONC);
        }

        //part wall
        {
            float wX = zoneSecX;
            float wH = bH - 0.40f;
            float wCY = GND + wH * 0.5f + 0.10f;
            float doorH = 2.40f, doorW = 2.00f;
            float doorZ3[3] = {-7.0f, 0.0f, 7.0f};
            float sL[4] = {-intZmax, -6.0f, 1.0f, 8.0f};
            float sR[4] = { -8.0f,   -1.0f, 6.0f, intZmax};
            for (int s = 0; s < 4; s++) {
                float zc = (sL[s]+sR[s])*0.5f, zw = sR[s]-sL[s];
                if (zw < 0.05f) continue;
                drawCubeTextured(shader, I, wX, wCY, zc, 0,0,0,
                                0.20f, wH, zw, texWall2, partC, 2, SH_WALL, glm::vec2(zw/2.0f, wH/2.0f));
            }

            for (int d = 0; d < 3; d++) {

                float dz = doorZ3[d];
                float hdH = wH - doorH;
                drawCubeTextured(shader, I, wX, intFloor+doorH+hdH*0.5f, dz, 0,0,0,
                                0.20f, hdH, doorW, texWall2, partC, 2, SH_WALL, glm::vec2(doorW/2.0f, hdH/2.0f));
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, wX, intFloor+doorH+hdH*0.5f+0.20f, dz, 0,0,0,
                                0.06f, hdH-0.50f, doorW-0.20f, texHeliBody, glsSec, 0.35f);
                glDepthMask(GL_TRUE);
                for (int side : {-1, 1})
                    drawCubeColored(shader, I, wX, intFloor+doorH*0.5f, dz+side*doorW*0.5f, 0,0,0,
                               0.24f, doorH, 0.10f, frmSec, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, wX, intFloor+doorH+0.04f, dz, 0,0,0,
                                0.24f, 0.08f, doorW+0.12f, frmSec, 1.0f, SH_STEEL, SP_STEEL);
                float archX = wX - 0.40f, archH2 = 2.10f, archW2 = doorW*0.45f;
                setCylI(darkS, 4.0f, 0.08f);
                drawCylinder(shader, I, archX, intFloor+archH2*0.5f, dz-archW2, 0,0,0, 0.10f, archH2, 0.10f);
                drawCylinder(shader, I, archX, intFloor+archH2*0.5f, dz+archW2, 0,0,0, 0.10f, archH2, 0.10f);
                drawCubeColored(shader, I, archX, intFloor+archH2+0.05f, dz, 0,0,0,
                                0.10f, 0.10f, archW2*2.0f+0.12f, darkS, 1.0f, 4.0f, 0.08f);
                float bltX   = wX + 1.50f;
                float bltLen = 1.80f;
                float bltW   = 0.50f;
                float bltH   = 0.52f;
                float bltBot = intFloor;

                // ── Solid base chassis (flat on floor) ──
                drawCubeTextured(shader, I, bltX, bltBot + 0.04f, dz, 0,0,0,
                                bltLen + 0.10f, 0.08f, bltW + 0.12f,
                                texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(2.0f, 1.0f));

                // ── Four vertical support legs (Y from floor up) ──
                for (int lg : {-1, 1}) {
                    float legZ = dz + lg * (bltW * 0.5f - 0.04f);
                    for (int le : {-1, 1}) {
                        float legX = bltX + le * (bltLen * 0.5f - 0.08f);
                        float legCy = bltBot + 0.08f + (bltH - 0.08f) * 0.5f;
                        drawCubeTextured(shader, I, legX, legCy, legZ, 0,0,0,
                                        0.04f, bltH - 0.08f, 0.04f,
                                        texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(0.3f, 1.0f));
                    }
                }

                // ── Horizontal side rails at belt level ──
                for (int sr : {-1, 1}) {
                    float railZ = dz + sr * (bltW * 0.5f - 0.01f);
                    drawCubeTextured(shader, I, bltX, bltBot + bltH + 0.03f, railZ, 0,0,0,
                                    bltLen, 0.04f, 0.03f,
                                    texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(bltLen, 0.3f));
                }

                // ── Rollers at both ends (rotX=90 → cylinder lays along Z = belt width) ──
                float rollerR = 0.045f;
                for (int re : {-1, 1}) {
                    float rolX = bltX + re * (bltLen * 0.5f - 0.02f);
                    drawCylinderTextured(shader, I, rolX, bltBot + bltH + 0.012f, dz,
                                         90.0f, 0.0f, 0.0f,
                                         rollerR, bltW + 0.04f, rollerR,
                                         texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                }

                // ── Animated belt surface ──
                float t = (float)glfwGetTime();
                float beltOff = fmod(t * 0.6f, 2.0f);
                drawCubeTextured(shader, I, bltX, bltBot + bltH + 0.012f, dz, 0,0,0,
                                bltLen - 0.08f, 0.025f, bltW - 0.04f,
                                texConveyerBelt, beltC, 2, 4.0f,
                                glm::vec2(4.0f, 1.0f), true, 1.0f, glm::vec2(beltOff, 0.0f));

                // ── X-ray scanner arch at back end of belt (grounded to floor) ──
                float scanX  = bltX + bltLen * 0.5f - 0.22f;
                float scanH  = bltH + 0.58f;
                float scanDW = bltW + 0.10f;

                for (int ss : {-1, 1}) {
                    drawCubeTextured(shader, I, scanX, bltBot + scanH * 0.5f, dz + ss*(scanDW*0.5f), 0,0,0,
                                    0.44f, scanH, 0.06f,
                                    texDarkPlastic, darkS, 2, 8.0f, glm::vec2(1.0f));
                }
                drawCubeTextured(shader, I, scanX, bltBot + scanH + 0.03f, dz, 0,0,0,
                                0.44f, 0.06f, scanDW + 0.06f,
                                texDarkPlastic, darkS, 2, 8.0f, glm::vec2(1.0f));
                drawCubeTextured(shader, I, scanX + 0.21f, bltBot + scanH * 0.5f, dz, 0,0,0,
                                0.04f, scanH, scanDW,
                                texDarkPlastic, darkS, 2, 8.0f, glm::vec2(1.0f));

                // ── Rubber curtain strips (hang from under top beam, at belt height) ──
                {
                    float curtX  = scanX - 0.21f;
                    float flapH  = scanH - bltH - 0.05f;
                    float flapCy = bltBot + bltH + flapH * 0.5f + 0.02f;
                    float flapW  = bltW / 7.0f;
                    for (int strip = -3; strip <= 3; strip++) {
                        float sz = dz + strip * flapW;
                        drawCubeColored(shader, I, curtX, flapCy, sz, 0,0,0,
                                        0.015f, flapH, flapW * 0.85f,
                                        darkS * 0.55f, 0.88f, 4.0f, 0.02f);
                    }
                }

                // ── Agent monitor (on top of scanner, correctly grounded) ──
                {
                    float mTopY  = bltBot + scanH + 0.06f;
                    float mSideZ = dz + scanDW * 0.5f - 0.04f;
                    drawCubeTextured(shader, I, scanX, mTopY + 0.12f, mSideZ, 0,0,0,
                                    0.02f, 0.22f, 0.02f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(0.5f));
                    drawCubeTextured(shader, I, scanX, mTopY + 0.26f, mSideZ, -18.0f,0,0,
                                    0.025f, 0.17f, 0.22f, texDarkPlastic, darkS, 2, 8.0f, glm::vec2(1.0f));
                    shader.setVec3("material.emissive", scrBl * 0.45f);
                    drawCubeColored(shader, I, scanX - 0.015f, mTopY + 0.26f, mSideZ, -18.0f,0,0,
                                    0.01f, 0.14f, 0.19f, scrBl, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                }

                // ── Animated backpack along belt ──
                float cycle = 6.0f;
                float phase = fmod(t + d * 2.1f, cycle);
                if (phase < 4.0f) {
                    float prog = phase / 4.0f;
                    float bagX = (bltX - bltLen * 0.5f + 0.12f) + prog * (bltLen - 0.24f);
                    drawStaticBackpack(I, bagX, bltBot + bltH + 0.03f, dz, 90.0f);
                }

            }
            drawCubeColored(shader, I, wX, yTop-0.60f, 0.0f, 0,0,0,
                            0.04f, 1.10f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            drawCubeColored(shader, I, wX-0.08f, yTop-1.18f, 0.0f, 0,0,0,
                            0.08f, 0.52f, 4.0f, signBg, 1.0f, SH_WALL, SP_WALL);
            shader.setVec3("material.emissive", signFg * 0.55f);
            drawCubeColored(shader, I, wX-0.12f, yTop-1.18f, 0.0f, 0,0,0,
                            0.04f, 0.30f, 3.60f, signFg, 1.0f, 4.0f, 0.05f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
        }

  //part wall 2
        {
            float wX2 = zoneLobX;
            float wH2 = bH - 0.40f;
            float wCY2 = GND + wH2 * 0.5f + 0.10f;
            float dH2 = 2.40f, dW2 = 2.20f;
            float dZ2[2] = {-5.0f, 5.0f};
            float s2L[3] = {-intZmax, -3.9f,  6.1f};
            float s2R[3] = { -6.1f,    3.9f, intZmax};
            for (int s = 0; s < 3; s++) {
                float zc = (s2L[s]+s2R[s])*0.5f, zw = s2R[s]-s2L[s];
                drawCubeTextured(shader, I, wX2, wCY2, zc, 0,0,0,
                                0.18f, wH2, zw, texWall2, partC, 2, SH_WALL, glm::vec2(zw/2.0f, wH2/2.0f));
            }
            for (int d = 0; d < 2; d++) {
                float dz = dZ2[d];
                float hdH2 = wH2 - dH2;
                drawCubeTextured(shader, I, wX2, intFloor+dH2+hdH2*0.5f, dz, 0,0,0,
                                0.18f, hdH2, dW2, texWall2, partC, 2, SH_WALL, glm::vec2(dW2/2.0f, hdH2/2.0f));
                for (int side : {-1, 1})
                    drawCubeColored(shader, I, wX2, intFloor+dH2*0.5f, dz+side*dW2*0.5f, 0,0,0,
                                    0.22f, dH2, 0.09f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, wX2, intFloor+dH2+0.04f, dz, 0,0,0,
                                0.22f, 0.07f, dW2+0.10f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            }
        }

   //zone 1
        {
            float sgnX = bodyFX + 0.06f;
            float sgnY = intFloor + 2.50f;
            float gZ[2] = {-9.0f, 9.0f};
            for (int g = 0; g < 2; g++) {
                drawCubeColored(shader, I, sgnX, sgnY, gZ[g], 0,0,0,
                                0.08f, 0.65f, 1.40f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, sgnX+0.05f, sgnY, gZ[g], 0,0,0,
                                0.03f, 0.50f, 1.20f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, sgnX+0.05f, sgnY+0.30f, gZ[g], 0,0,0,
                                0.04f, 0.04f, 1.42f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, sgnX+0.05f, sgnY-0.30f, gZ[g], 0,0,0,
                                0.04f, 0.04f, 1.42f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            }
        }

        {
            glm::vec3 deskWd  = {0.48f, 0.35f, 0.22f}; 
            glm::vec3 monit   = {0.08f, 0.08f, 0.10f};
            float gZ[2] = {-9.0f, 9.0f};
            for (int g = 0; g < 2; g++) {
                float pdX = bodyFX + 0.60f;
                float pdZ = gZ[g];

                drawCubeTextured(shader, I, pdX-0.18f, intFloor+0.55f, pdZ, 0,0,0,
                                 0.08f, 1.06f, 1.20f, texDex, deskWd, 2, 12.0f, glm::vec2(0.60f, 0.53f));

                drawCubeTextured(shader, I, pdX+0.10f, intFloor+0.76f, pdZ, 0,0,0,
                                 0.48f, 0.05f, 1.20f, texDex, deskWd, 2, 12.0f, glm::vec2(0.60f, 0.24f));

                for (int s : {-1, 1})
                    drawCubeTextured(shader, I, pdX, intFloor+0.55f, pdZ+s*0.62f, 0,0,0,
                                     0.56f, 1.06f, 0.05f, texDex, deskWd, 2, 12.0f, glm::vec2(0.28f, 0.53f));
 
                drawCubeTextured(shader, I, pdX-0.18f, intFloor+1.10f, pdZ, 0,0,0,
                                 0.12f, 0.04f, 1.26f, texDex, deskWd, 2, 16.0f, glm::vec2(0.63f, 0.06f));
         
                drawCubeColored(shader, I, pdX+0.14f, intFloor+0.96f, pdZ-0.15f, 0,0,0,
                                0.06f, 0.32f, 0.40f, monit, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.40f);
                drawCubeColored(shader, I, pdX+0.11f, intFloor+0.98f, pdZ-0.15f, 0,0,0,
                                0.03f, 0.24f, 0.34f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
        
                drawCubeColored(shader, I, pdX+0.14f, intFloor+0.80f, pdZ-0.15f, 0,0,0,
                                0.04f, 0.06f, 0.12f, monit, 1.0f, 4.0f, 0.06f);
         
                drawCubeColored(shader, I, pdX+0.08f, intFloor+0.80f, pdZ+0.10f, 0,0,0,
                                0.22f, 0.02f, 0.18f, darkS, 1.0f, 4.0f, 0.05f);
           
                drawCubeColored(shader, I, pdX-0.14f, intFloor+1.14f, pdZ+0.30f, 0,0,0,
                                0.10f, 0.08f, 0.14f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.40f);
                drawCubeColored(shader, I, pdX-0.14f, intFloor+1.20f, pdZ+0.30f, 0,0,0,
                                0.06f, 0.02f, 0.10f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
              
                drawCylinderTextured(shader, I, pdX+0.30f, intFloor+0.30f, pdZ, 0,0,0, 0.06f, 0.54f, 0.06f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                drawCubeTextured(shader, I, pdX+0.30f, intFloor+0.60f, pdZ, 0,0,0,
                                0.30f, 0.05f, 0.30f, texChairFabric, seatA, 2, 8.0f, glm::vec2(1.0f));

            
                for (int leg = 0; leg < 5; leg++) {
                    float a = leg * 72.0f;
                    float dx = 0.14f * sin(glm::radians(a));
                    float dz2 = 0.14f * cos(glm::radians(a));
                    drawCubeTextured(shader, I, pdX+0.30f+dx, intFloor+0.04f, pdZ+dz2, 0,0,0,
                                    0.04f, 0.06f, 0.04f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                }
            }
        }

        {
            glm::vec3 potBrn = {0.55f, 0.35f, 0.20f};
            glm::vec3 plantG = {0.18f, 0.55f, 0.15f};
            glm::vec3 cushion = {0.15f, 0.30f, 0.60f};    
            glm::vec3 seatShell = {0.22f, 0.24f, 0.28f};   
            float rowXs[3] = {14.80f, 16.80f, 18.80f};
            float grpZ[6] = {-12.0f, -7.5f, -3.0f, 3.0f, 7.5f, 12.0f};
            float beamW = 3.60f, sSpc = 0.80f;
            for (int rr = 0; rr < 3; rr++) {
                float seatX = rowXs[rr];
                float bkDir = (rr < 2) ? 1.0f : -1.0f;
                for (int g = 0; g < 6; g++) {
                    float gz = grpZ[g];
                  
                    drawCubeTextured(shader, I, seatX, intFloor+0.38f, gz, 0,0,0,
                                    0.04f, 0.04f, beamW, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                  
                    for (float lz : {gz-beamW*0.45f, gz, gz+beamW*0.45f}) {
                        setCylI(sfram, SH_STEEL, SP_STEEL);
                        drawCylinderTextured(shader, I, seatX, intFloor+0.19f, lz, 0,0,0, 0.05f, 0.38f, 0.05f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                        drawCubeTextured(shader, I, seatX, intFloor+0.02f, lz, 0,0,0,
                                        0.18f, 0.03f, 0.10f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                    }
                    for (int s = 0; s < 4; s++) {
                        float sz = gz - 1.2f + s * sSpc;
                        drawCubeTextured(shader, I, seatX, intFloor+0.42f, sz, 0,0,0,
                                        0.38f, 0.04f, 0.48f, texDarkPlastic, seatShell, 2, 8.0f, glm::vec2(1.0f));

                        drawCubeTextured(shader, I, seatX, intFloor+0.46f, sz, 0,0,0,
                                        0.32f, 0.04f, 0.42f, texChairFabric, cushion, 2, 8.0f, glm::vec2(1.0f));

                        drawCubeTextured(shader, I, seatX+bkDir*0.16f, intFloor+0.72f, sz, 0,0,0,
                                        0.04f, 0.48f, 0.48f, texDarkPlastic, seatShell, 2, 8.0f, glm::vec2(1.0f));

                        drawCubeTextured(shader, I, seatX+bkDir*0.14f, intFloor+0.72f, sz, 0,0,0,
                                        0.03f, 0.38f, 0.40f, texChairFabric, cushion, 2, 8.0f, glm::vec2(1.0f));

                        for (int ar : {-1, 1})
                            drawCubeTextured(shader, I, seatX, intFloor+0.52f, sz+(float)ar*0.26f, 0,0,0,
                                            0.26f, 0.03f, 0.03f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                    }

                    float chgZ = gz + beamW * 0.5f + 0.10f;
                    drawCubeTextured(shader, I, seatX, intFloor+0.50f, chgZ, 0,0,0,
                                    0.12f, 0.04f, 0.12f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                    drawCubeTextured(shader, I, seatX, intFloor+0.40f, chgZ, 0,0,0,
                                    0.08f, 0.16f, 0.08f, texDarkPlastic, darkS, 2, 4.0f, glm::vec2(1.0f));


                    shader.setVec3("material.emissive", scrGn * 0.40f);
                    drawCubeColored(shader, I, seatX-0.05f, intFloor+0.44f, chgZ, 0,0,0,
                                    0.02f, 0.02f, 0.06f, scrGn, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                }
            }

            float plantX[2] = {14.50f, 15.90f};
            float plantZ[4] = {-10.5f, -5.0f, 5.0f, 10.5f};
            for (int px = 0; px < 2; px++) for (int pz = 0; pz < 4; pz++) {
                float ppx = plantX[px], ppz = plantZ[pz];
                setCylI(potBrn, 8.0f, 0.10f);
                drawCylinder(shader, I, ppx, intFloor+0.20f, ppz, 0,0,0, 0.22f, 0.36f, 0.22f);
                drawCubeColored(shader, I, ppx, intFloor+0.40f, ppz, 0,0,0,
                                0.50f, 0.04f, 0.50f, potBrn, 1.0f, 8.0f, 0.10f);
                drawCubeColored(shader, I, ppx, intFloor+0.42f, ppz, 0,0,0,
                                0.42f, 0.02f, 0.42f, glm::vec3(0.28f,0.20f,0.12f), 1.0f, 2.0f, 0.02f);
                drawHalfSphere(shader, I, ppx, intFloor+0.48f, ppz, 0,0,0,
                               0.40f, 0.32f, 0.40f, plantG);
                drawHalfSphere(shader, I, ppx+0.08f, intFloor+0.62f, ppz-0.06f, 0,0,0,
                               0.28f, 0.22f, 0.28f, plantG * 1.1f);
            }

            glm::vec3 trashC = {0.35f, 0.36f, 0.38f};
            glm::vec3 recycleC = {0.12f, 0.50f, 0.22f};
            float trashZ[3] = {-9.0f, 0.0f, 9.0f};
            for (int t = 0; t < 3; t++) {
                float tz2 = trashZ[t];
                setCylI(trashC, 8.0f, 0.12f);
                drawCylinder(shader, I, 14.20f, intFloor+0.28f, tz2, 0,0,0, 0.20f, 0.52f, 0.20f);
                drawHalfSphere(shader, I, 14.20f, intFloor+0.55f, tz2, 0,0,0,
                               0.22f, 0.08f, 0.22f, trashC * 0.8f);
                setCylI(recycleC, 8.0f, 0.12f);
                drawCylinder(shader, I, 14.20f, intFloor+0.28f, tz2+0.50f, 0,0,0, 0.20f, 0.52f, 0.20f);
                drawHalfSphere(shader, I, 14.20f, intFloor+0.55f, tz2+0.50f, 0,0,0,
                               0.22f, 0.08f, 0.22f, recycleC * 0.8f);
                drawCubeColored(shader, I, 14.00f, intFloor+0.35f, tz2, 0,0,0,
                                0.02f, 0.12f, 0.14f, glm::vec3(0.90f), 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, 14.00f, intFloor+0.35f, tz2+0.50f, 0,0,0,
                                0.02f, 0.12f, 0.14f, recycleC*0.6f, 1.0f, 4.0f, 0.05f);
            }

            float signX2 = 15.20f;
            glm::vec3 signYel = {0.95f, 0.85f, 0.10f};
            for (float sz : {-5.0f, 5.0f}) {
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, signX2, intFloor+1.20f, sz, 0,0,0, 0.05f, 2.30f, 0.05f);
                drawCubeColored(shader, I, signX2, intFloor+2.30f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, signYel, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, signX2, intFloor+2.06f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, accent, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, signX2, intFloor+1.82f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, scrBl, 1.0f, 4.0f, 0.05f);
                drawTriPrism(shader, I, signX2, intFloor+2.30f, sz,
                             0, 0, -90,
                             0.30f, 0.60f, 0.20f, signYel);
            }

            {
                glm::vec3 kioskWd = {0.52f, 0.38f, 0.24f};
                glm::vec3 menuBg  = {0.06f, 0.06f, 0.08f};
                float kX = 17.50f, kZ = -12.0f;
                drawCubeTextured(shader, I, kX, intFloor+0.50f, kZ, 0,0,0,
                                 1.20f, 0.96f, 1.80f, texDex, kioskWd, 2, 12.0f, glm::vec2(0.90f, 0.48f));
                drawCubeTextured(shader, I, kX, intFloor+1.00f, kZ, 0,0,0,
                                 1.26f, 0.04f, 1.86f, texDex, kioskWd, 2, 16.0f, glm::vec2(0.63f, 0.93f));
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, kX-0.30f, intFloor+1.22f, kZ, 0,0,0,
                                0.04f, 0.40f, 1.60f, texHeliBody, glass, 0.35f);
                glDepthMask(GL_TRUE);
                drawCubeColored(shader, I, kX+0.62f, intFloor+1.80f, kZ, 0,0,0,
                               0.06f, 0.90f, 1.40f, menuBg, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", glm::vec3(0.90f,0.85f,0.70f) * 0.40f);
                drawCubeColored(shader, I, kX+0.59f, intFloor+1.80f, kZ, 0,0,0,
                                0.03f, 0.78f, 1.30f, glm::vec3(0.90f,0.85f,0.70f), 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, kX+0.20f, intFloor+1.18f, kZ-0.40f, 0,0,0,
                                0.28f, 0.32f, 0.24f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, kX+0.20f, intFloor+1.36f, kZ-0.40f, 0,0,0,
                                0.30f, 0.04f, 0.26f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                for (int st = -1; st <= 1; st++) {
                    float stZ = kZ + st * 0.70f;
                    setCylI(sfram, SH_STEEL, SP_STEEL);
                    drawCylinder(shader, I, kX-0.70f, intFloor+0.34f, stZ, 0,0,0, 0.05f, 0.62f, 0.05f);
                    drawCubeColored(shader, I, kX-0.70f, intFloor+0.68f, stZ, 0,0,0,
                                    0.28f, 0.04f, 0.28f, seatA, 1.0f, 8.0f, 0.06f);
                    drawCubeColored(shader, I, kX-0.70f, intFloor+0.24f, stZ, 0,0,0,
                                    0.22f, 0.03f, 0.22f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                }
            }

            {
                float chX = 14.00f;
                float chZ2[2] = {-1.5f, 1.5f};
                for (float cz3 : chZ2) {
                    setCylI(darkS, 4.0f, 0.06f);
                    drawCylinder(shader, I, chX, intFloor+0.60f, cz3, 0,0,0, 0.14f, 1.14f, 0.14f);
                    drawCubeColored(shader, I, chX, intFloor+0.90f, cz3, 0,0,0,
                                    0.40f, 0.04f, 0.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    for (int side = 0; side < 4; side++) {
                        float a = side * 90.0f;
                        float dx = 0.16f * sin(glm::radians(a));
                        float dz = 0.16f * cos(glm::radians(a));
                        shader.setVec3("material.emissive", scrBl * 0.25f);
                        drawCubeColored(shader, I, chX+dx, intFloor+0.70f, cz3+dz, 0,0,0,
                                        0.08f, 0.10f, 0.08f, scrBl, 1.0f, 4.0f, 0.05f);
                        shader.setVec3("material.emissive", glm::vec3(0.0f));
                    }
                    drawHalfSphere(shader, I, chX, intFloor+1.18f, cz3, 0,0,0,
                                   0.16f, 0.08f, 0.16f, sfram);
                }
            }

            {
                glm::vec3 vendC = {0.18f, 0.20f, 0.24f};
                float vmX = 13.80f;
                float vmZ2[2] = {6.0f, 8.0f};
                for (int v = 0; v < 2; v++) {
                    float vz = vmZ2[v];
                    drawCubeColored(shader, I, vmX, intFloor+0.90f, vz, 0,0,0,
                                    0.56f, 1.74f, 0.80f, vendC, 1.0f, 4.0f, 0.06f);
                    glDepthMask(GL_FALSE);
                    drawGlassPanel(shader, I, vmX-0.29f, intFloor+1.10f, vz, 0,0,0,
                                    0.04f, 1.10f, 0.70f, texHeliBody, glass, 0.35f);
                    glDepthMask(GL_TRUE);
                    for (int sh = 0; sh < 4; sh++)
                        drawCubeColored(shader, I, vmX, intFloor+0.40f+sh*0.36f, vz, 0,0,0,
                               0.48f, 0.03f, 0.72f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, vmX-0.29f, intFloor+0.60f, vz+0.25f, 0,0,0,
                                    0.06f, 0.20f, 0.14f, darkS, 1.0f, 4.0f, 0.06f);
                    shader.setVec3("material.emissive", scrGn * 0.35f);
                    drawCubeColored(shader, I, vmX-0.33f, intFloor+0.64f, vz+0.25f, 0,0,0,
                                    0.02f, 0.08f, 0.10f, scrGn, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                    drawCubeColored(shader, I, vmX-0.22f, intFloor+0.14f, vz, 0,0,0,
                                    0.10f, 0.24f, 0.50f, vendC*0.7f, 1.0f, 4.0f, 0.04f);
                }
            }
        }

      
        {
            glm::vec3 deskWd  = {0.48f, 0.35f, 0.22f};
            float ckX  = 27.00f;
            float ckZW = 20.0f;
            float ckZ0 = -2.0f;

            float frontH = 1.10f;
            drawCubeTextured(shader, I, ckX-0.28f, intFloor+frontH*0.5f, ckZ0, 0,0,0,
                             0.08f, frontH, ckZW, texDex, cntr, 2, 12.0f, glm::vec2(ckZW*0.25f, frontH*0.5f));
            float workH = 0.78f;
            drawCubeTextured(shader, I, ckX+0.10f, intFloor+workH*0.5f, ckZ0, 0,0,0,
                             0.68f, workH, ckZW, texDex, cntr, 2, 12.0f, glm::vec2(ckZW*0.25f, workH*0.5f));
            drawCubeTextured(shader, I, ckX-0.28f, intFloor+frontH+0.03f, ckZ0, 0,0,0,
                             0.16f, 0.04f, ckZW+0.10f, texDex, cntr, 2, 16.0f, glm::vec2((ckZW+0.10f)*0.25f, 0.08f));
            drawCubeTextured(shader, I, ckX+0.10f, intFloor+workH+0.02f, ckZ0, 0,0,0,
                             0.72f, 0.03f, ckZW+0.06f, texDex, cntr, 2, 16.0f, glm::vec2((ckZW+0.06f)*0.25f, 0.36f));
            glDepthMask(GL_FALSE);
            drawGlassPanel(shader, I, ckX-0.28f, intFloor+frontH+0.30f, ckZ0, 0,0,0,
                            0.04f, 0.50f, ckZW, texHeliBody, glsSec, 0.35f);
            glDepthMask(GL_TRUE);
            drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.56f, ckZ0, 0,0,0,
                               0.05f, 0.03f, ckZW+0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            drawCubeColored(shader, I, ckX-0.28f, intFloor+0.05f, ckZ0, 0,0,0,
                            0.10f, 0.08f, ckZW, darkS, 1.0f, 4.0f, 0.06f);

            int nAg = 8;
            float agSpc = 2.50f;
            float agZ0 = ckZ0 - ckZW*0.5f + 1.25f;
            float deskTop = intFloor + workH + 0.02f;  

            glm::vec3 monBez  = {0.06f, 0.06f, 0.08f};   
            glm::vec3 monBack = {0.12f, 0.13f, 0.16f};    
            glm::vec3 kbBody  = {0.14f, 0.14f, 0.16f};    
            glm::vec3 kbKeys  = {0.22f, 0.22f, 0.24f};    
            glm::vec3 msBody  = {0.10f, 0.10f, 0.12f};    
            glm::vec3 prnBody = {0.88f, 0.86f, 0.84f};    
            glm::vec3 prnSlot = {0.20f, 0.20f, 0.22f};    
            glm::vec3 tagPrn  = {0.16f, 0.18f, 0.22f};    
            glm::vec3 padCol  = {0.18f, 0.20f, 0.24f};   
            glm::vec3 cblGrey = {0.30f, 0.30f, 0.32f};    
            glm::vec3 penCup  = {0.50f, 0.48f, 0.46f};    
            glm::vec3 headrst = {0.12f, 0.16f, 0.22f};    

            for (int a = 0; a < nAg; a++) {
                float az = agZ0 + a * agSpc;

                float partZ = az - agSpc * 0.5f;
                drawCubeColored(shader, I, ckX+0.06f, deskTop+0.02f, partZ, 0,0,0,
                                0.56f, 0.03f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, ckX+0.06f, deskTop+0.54f, partZ, 0,0,0,
                                0.56f, 0.03f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, ckX+0.06f, deskTop+0.28f, partZ, 0,0,0,
                                0.54f, 0.48f, 0.03f, texHeliBody, glsSec, 0.35f);
                glDepthMask(GL_TRUE);
                for (int pe : {-1, 1})
                    drawCubeColored(shader, I, ckX+0.06f+pe*0.27f, deskTop+0.28f, partZ, 0,0,0,
                               0.03f, 0.54f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);

                float monX = ckX + 0.16f;   
                float monZ = az;             
                drawCubeColored(shader, I, monX+0.04f, deskTop+0.02f, monZ, 0,0,0,
                                0.08f, 0.03f, 0.10f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, monX+0.04f, deskTop+0.08f, monZ, 0,0,0,
                             0.025f, 0.12f, 0.025f);
                drawCubeColored(shader, I, monX+0.10f, deskTop+0.14f, monZ, 0,0,0,
                                0.12f, 0.03f, 0.03f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawHalfSphere(shader, I, monX+0.14f, deskTop+0.15f, monZ, 0,0,0,
                               0.025f, 0.025f, 0.025f, sfram);
                drawCubeColored(shader, I, monX+0.12f, deskTop+0.30f, monZ, 0,0,0,
                                0.04f, 0.28f, 0.42f, monBack, 1.0f, 8.0f, 0.10f);
                drawCubeColored(shader, I, monX+0.145f, deskTop+0.30f, monZ, 0,0,0,
                                0.02f, 0.30f, 0.44f, monBez, 1.0f, 4.0f, 0.06f);
                drawCubeTextured(shader, I, monX+0.156f, deskTop+0.30f, monZ, 0,0,0,
                                 0.008f, 0.26f, 0.38f, texMonitor, glm::vec3(1.0f), 1, 4.0f, glm::vec2(1.0f),
                                 true, 1.0f, glm::vec2(0.0f), glm::vec3(0.15f));
                drawCubeColored(shader, I, monX+0.145f, deskTop+0.16f, monZ, 0,0,0,
                                0.02f, 0.02f, 0.44f, monBez, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.60f);
                drawCubeColored(shader, I, monX+0.158f, deskTop+0.165f, monZ+0.16f, 0,0,0,
                                0.004f, 0.008f, 0.008f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                float kbX = ckX + 0.30f;   
                float kbZ = az;            
                glm::vec3 kbCol = {0.14f, 0.14f, 0.16f};
                drawCubeColored(shader, I, kbX, deskTop+0.012f, kbZ, 0,0,0,
                                0.12f, 0.018f, 0.24f, kbCol, 1.0f, 4.0f, 0.05f);
                drawFlatTex(shader, I, kbX, deskTop+0.0215f, kbZ, 0.235f, 0.115f, texWorkKB, glm::vec3(1.0f), 0.0f, -90.0f, 0.0f);

                float msX = kbX;
                float msZ = az + 0.26f;
                glm::vec3 msCol = {0.30f, 0.30f, 0.32f};
                drawCubeColored(shader, I, msX, deskTop+0.004f, msZ, 0,0,0,
                                0.20f, 0.004f, 0.20f, padCol, 1.0f, 2.0f, 0.03f);
                drawHalfSphereTextured(shader, I, msX, deskTop+0.006f, msZ, 0, 0.0f, 0,
                               0.10f, 0.04f, 0.05f, texWorkMouse, glm::vec3(1.0f), 32.0f, glm::vec2(1.0f));

                float bpX = ckX + 0.30f, bpZ = az - 0.38f;
                
                auto drawAtlasPrn = [&](float cx, float cy, float cz, float wX, float hY, float wZ) {
                    float u1 = 0.25f, u2 = 0.50f, u3 = 0.75f;
                    float v1 = 0.333f, v2 = 0.666f;

                    // Top (u:0.25-0.5, v:v2-1.0)
                    drawFlatTexRemap(shader, I, cx, cy+hY/2, cz, 0.0f, 0.0f, 0.0f, wX, 1.0f, wZ, u1, 1.0f, u2, v2, texWorkPrinter, glm::vec3(1.0f));
                    // Bottom (u:0.25-0.5, v:0-v1)
                    drawFlatTexRemap(shader, I, cx, cy-hY/2, cz, 180.0f, 0.0f, 0.0f, wX, 1.0f, wZ, u1, v1, u2, 0.0f, texWorkPrinter, glm::vec3(1.0f));
                    
                    // Front (u:0.25-0.5, v:v1-v2) -> Normal +Z (Faces the chair)
                    drawFlatTexRemap(shader, I, cx, cy, cz+wZ/2, 90.0f, 0.0f, 0.0f, wX, 1.0f, hY, u1, v2, u2, v1, texWorkPrinter, glm::vec3(1.0f));
                    // Back (u:0.75-1.0, v:v1-v2) -> Normal -Z (Faces the window)
                    drawFlatTexRemap(shader, I, cx, cy, cz-wZ/2, -90.0f, 0.0f, 0.0f, wX, 1.0f, hY, u3, v2, 1.0f, v1, texWorkPrinter, glm::vec3(1.0f));
                    // Left (u:0.0-0.25, v:v1-v2) -> Normal -X (Faces the monitor)
                    drawFlatTexRemap(shader, I, cx-wX/2, cy, cz, 0.0f, 0.0f, 90.0f, hY, 1.0f, wZ, 0.0f, v2, u1, v1, texWorkPrinter, glm::vec3(1.0f));
                    // Right (u:0.5-0.75, v:v1-v2) -> Normal +X (Away from monitor)
                    drawFlatTexRemap(shader, I, cx+wX/2, cy, cz, 0.0f, 0.0f, -90.0f, hY, 1.0f, wZ, u2, v2, u3, v1, texWorkPrinter, glm::vec3(1.0f));
                };
                
                // Draw Base (0.28, 0.12, 0.22)
                drawAtlasPrn(bpX, deskTop+0.06f, bpZ, 0.28f, 0.12f, 0.22f);
                // Draw Top Lid (0.28, 0.02, 0.22) on top
                drawAtlasPrn(bpX, deskTop+0.13f, bpZ, 0.28f, 0.02f, 0.22f);
                drawCubeColored(shader, I, bpX-0.10f, deskTop+0.10f, bpZ, 0,0,0,
                                0.03f, 0.02f, 0.20f, prnSlot, 1.0f, 2.0f, 0.03f);
                drawCubeColored(shader, I, bpX+0.10f, deskTop+0.16f, bpZ, 0,0,0,
                                0.04f, 0.04f, 0.24f, prnBody*0.90f, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, bpX+0.10f, deskTop+0.17f, bpZ, 0,0,0,
                                0.03f, 0.02f, 0.22f, glm::vec3(0.96f), 1.0f, 2.0f, 0.02f);
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, bpX-0.08f, deskTop+0.14f, bpZ+0.08f, 0,0,0,
                                0.02f, 0.010f, 0.04f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                for (int btn : {-1, 1})
                    drawCubeColored(shader, I, bpX-0.10f, deskTop+0.12f, bpZ+btn*0.06f, 0,0,0,
                                    0.008f, 0.010f, 0.020f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, bpX+0.12f, deskTop+0.04f, bpZ-0.10f, 0,0,0,
                                0.04f, 0.008f, 0.010f, cblGrey, 1.0f, 2.0f, 0.03f);

                float tpX = ckX + 0.30f, tpZ = az + 0.54f;
                drawCubeColored(shader, I, tpX, deskTop+0.06f, tpZ, 0,0,0,
                                0.16f, 0.10f, 0.20f, tagPrn, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, tpX, deskTop+0.115f, tpZ, 0,0,0,
                                0.16f, 0.01f, 0.20f, tagPrn*1.1f, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, tpX-0.08f, deskTop+0.07f, tpZ, 0,0,0,
                                0.02f, 0.02f, 0.14f, prnSlot, 1.0f, 2.0f, 0.03f);
                glm::vec3 ambLED = {0.95f, 0.70f, 0.10f};
                shader.setVec3("material.emissive", ambLED * 0.45f);
                drawCubeColored(shader, I, tpX-0.065f, deskTop+0.10f, tpZ+0.06f, 0,0,0,
                                0.006f, 0.006f, 0.006f, ambLED, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                setCylI(glm::vec3(0.90f), 4.0f, 0.05f);
                drawCylinder(shader, I, tpX+0.02f, deskTop+0.06f, tpZ, 0,0,
                             glm::radians(90.0f), 0.03f, 0.12f, 0.03f);

                float scX = ckX - 0.60f, scZ = az;
                drawCubeColored(shader, I, scX, intFloor+0.02f, scZ, 0,0,0,
                                0.60f, 0.03f, 0.72f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, scX, intFloor+0.05f, scZ, 0,0,0,
                                0.54f, 0.03f, 0.66f, darkS, 1.0f, 4.0f, 0.05f);
                for (int dp = -2; dp <= 2; dp++)
                    drawCubeColored(shader, I, scX+dp*0.10f, intFloor+0.068f, scZ, 0,0,0,
                                    0.02f, 0.003f, 0.60f, sfram, 1.0f, 4.0f, 0.05f);
                for (int bs : {-1, 1})
                    drawCubeColored(shader, I, scX, intFloor+0.10f, scZ+bs*0.34f, 0,0,0,
                                    0.54f, 0.06f, 0.02f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                float dpX = scX - 0.22f, dpZ = scZ - 0.32f;
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, dpX, intFloor+0.22f, dpZ, 0,0,0, 0.02f, 0.38f, 0.02f);
                drawCubeColored(shader, I, dpX, intFloor+0.42f, dpZ, 0,0,0,
                                0.10f, 0.06f, 0.08f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, dpX-0.052f, intFloor+0.42f, dpZ, 0,0,0,
                                0.005f, 0.04f, 0.06f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                float chX = ckX + 0.92f, chZ = az;
                glm::mat4 chairM = glm::translate(I, glm::vec3(chX, 0.0f, chZ));
                chairM = glm::rotate(chairM, glm::radians(chairAngle ? chairAngle[a] : 0.0f), glm::vec3(0,1,0));
                chairM = glm::translate(chairM, glm::vec3(-chX, 0.0f, -chZ));
                
                for (int leg = 0; leg < 5; leg++) {
                    float ang = leg * 72.0f;
                    float dx = 0.18f * sin(glm::radians(ang));
                    float dz = 0.18f * cos(glm::radians(ang));
                    drawCubeTextured(shader, chairM, chX+dx*0.5f, intFloor+0.03f, chZ+dz*0.5f, 0,ang,0,
                                    0.03f, 0.03f, 0.18f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                    drawCylinderTextured(shader, chairM, chX+dx, intFloor+0.025f, chZ+dz, 0,0,
                                 glm::radians(90.0f), 0.02f, 0.02f, 0.02f, texDarkPlastic, darkS, 2, 4.0f, glm::vec2(1.0f));

                }
                drawCylinderTextured(shader, chairM, chX, intFloor+0.16f, chZ, 0,0,0, 0.03f, 0.26f, 0.03f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                drawCylinderTextured(shader, chairM, chX, intFloor+0.25f, chZ, 0,0,0, 0.04f, 0.14f, 0.04f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                drawCubeTextured(shader, chairM, chX, intFloor+0.35f, chZ, 0,0,0,
                                0.20f, 0.03f, 0.20f, texDarkPlastic, darkS, 2, 4.0f, glm::vec2(1.0f));

                drawCubeTextured(shader, chairM, chX, intFloor+0.40f, chZ, 0,0,0,
                                0.36f, 0.06f, 0.38f, texChairFabric, seatA, 2, 8.0f, glm::vec2(1.0f));
                drawHalfSphere(shader, chairM, chX-0.16f, intFloor+0.41f, chZ, 0,0,0,
                               0.04f, 0.025f, 0.18f, seatA);
                drawCubeTextured(shader, chairM, chX+0.18f, intFloor+0.55f, chZ, 0,0,0,
                                0.03f, 0.26f, 0.04f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                drawCubeTextured(shader, chairM, chX+0.20f, intFloor+0.68f, chZ, 0,0,0,
                                0.04f, 0.36f, 0.34f, texChairFabric, seatA, 2, 8.0f, glm::vec2(1.0f));

                drawHalfSphere(shader, chairM, chX+0.17f, intFloor+0.62f, chZ, 180,0,0,
                               0.03f, 0.06f, 0.14f, seatA);
                drawCubeTextured(shader, chairM, chX+0.20f, intFloor+0.92f, chZ, 0,0,0,
                                0.04f, 0.10f, 0.22f, texDarkPlastic, headrst, 2, 8.0f, glm::vec2(1.0f));
                drawHalfSphere(shader, chairM, chX+0.17f, intFloor+0.92f, chZ, 180,0,0,
                               0.02f, 0.04f, 0.10f, headrst);
                for (int hp : {-1, 1})
                    drawCubeTextured(shader, chairM, chX+0.20f, intFloor+0.86f, chZ+hp*0.08f, 0,0,0,
                                    0.02f, 0.04f, 0.02f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                for (int s : {-1, 1}) {
                    float armZ = chZ + s * 0.20f;
                    drawCubeTextured(shader, chairM, chX+0.08f, intFloor+0.50f, armZ, 0,0,0,
                                    0.03f, 0.20f, 0.03f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                    drawCubeTextured(shader, chairM, chX+0.04f, intFloor+0.61f, armZ, 0,0,0,
                                    0.14f, 0.025f, 0.05f, texDarkPlastic, darkS, 2, 4.0f, glm::vec2(1.0f));
                    drawHalfSphere(shader, chairM, chX+0.04f, intFloor+0.624f, armZ, 0,0,0,
                                   0.07f, 0.008f, 0.025f, darkS);

                }


                float dhX = ckX + 0.36f, dhZ = az - 0.54f;
                drawCubeColored(shader, I, dhX, deskTop+0.06f, dhZ, 0,0,0,
                                0.14f, 0.10f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, dhX, deskTop+0.12f, dhZ-0.01f, 0,0,0,
                                0.12f, 0.16f, 0.02f, glm::vec3(0.94f), 1.0f, 4.0f, 0.04f);

                
                drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.04f, 0.18f, 0.24f, signBg, 1.0f, SH_WALL, SP_WALL);
                drawCubeColored(shader, I, ckX-0.29f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.02f, 0.20f, 0.26f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, ckX-0.31f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.008f, 0.12f, 0.18f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawHalfSphere(shader, I, ckX-0.28f, intFloor+frontH+0.52f, az, 180,0,0,
                               0.04f, 0.02f, 0.04f, glm::vec3(0.95f,0.92f,0.80f));

                setCylI(darkS, 4.0f, 0.06f);
                drawCylinder(shader, I, ckX+0.20f, deskTop+0.005f, az+0.40f, 0,0,0,
                             0.03f, 0.008f, 0.03f);
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, ckX+0.20f, deskTop+0.008f, az+0.40f, 0,0,0,
                             0.035f, 0.004f, 0.035f);
            }

            {
                glm::vec3 stanchC = {0.60f, 0.58f, 0.56f};
                glm::vec3 beltBlue = {0.10f, 0.25f, 0.55f};
                float qX = ckX - 1.80f;  
                for (int lane = 0; lane < 4; lane++) {
                    float lz = -8.0f + lane * 4.5f;
                    for (int post = 0; post < 5; post++) {
                        float px = qX - post * 0.90f;
                        setCylI(stanchC, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, px, intFloor+0.42f, lz, 0,0,0, 0.05f, 0.80f, 0.05f);
                        drawCubeColored(shader, I, px, intFloor+0.03f, lz, 0,0,0,
                                        0.24f, 0.04f, 0.24f, stanchC, 1.0f, SH_STEEL, SP_STEEL);
                        drawHalfSphere(shader, I, px, intFloor+0.84f, lz, 0,0,0,
                                       0.06f, 0.04f, 0.06f, stanchC);
                        if (post < 4)
                            drawCubeColored(shader, I, px-0.45f, intFloor+0.72f, lz, 0,0,0,
                                            0.90f, 0.04f, 0.02f, beltBlue, 1.0f, 4.0f, 0.05f);
                    }
                }
            }

            {
                float bdX = ckX - 0.70f;
                float bdY = yTop - 1.20f;
                setCylI(sfram, SH_STEEL, SP_STEEL);
                for (float hz : {-8.0f, -4.0f, 0.0f, 4.0f, 8.0f}) {
                    drawCylinder(shader, I, bdX, yTop-0.55f, hz, 0,0,0, 0.03f, 1.10f, 0.03f);
                }
                drawCubeColored(shader, I, bdX, bdY, ckZ0, 0,0,0,
                                0.12f, 0.80f, 18.0f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.55f);
                drawCubeColored(shader, I, bdX-0.07f, bdY, ckZ0, 0,0,0,
                                0.03f, 0.65f, 17.5f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, bdX-0.07f, bdY+0.36f, ckZ0, 0,0,0,
                                0.04f, 0.06f, 17.5f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.60f);
                drawCubeColored(shader, I, bdX-0.09f, bdY+0.36f, ckZ0, 0,0,0,
                                0.02f, 0.04f, 4.0f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            {
                float kx2 = zoneSecX + 1.40f;
                float kzA[6] = {-9.0f, -6.0f, -3.0f, 3.0f, 6.0f, 9.0f};
                for (int k = 0; k < 6; k++) {
                    float kz2 = kzA[k];
                    setCylI(sfram, SH_STEEL, SP_STEEL);
                    drawCylinder(shader, I, kx2, intFloor+0.28f, kz2, 0,0,0, 0.18f, 0.50f, 0.18f);
                    drawCubeColored(shader, I, kx2, intFloor+0.03f, kz2, 0,0,0,
                                    0.36f, 0.04f, 0.36f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, kx2, intFloor+1.20f, kz2, 0,0,0,
                                    0.24f, 1.34f, 0.30f, darkS, 1.0f, 4.0f, 0.06f);
                    shader.setVec3("material.emissive", scrBl * 0.45f);
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+1.30f, kz2, 0,0,0,
                                    0.04f, 0.50f, 0.24f, scrBl, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.90f, kz2, 0,0,0,
                                    0.06f, 0.08f, 0.14f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.72f, kz2, 0,0,0,
                                    0.06f, 0.04f, 0.18f, darkS, 1.0f, 4.0f, 0.05f);
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.62f, kz2, 0,0,0,
                                    0.06f, 0.04f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                }
            }

        }

        {
            {
                float infoX = zoneLobX + 0.80f;
                float infoH = 0.90f;
                glm::vec3 infoDsk = {0.70f, 0.68f, 0.65f};
                float infoR = 0.80f;
                for (int seg = 0; seg < 6; seg++) {
                    float a1 = seg * 60.0f;
                    float dx = infoR * 0.86f * sin(glm::radians(a1));
                    float dz2 = infoR * 0.86f * cos(glm::radians(a1));
                    drawCubeTextured(shader, I, infoX+dx, intFloor+infoH*0.5f, cz+dz2, 0,a1,0,
                                     0.08f, infoH, infoR*0.95f, texDex, infoDsk, 2, 12.0f, glm::vec2(infoR*0.95f*0.5f, infoH*0.5f));
                }
                drawCubeTextured(shader, I, infoX, intFloor+infoH+0.03f, cz, 0,0,0,
                                 infoR*2.0f, 0.05f, infoR*2.0f, texDex, infoDsk, 2, 16.0f, glm::vec2(infoR, infoR));
                drawCubeColored(shader, I, infoX+0.20f, intFloor+infoH+0.24f, cz, 0,0,0,
                                0.06f, 0.30f, 0.38f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.40f);
                drawCubeColored(shader, I, infoX+0.24f, intFloor+infoH+0.24f, cz, 0,0,0,
                                0.03f, 0.24f, 0.32f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, infoX, intFloor+infoH+0.04f, cz+0.30f, 0,0,0,
                                0.22f, 0.02f, 0.14f, darkS, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, infoX-0.60f, intFloor+0.72f, cz+1.00f, 0,0,0,
                                0.30f, 1.40f, 0.20f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                for (int sh = 0; sh < 5; sh++)
                    drawCubeColored(shader, I, infoX-0.60f, intFloor+0.20f+sh*0.28f, cz+1.00f, 0,0,0,
                                    0.26f, 0.03f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, infoX, intFloor+2.20f, cz, 0,0,0, 0.04f, 2.60f, 0.04f);
                drawCubeColored(shader, I, infoX, intFloor+3.10f, cz, 0,0,0,
                                0.06f, 0.50f, 1.60f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.50f);
                drawCubeColored(shader, I, infoX-0.04f, intFloor+3.10f, cz, 0,0,0,
                                0.03f, 0.35f, 1.40f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCylinderTextured(shader, I, infoX+0.10f, intFloor+0.26f, cz+0.10f, 0,0,0, 0.04f, 0.46f, 0.04f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                drawCubeTextured(shader, I, infoX+0.10f, intFloor+0.52f, cz+0.10f, 0,0,0,
                                0.30f, 0.05f, 0.30f, texChairFabric, seatA, 2, 8.0f, glm::vec2(1.0f));

            }

            {
                float bgX = 36.00f;
                float bgH4 = 0.52f;
                float bgZC = 8.0f;
                float carL = 4.00f;  
                float carW = 0.60f;  

                drawCubeColored(shader, I, bgX-carW*0.5f-0.10f, intFloor+bgH4*0.5f, bgZC, 0,0,0,
                                0.08f, bgH4, carL, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, bgX+carW*0.5f+0.10f, intFloor+bgH4*0.5f, bgZC, 0,0,0,
                                0.08f, bgH4, carL, sfram, 1.0f, SH_STEEL, SP_STEEL);
                for (int end : {-1, 1}) {
                    float ez = bgZC + end * carL * 0.5f;
                    for (int seg = 0; seg < 4; seg++) {
                        float a = -90.0f + seg * 45.0f;
                        float dx = (carW*0.5f + 0.10f) * cos(glm::radians(a)) * (float)end;
                        float dz = (carW*0.5f + 0.10f) * sin(glm::radians(a));
                        drawCubeColored(shader, I, bgX+dz, intFloor+bgH4*0.5f, ez+dx, 0,0,0,
                                        0.08f, bgH4, 0.30f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }
                }
                drawCubeColored(shader, I, bgX, intFloor+bgH4+0.02f, bgZC, 0,0,0,
                                carW, 0.03f, carL, beltC, 1.0f, 4.0f, 0.05f);
                for (int end : {-1, 1}) {
                    float ez = bgZC + end * carL * 0.5f;
                    drawCubeColored(shader, I, bgX, intFloor+bgH4+0.02f, ez, 0,0,0,
                                    carW+0.20f, 0.03f, 0.30f, beltC, 1.0f, 4.0f, 0.05f);
                }
                drawCubeColored(shader, I, bgX, intFloor+bgH4+0.10f, bgZC, 0,0,0,
                                carW-0.30f, 0.06f, carL-0.20f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                float chuteZ = bgZC + carL * 0.5f + 0.10f;
                drawCubeColored(shader, I, bgX, intFloor+bgH4*0.5f+0.10f, chuteZ, 0,0,0,
                                carW+0.20f, bgH4+0.20f, 0.20f, darkS, 1.0f, 4.0f, 0.06f);
                for (int fl = -2; fl <= 2; fl++)
                    drawCubeColored(shader, I, bgX+fl*0.12f, intFloor+bgH4*0.5f+0.10f, chuteZ-0.12f, 0,0,0,
                                    0.02f, bgH4, 0.04f, beltC, 1.0f, 2.0f, 0.03f);
                drawCubeColored(shader, I, bgX, intFloor+2.60f, bgZC, 0,0,0,
                                0.06f, 0.50f, 2.60f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.50f);
                drawCubeColored(shader, I, bgX-0.04f, intFloor+2.60f, bgZC, 0,0,0,
                                0.03f, 0.35f, 2.30f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, bgX, intFloor+1.70f, bgZC, 0,0,0, 0.03f, 1.50f, 0.03f);
            }

            {
                glm::vec3 trolleyC = {0.52f, 0.54f, 0.58f};
                float tlX = 36.20f, tlZ = 3.0f;
                drawCubeColored(shader, I, tlX, intFloor+0.40f, tlZ, 0,0,0,
                                0.80f, 0.06f, 2.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                for (int t = 0; t < 4; t++) {
                    float tz = tlZ - 0.90f + t * 0.55f;
                    drawCubeColored(shader, I, tlX, intFloor+0.30f, tz, 0,0,0,
                                    0.50f, 0.04f, 0.36f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, tlX, intFloor+0.62f, tz-0.16f, 0,0,0,
                                    0.04f, 0.60f, 0.04f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, tlX, intFloor+0.92f, tz-0.16f, 0,0,0,
                                    0.36f, 0.04f, 0.04f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    for (int wx : {-1, 1}) for (int wz : {-1, 1}) {
                        setCylI(darkS, 4.0f, 0.05f);
                        drawCylinder(shader, I, tlX+wx*0.18f, intFloor+0.06f, tz+wz*0.12f, 0,0,0,
                                     0.04f, 0.08f, 0.04f);
                    }
                }
                drawCubeColored(shader, I, tlX, intFloor+1.20f, tlZ, 0,0,0,
                                0.04f, 0.20f, 0.80f, signBg, 1.0f, SH_WALL, SP_WALL);
            }

            {
                glm::vec3 boothC = {0.75f, 0.72f, 0.68f};
                glm::vec3 goldTxt = {0.85f, 0.72f, 0.22f};
                float exX = 35.50f, exZ = -10.0f;
                drawCubeColored(shader, I, exX+0.40f, intFloor+1.30f, exZ, 0,0,0,
                                0.08f, 2.56f, 1.80f, boothC, 1.0f, SH_WALL, SP_WALL);
                for (int s : {-1, 1})
                    drawCubeColored(shader, I, exX, intFloor+1.30f, exZ+s*0.92f, 0,0,0,
                                    0.80f, 2.56f, 0.08f, boothC, 1.0f, SH_WALL, SP_WALL);
                drawCubeColored(shader, I, exX-0.10f, intFloor+0.50f, exZ, 0,0,0,
                                0.60f, 0.96f, 1.60f, cntr, 1.0f, SH_WALL, SP_WALL);
                drawCubeColored(shader, I, exX-0.10f, intFloor+1.00f, exZ, 0,0,0,
                                0.66f, 0.04f, 1.66f, marb, 1.0f, 16.0f, 0.22f);
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, exX-0.10f, intFloor+1.50f, exZ, 0,0,0,
                                0.04f, 0.90f, 1.50f, texHeliBody, glass, 0.35f);
                glDepthMask(GL_TRUE);
                drawCubeColored(shader, I, exX-0.10f, intFloor+1.10f, exZ, 0,0,0,
                               0.06f, 0.10f, 0.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, exX, intFloor+2.70f, exZ, 0,0,0,
                                0.06f, 0.30f, 1.40f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", goldTxt * 0.55f);
                drawCubeColored(shader, I, exX-0.04f, intFloor+2.70f, exZ, 0,0,0,
                                0.03f, 0.20f, 1.20f, goldTxt, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, exX+0.44f, intFloor+2.00f, exZ, 0,0,0,
                                0.04f, 0.60f, 1.00f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.45f);
                drawCubeColored(shader, I, exX+0.47f, intFloor+2.00f, exZ, 0,0,0,
                                0.02f, 0.50f, 0.90f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            {
                glm::vec3 benchShell = {0.22f, 0.24f, 0.28f};
                glm::vec3 benchCush  = {0.15f, 0.30f, 0.60f};
                float bchX = 36.00f;
                float bchZ4[3] = {-6.5f, -3.5f, -0.5f};
                for (int b = 0; b < 3; b++) {
                    float bz = bchZ4[b];
                    drawCubeTextured(shader, I, bchX, intFloor+0.38f, bz, 0,0,0,
                                    0.04f, 0.04f, 2.40f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                    for (float lz : {bz-0.90f, bz, bz+0.90f}) {
                        drawCylinderTextured(shader, I, bchX, intFloor+0.19f, lz, 0,0,0, 0.05f, 0.34f, 0.05f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                        drawCubeTextured(shader, I, bchX, intFloor+0.02f, lz, 0,0,0,
                                        0.16f, 0.03f, 0.08f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));
                    }

                    for (int s = -1; s <= 1; s++) {
                        float sz = bz + (float)s * 0.80f;
                        drawCubeTextured(shader, I, bchX, intFloor+0.42f, sz, 0,0,0,
                                        0.38f, 0.04f, 0.48f, texDarkPlastic, benchShell, 2, 8.0f, glm::vec2(1.0f));
                        drawCubeTextured(shader, I, bchX, intFloor+0.46f, sz, 0,0,0,
                                        0.32f, 0.04f, 0.42f, texChairFabric, benchCush, 2, 8.0f, glm::vec2(1.0f));
                        drawCubeTextured(shader, I, bchX-0.16f, intFloor+0.72f, sz, 0,0,0,
                                        0.04f, 0.48f, 0.48f, texDarkPlastic, benchShell, 2, 8.0f, glm::vec2(1.0f));
                        drawCubeTextured(shader, I, bchX-0.14f, intFloor+0.72f, sz, 0,0,0,
                                        0.03f, 0.38f, 0.40f, texChairFabric, benchCush, 2, 8.0f, glm::vec2(1.0f));
                        for (int ar : {-1, 1})
                            drawCubeTextured(shader, I, bchX, intFloor+0.52f, sz+ar*0.26f, 0,0,0,
                                            0.26f, 0.03f, 0.03f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(1.0f));

                    }
                }

            }

            {
                // Standalone Bag Rack
                float rx = 34.0f, rz = 2.5f;
                float rH = 0.90f;
                float rW = 0.60f, rL = 2.00f;
                for (int sh = 0; sh < 3; sh++) {
                    float sy = intFloor + 0.15f + sh * 0.34f;
                    drawCubeTextured(shader, I, rx, sy, rz, 0,0,0,
                                     rW, 0.04f, rL, texBagRest, sfram, 2, 16.0f, glm::vec2(rW*2.0f, rL*2.0f));
                }
                
                drawStaticBackpack(I, rx - 0.1f, intFloor + 0.15f + 1 * 0.34f + 0.02f, rz + 0.3f, 25.0f);
                drawStaticBackpack(I, rx + 0.1f, intFloor + 0.15f + 2 * 0.34f + 0.02f, rz - 0.4f, -15.0f);
                drawStaticBackpack(I, rx, intFloor + 0.15f + 0 * 0.34f + 0.02f, rz, 80.0f);

                for (int c : {-1, 1}) {

                    for (int d : {-1, 1}) {
                        float cx = rx + c * (rW*0.5f - 0.04f);
                        float cz = rz + d * (rL*0.5f - 0.04f);
                        drawCylinderTextured(shader, I, cx, intFloor + rH*0.5f, cz, 0,0,0,
                                             0.04f, rH, 0.04f, texMetalFrame, sfram, 2, SH_STEEL, glm::vec2(0.5f, 2.0f));
                    }
                }
            }

            {
                float dispX = bodyBX - 0.10f;
                float dispCY = GND + 2.40f;
                drawCubeColored(shader, I, dispX, dispCY, 7.0f, 0,0,0,
                                0.14f, 1.70f, 5.2f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, dispX-0.08f, dispCY, 7.0f, 0,0,0,
                                0.04f, 1.50f, 4.8f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, dispX-0.08f, dispCY+0.82f, 7.0f, 0,0,0,
                                0.04f, 0.06f, 4.8f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, dispX-0.10f, dispCY+0.82f, 7.0f, 0,0,0,
                                0.02f, 0.04f, 2.0f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                drawCubeColored(shader, I, dispX, dispCY, -6.0f, 0,0,0,
                                0.14f, 1.70f, 6.2f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.55f);
                drawCubeColored(shader, I, dispX-0.08f, dispCY, -6.0f, 0,0,0,
                                0.04f, 1.50f, 5.8f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            {
                float mpX = 35.50f, mpZ = 0.0f;
                setCylI(accent, 8.0f, 0.10f);
                drawCylinder(shader, I, mpX, intFloor+1.50f, mpZ, 0,0,0, 0.20f, 2.90f, 0.20f);
                drawCubeColored(shader, I, mpX-0.22f, intFloor+2.70f, mpZ, 0,0,0,
                                0.04f, 0.40f, 0.40f, glm::vec3(0.95f), 1.0f, 16.0f, 0.30f);
                drawCubeColored(shader, I, mpX-0.23f, intFloor+2.70f, mpZ, 0,0,0,
                                0.03f, 0.44f, 0.44f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, mpX-0.25f, intFloor+2.80f, mpZ, 0,0,0,
                                0.02f, 0.16f, 0.02f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, mpX-0.25f, intFloor+2.72f, mpZ+0.04f, 0,0,0,
                                0.02f, 0.02f, 0.10f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, mpX, intFloor+3.10f, mpZ, 0,0,0,
                                0.04f, 0.22f, 1.00f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.45f);
                drawCubeColored(shader, I, mpX-0.03f, intFloor+3.10f, mpZ, 0,0,0,
                                0.02f, 0.14f, 0.80f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            {
                // Straight staircase in Zone 3, beside the right side wall (+Z)
                // Zone 3 X range: bodyFX(12.76) to zoneSecX(22.0)
                // Right wall Z ~ 14.7
                float stZcenter = 13.2f;  // stair center Z (beside +Z wall)
                float stWidth   = 1.5f;   // stair width in Z
                float fl0 = GND + 0.08f;
                float fl1 = yTop + 0.22f;
                float totalH = fl1 - fl0;

                glm::vec3 stepCol   = {0.80f, 0.81f, 0.84f};
                glm::vec3 railGlass = {0.1f, 0.4f, 0.7f};
                glm::vec3 railCol   = {0.4f, 0.42f, 0.45f};
                glm::vec3 stringer  = {0.30f, 0.30f, 0.32f};

                // Staircase runs from X=14.0 to X=19.0 (5m run)
                float stXstart = 14.0f;
                float stXend   = 19.0f;
                float stRun    = stXend - stXstart;
                int nSteps = 22;

                // Stringers (side beams)
                for (int s : {-1, 1}) {
                    float sz = stZcenter + s * (stWidth * 0.5f);
                    // Angled stringer beam
                    float midX = (stXstart + stXend) * 0.5f;
                    float midY = (fl0 + fl1) * 0.5f;
                    float ang = glm::degrees(atan2(totalH, stRun));
                    float len = sqrtf(stRun * stRun + totalH * totalH);
                    drawCubeColored(shader, I, midX, midY, sz, 0,0,-ang,
                                    len, 0.08f, 0.08f, stringer, 1.0f, 32.0f, 0.3f);
                }

                // Individual steps
                for (int i = 0; i <= nSteps; i++) {
                    float t  = (float)i / nSteps;
                    float px = stXstart + t * stRun;
                    float py = fl0 + t * totalH;
                    drawCubeTextured(shader, I, px, py, stZcenter, 0,0,0,
                                     0.28f, 0.06f, stWidth, texFloor, stepCol, 2, 8.0f,
                                     glm::vec2(0.14f, stWidth / 2.0f));
                }

                // Glass railing on the open side (lower-Z side)
                float railZ = stZcenter - stWidth * 0.5f - 0.04f;
                for (int i = 0; i <= 6; i++) {
                    float t  = (float)i / 6;
                    float px = stXstart + t * stRun;
                    float py = fl0 + t * totalH;
                    // Glass panel
                    glDepthMask(GL_FALSE);
                    drawGlassPanel(shader, I, px, py + 0.5f, railZ, 0,0,0,
                                    stRun / 6.0f, 1.0f, 0.04f, texHeliBody, railGlass, 0.35f);
                    glDepthMask(GL_TRUE);
                    // Vertical post
                    drawCylinder(shader, I, px, py + 0.5f, railZ, 0,0,0, 0.03f, 1.0f, 0.03f);
                    // Top handrail
                    drawCubeColored(shader, I, px, py + 1.02f, railZ, 0,0,0,
                               stRun / 6.0f, 0.04f, 0.06f, railCol, 1.0f, 16.0f, 0.3f);
                }

                // Wall-side handrail (on +Z wall side)
                float wallRailZ = stZcenter + stWidth * 0.5f + 0.04f;
                for (int i = 0; i <= 6; i++) {
                    float t  = (float)i / 6;
                    float px = stXstart + t * stRun;
                    float py = fl0 + t * totalH;
                    drawCubeColored(shader, I, px, py + 1.02f, wallRailZ, 0,0,0,
                                    stRun / 6.0f, 0.04f, 0.06f, railCol, 1.0f, 16.0f, 0.3f);
                }

                // Roof shaft safety railing (around the hole)
                // Hole at X=16.5, Z=13.0, W=5.5, D=2.8
                // Edges: X 13.75..19.25, Z 11.6..14.4
                float shafty = fl1 + 0.5f;
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, 16.5f, shafty, 11.6f, 0,0,0, 5.5f, 1.0f, 0.05f, texHeliBody, railGlass, 0.35f);
                drawGlassPanel(shader, I, 13.75f, shafty, 13.0f, 0,0,0,
                               0.05f, 1.0f, 2.8f, texHeliBody, railGlass, 0.35f);
                drawGlassPanel(shader, I, 19.25f, shafty, 13.0f, 0,0,0,
                               0.05f, 1.0f, 2.8f, texHeliBody, railGlass, 0.35f);
                glDepthMask(GL_TRUE);
                drawCubeColored(shader, I, 16.5f, shafty+0.5f, 11.6f, 0,0,0,
                               5.5f, 0.06f, 0.08f, railCol, 1.0f, 16.0f, 0.2f);
                drawCubeColored(shader, I, 13.75f, shafty+0.5f, 13.0f, 0,0,0, 0.08f, 0.06f, 2.8f, railCol, 1.0f, 16.0f, 0.2f);
                drawCubeColored(shader, I, 19.25f, shafty+0.5f, 13.0f, 0,0,0, 0.08f, 0.06f, 2.8f, railCol, 1.0f, 16.0f, 0.2f);

                // Roof Perimeter Railing
                float pY = yTop + 0.22f + 0.5f;
                float rH = 1.0f;
                float pwX = (bkX - fX) + 0.6f;
                float pwZ = 30.6f;
                glDepthMask(GL_FALSE);
                drawGlassPanel(shader, I, cx, pY, 15.3f, 0,0,0, pwX, rH, 0.05f, texHeliBody, railGlass, 0.35f);
                drawGlassPanel(shader, I, cx, pY, -15.3f, 0,0,0,
                               pwX, rH, 0.05f, texHeliBody, railGlass, 0.35f);
                drawGlassPanel(shader, I, bkX+0.3f, pY, 0.0f, 0,0,0,
                               0.05f, rH, pwZ, texHeliBody, railGlass, 0.35f);
                drawGlassPanel(shader, I, fX-0.3f, pY, 0.0f, 0,0,0,
                               0.05f, rH, pwZ, texHeliBody, railGlass, 0.35f);
                glDepthMask(GL_TRUE);

                drawCubeColored(shader, I, cx, pY+0.5f, 15.3f, 0,0,0,
                               pwX, 0.06f, 0.08f, railCol, 1.0f, 16.0f, 0.2f);
                drawCubeColored(shader, I, cx, pY+0.5f, -15.3f, 0,0,0, pwX, 0.06f, 0.08f, railCol, 1.0f, 16.0f, 0.2f);
                drawCubeColored(shader, I, bkX+0.3f, pY+0.5f, 0.0f, 0,0,0, 0.08f, 0.06f, pwZ, railCol, 1.0f, 16.0f, 0.2f);
                drawCubeColored(shader, I, fX-0.3f, pY+0.5f, 0.0f, 0,0,0, 0.08f, 0.06f, pwZ, railCol, 1.0f, 16.0f, 0.2f);

                // Helicopter – dynamically positioned via heliX/Y/Z/heliYaw globals
                drawHelicopter(shader, I, heliX, heliY, heliZ, heliYaw);
            }

            //washroom
            {
                float wrZ0 = 10.50f, wrZ1 = intZmax;  
                float wrX0 = zoneLobX + 0.20f;         
                float wrX1 = bodyBX - 0.20f;            
                float wrXmid = (wrX0 + wrX1) * 0.5f;   
                float wrH = bH - 0.60f;                 
                float wrCY = GND + wrH * 0.5f + 0.20f;
                float doorW = 1.20f, doorH = 2.20f;

                glm::vec3 wcBlue = {0.10f, 0.40f, 0.85f};
                glm::vec3 wcPink = {0.85f, 0.30f, 0.55f};
                glm::vec3 tilWC  = {0.82f, 0.84f, 0.86f};
                glm::vec3 wcWallTint(0.96f, 0.96f, 0.97f);
                unsigned int txWallWC = (texWcWall != 0u) ? texWcWall : texWall2;
                unsigned int txFlWC   = (texWcFloor != 0u) ? texWcFloor : texFloor;
                unsigned int txDoorW  = (texDoor != 0u) ? texDoor : texWall;
                unsigned int txPorce  = (texWcPorcelain != 0u) ? texWcPorcelain : texMarble;
                unsigned int txBasin  = (texBasin != 0u) ? texBasin : texMarble;
                unsigned int txChr    = (texWcChrome != 0u) ? texWcChrome : texFuselage;

                
                drawCubeTextured(shader, I, (wrX0+wrX1)*0.5f, wrCY, wrZ1-0.08f, 0,0,0,
                                 wrX1-wrX0, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrX1-wrX0) * 0.5f, wrH * 0.5f));
                drawCubeTextured(shader, I, wrX0+0.07f, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));
                drawCubeTextured(shader, I, wrX1-0.07f, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));
                drawCubeTextured(shader, I, wrXmid, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));

                
                float halfW = (wrXmid - wrX0) - 0.14f;  
                float menCX = (wrX0 + wrXmid) * 0.5f;   
                float womCX = (wrXmid + wrX1) * 0.5f;    

                for (int half = 0; half < 2; half++) {
                    float hCX = (half == 0) ? menCX : womCX;
                    float hX0 = (half == 0) ? wrX0 + 0.14f : wrXmid + 0.07f;
                    float hX1 = (half == 0) ? wrXmid - 0.07f : wrX1 - 0.14f;
                    float hW = hX1 - hX0;
                    glm::vec3 signCol = (half == 0) ? wcBlue : wcPink;

                    float doorL = hCX - doorW * 0.5f;
                    float doorR = hCX + doorW * 0.5f;
                    float lpW2 = doorL - hX0;
                    if (lpW2 > 0.05f)
                        drawCubeTextured(shader, I, hX0+lpW2*0.5f, wrCY, wrZ0+0.07f, 0,0,0,
                                         lpW2, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(lpW2 * 0.5f, wrH * 0.5f));
                    float rpW2 = hX1 - doorR;
                    if (rpW2 > 0.05f)
                        drawCubeTextured(shader, I, doorR+rpW2*0.5f, wrCY, wrZ0+0.07f, 0,0,0,
                                         rpW2, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(rpW2 * 0.5f, wrH * 0.5f));
                    float hdH = wrH - doorH;
                    drawCubeTextured(shader, I, hCX, intFloor+doorH+hdH*0.5f, wrZ0+0.07f, 0,0,0,
                                     doorW, hdH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                     glm::vec2(doorW * 0.5f, hdH * 0.5f));
                    for (int side : {-1, 1})
                        drawCubeColored(shader, I, hCX+side*doorW*0.5f, intFloor+doorH*0.5f, wrZ0+0.07f, 0,0,0,
                                        0.08f, doorH, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, hCX, intFloor+doorH+0.04f, wrZ0+0.07f, 0,0,0,
                                    doorW+0.10f, 0.07f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);

                    {
                        unsigned int signFace = (half == 0) ? texWcSignMen : texWcSignWomen;
                        float sY = intFloor + doorH + 0.40f;
                        float sZ = wrZ0 - 0.06f;
                        drawCubeColored(shader, I, hCX, sY, sZ, 0,180,0,
                                        0.62f, 0.48f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                        if (signFace != 0u) {
                            drawCubeTextured(shader, I, hCX, sY, sZ - 0.030f, 0,180,0,
                                             0.54f, 0.40f, 0.01f, signFace, signCol, 4, SH_WALL,
                                             glm::vec2(1.0f, 1.0f));
                        } else {
                            shader.setVec3("material.emissive", signCol * 0.55f);
                            drawCubeColored(shader, I, hCX, sY, sZ - 0.030f, 0,180,0,
                                            0.54f, 0.40f, 0.01f, signCol, 1.0f, 4.0f, 0.05f);
                            shader.setVec3("material.emissive", glm::vec3(0.0f));
                        }
                    }

                    {
                        float fW = hW - 0.10f, fD = wrZ1 - wrZ0 - 0.20f;
                        drawCubeTextured(shader, I, hCX, intFloor + 0.01f, (wrZ0 + wrZ1) * 0.5f, 0,0,0,
                                         fW, 0.01f, fD, txFlWC, tilWC, 2, 32.0f,
                                         glm::vec2(fW * 0.35f, fD * 0.35f));
                    }


                    float stallZstart = wrZ1 - 2.20f;  
                    float stallDepth = wrZ1 - 0.14f - stallZstart;  


                    int nStalls = 3;
                    float stallW2 = (hW - 0.20f) / (float)nStalls;

                

                    float stallH2 = 2.26f;
                    for (int st = 0; st <= nStalls; st++) {
                        float stX2 = hX0 + 0.10f + st * stallW2;
                        float pD = stallDepth - 0.08f;
                        drawCubeTextured(shader, I, stX2, intFloor + stallH2 * 0.5f,
                                         stallZstart + (stallDepth * 0.5f + 0.04f), 0,0,0,
                                         0.06f, stallH2, pD, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(pD * 0.5f, stallH2 * 0.5f));
                    }

                    glm::vec3 porcTint(0.97f, 0.97f, 0.98f);
                    glm::vec3 chrTint(0.93f, 0.93f, 0.94f);
                    const float doorY0 = intFloor + 0.08f;
                    const float doorY1 = intFloor + 2.06f;
                    const float headY1 = intFloor + 2.24f;
                    const float jambTh = 0.065f;
             
                    const float zFrame = stallZstart - 0.088f;
                    const float jambDepthZ = 0.086f;
                    const float doorZCenter = stallZstart + 0.012f;
                    const float doorThickZ = 0.062f;

                    for (int st = 0; st < nStalls; st++) {
                        float stallL = hX0 + 0.10f + st * stallW2;
                        float stallR = stallL + stallW2;
                        float stCX = stallL + stallW2 * 0.5f;
                        float stallMidZ = stallZstart + stallDepth * 0.5f + 0.04f;
                        float openL = stallL + jambTh;
                        float openR = stallR - jambTh;
                        float openW = openR - openL;
                        float jambH = headY1 - doorY0;
                        float jambCY = (doorY0 + headY1) * 0.5f;

                        drawCubeTextured(shader, I, stallL + jambTh * 0.5f, jambCY, zFrame, 0,0,0,
                                         jambTh, jambH, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(0.5f, jambH * 0.5f));
                        drawCubeTextured(shader, I, stallR - jambTh * 0.5f, jambCY, zFrame, 0,0,0,
                                         jambTh, jambH, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(0.5f, jambH * 0.5f));
                        drawCubeTextured(shader, I, stCX, (doorY1 + headY1) * 0.5f, zFrame, 0,0,0,
                                         stallW2, headY1 - doorY1, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(stallW2 * 0.5f, (headY1 - doorY1) * 0.5f));

                        float doorHpan = doorY1 - doorY0 - 0.06f;
                        float doorYc = doorY0 + 0.03f + doorHpan * 0.5f;

                        // ── Animated Door Transform ──
                        float hingeX = openL + 0.015f; 
                        float angle = (stallDoorAngle != nullptr) ? stallDoorAngle[half * 3 + st] : 0.0f;
                        glm::mat4 doorMat = I;
                        doorMat = glm::translate(doorMat, glm::vec3(hingeX, 0.0f, doorZCenter));
                        doorMat = glm::rotate(doorMat, glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f));
                        doorMat = glm::translate(doorMat, glm::vec3(-hingeX, 0.0f, -doorZCenter));

                        drawCubeTextured(shader, doorMat, stCX, doorYc, doorZCenter, 0,0,0,
                                         openW - 0.03f, doorHpan, doorThickZ, txDoorW,
                                         glm::vec3(0.62f, 0.52f, 0.40f), 2, 14.0f,
                                         glm::vec2(0.85f, doorHpan * 0.48f));
                        float zHard = doorZCenter - doorThickZ * 0.5f - 0.012f;
                        drawCubeTextured(shader, doorMat, stCX + openW * 0.38f, doorYc + doorHpan * 0.02f, zHard,
                                         0,0,0, 0.055f, 0.028f, 0.018f, txChr, chrTint, 2, 96.0f,
                                         glm::vec2(0.4f, 0.4f));
                        drawCubeTextured(shader, doorMat, stCX + openW * 0.44f, doorYc + doorHpan * 0.02f, zHard - 0.008f,
                                         0,0,0, 0.09f, 0.012f, 0.012f, txChr, chrTint, 2, 96.0f,
                                         glm::vec2(1.8f, 0.15f));
                        
                        drawCubeColored(shader, doorMat, stCX + openW * 0.38f, doorYc + doorHpan * 0.18f, zHard - 0.008f, 0,0,0,
                                        0.022f, 0.022f, 0.012f, glm::vec3(0.75f, 0.72f, 0.70f), 1.0f, 48.0f, 0.35f);

                        
                        // Procedural B-Spline Toilet Bowl Structure (Stretched tapered porcelain base + Bottom floor)
                        extern void drawToiletSeatBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float scaleY, glm::vec3 color);
                        extern void drawToiletLidBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float rotX, float scaleY, float scaleXZ, glm::vec3 color);
                        extern void drawToiletBowlBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float rotY, float scaleY, glm::vec3 color);
                        
                        drawToiletLidBSA(shader, I, stCX, intFloor + 0.02f, stallMidZ + 0.35f, 180.0f, 0.0f, 1.0f, 0.40f, porcTint); // Floor Pan capped physically at the 0.40x taper
                        drawToiletBowlBSA(shader, I, stCX, intFloor + 0.02f, stallMidZ + 0.35f, 180.0f, 11.0f, porcTint); // Tapered bowl structure scaled to 11.0f (0.44m)
                        
                        // Procedural B-Spline Toilet Seat Lid/Ring (Thin black perimeter flush on top + Opened Back Lid)
                        drawToiletSeatBSA(shader, I, stCX, intFloor + 0.46f, stallMidZ + 0.35f, 180.0f, 1.0f, glm::vec3(0.15f, 0.15f, 0.15f));
                        drawToiletLidBSA(shader, I, stCX, intFloor + 0.46f, stallMidZ + 0.35f, 180.0f, -95.0f, 1.0f, 1.0f, glm::vec3(0.15f, 0.15f, 0.15f));

                        // Toilet Flush System (Shaft + Tank + Lever)
                        float flushZ = stallMidZ + 0.35f + 0.52f; // Moved back from 0.36 to 0.52 to clear lid
                        // 1. Chrome Shaft
                        shader.setInt("texMode", 0);
                        shader.setBool("useObjectColor", false);
                        shader.setVec3("material.diffuse",  chrTint);
                        shader.setVec3("material.ambient",  chrTint * 0.3f);
                        shader.setVec3("material.specular", glm::vec3(0.8f));
                        shader.setFloat("material.shininess", 64.0f);
                        shader.setVec3("material.emissive", glm::vec3(0.0f));
                        shader.setFloat("alpha", 1.0f);
                        drawCylinder(shader, I, stCX, intFloor + 0.45f, flushZ, 0,0,0, 0.025f, 0.90f, 0.025f);

                        // 2. Porcelain Tank
                        drawCubeColored(shader, I, stCX, intFloor + 0.90f + 0.18f, flushZ, 0,0,0,
                                        0.44f, 0.36f, 0.22f, porcTint, 1.0f, SH_CONC, SP_CONC);
                        
                        // 3. Chrome Flush Lever (Moved to Front face of tank: flushZ - 0.11)
                        shader.setVec3("material.diffuse",  chrTint);
                        shader.setVec3("material.ambient",  chrTint * 0.3f);
                        shader.setVec3("material.specular", glm::vec3(0.9f));
                        // Shaft: thicker and slightly longer
                        drawCylinder(shader, I, stCX + 0.13f, intFloor + 1.15f, flushZ - 0.11f, 90,0,0, 0.024f, 0.16f, 0.024f);
                        // handle tip: larger spear/orb for interaction
                        drawHalfSphere(shader, I, stCX + 0.13f, intFloor + 1.15f, flushZ - 0.19f, 0,0,0, 0.045f, 0.045f, 0.045f, chrTint);
                    }


                    float sinkWallX = (half == 0) ? wrXmid - 0.10f : wrXmid + 0.10f;
                    float sinkDir = (half == 0) ? -1.0f : 1.0f; 
                    float sinkZ2 = (wrZ0 + stallZstart) * 0.5f;  
                    float sinkLen = stallZstart - wrZ0 - 0.60f;   

                    drawCubeTextured(shader, I, sinkWallX - sinkDir * 0.28f, intFloor + 0.44f, sinkZ2, 0,0,0,
                                     0.50f, 0.80f, sinkLen, texA, glm::vec3(1.0f), 2, SH_WALL,
                                     glm::vec2(0.55f, sinkLen * 0.4f));

                    const float sinkCX = sinkWallX - sinkDir * 0.28f;
                    const float slabY = intFloor + 0.86f;
                    drawCubeTextured(shader, I, sinkCX, slabY, sinkZ2, 0,0,0,
                                     0.54f, 0.04f, sinkLen + 0.06f, texMarble, marb, 2, 16.0f,
                                     glm::vec2((sinkLen + 0.06f) * 0.5f, 0.5f));


                    const float yMarbleTop = intFloor + 0.88f;
                    const float botThk = 0.022f;
                    const float wallH = 0.13f;
                    const float halfW = 0.185f;
                    const float halfD = 0.155f;
                    const float wt = 0.02f;
                    const float wFull = 2.0f * halfW;
                    const float dFull = 2.0f * halfD;
                    const float yFloorInner = yMarbleTop + botThk;
                    const float yWall = yMarbleTop + botThk + wallH * 0.5f;
                    const glm::vec3 basinTint(1.0f);
                    const glm::vec2 wallTexST(1.0f, 0.12f);
                    auto drawOpenTopBasinBox = [&](float cz) {
                        drawFlatTex(shader, I, sinkCX, yFloorInner, cz, dFull, wFull, txBasin, basinTint,0.0f, 90.0f, 0.0f);
                        drawCubeTextured(shader, I, sinkCX, yWall, cz + halfD - wt * 0.5f, 0, 0, 0,
                                         wFull, wallH, wt, txBasin, basinTint, 2, 40.0f, glm::vec2 (0.01f, 1.0f));
                        drawCubeTextured(shader, I, sinkCX, yWall, cz - halfD + wt * 0.5f, 0, 0, 0,
                                         wFull, wallH, wt, txBasin, basinTint, 2, 40.0f, glm::vec2 (0.01f, 1.0f));
                        drawCubeTextured(shader, I, sinkCX + halfW - wt * 0.5f, yWall, cz, 0, 0, 0,
                                         wt, wallH, dFull - 2.0f * wt, txBasin, basinTint, 2, 40.0f, glm::vec2 (0.01f, 1.0f));
                        drawCubeTextured(shader, I, sinkCX - halfW + wt * 0.5f, yWall, cz, 0, 0, 0,
                                         wt, wallH, dFull - 2.0f * wt, txBasin, basinTint, 2, 40.0f, glm::vec2 (0.01f, 1.0f));
                    };
                    for (int sk : {-1, 1}) {
                        float skZ = sinkZ2 + sk * (sinkLen * 0.25f);
                        drawOpenTopBasinBox(skZ);
                    }

                    for (int sk : {-1, 1}) {
                        float skZ = sinkZ2 + sk * (sinkLen * 0.25f);
                        setCylI(sfram, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, sinkWallX-sinkDir*0.10f, intFloor+1.02f, skZ, 0,0,0,
                                     0.03f, 0.28f, 0.03f);
                        drawCubeColored(shader, I, sinkWallX-sinkDir*0.22f, intFloor+1.18f, skZ, 0,0,0,
                                        0.22f, 0.04f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                        drawCubeColored(shader, I, sinkWallX-sinkDir*0.02f, intFloor+1.06f, skZ+0.18f, 0,0,0,
                                        0.06f, 0.12f, 0.06f, glm::vec3(0.85f), 1.0f, 8.0f, 0.10f);
                    }

                    for (int sk : {-1, 1}) {
                        float skZ = sinkZ2 + sk * (sinkLen * 0.25f);
                        float mirX = sinkWallX - sinkDir * 0.02f;
                        drawGlassPanel(shader, I, mirX, intFloor+1.40f, skZ, 0,0,0,
                                        0.03f, 0.50f, 0.40f, texHeliBody, glass, 0.35f);
                        drawCubeColored(shader, I, mirX, intFloor+1.40f, skZ, 0,0,0,
                               0.02f, 0.54f, 0.44f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }

                    float dryerX = (half == 0) ? hX0 + 0.20f : hX1 - 0.20f;
                    drawCubeColored(shader, I, dryerX, intFloor+1.10f, sinkZ2, 0,0,0,
                                    0.12f, 0.20f, 0.18f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, dryerX, intFloor+1.02f, sinkZ2, 0,0,0,
                                    0.04f, 0.04f, 0.12f, darkS, 1.0f, 4.0f, 0.06f);

                    drawCubeColored(shader, I, dryerX, intFloor+1.10f, sinkZ2+0.40f, 0,0,0,
                                    0.10f, 0.24f, 0.20f, glm::vec3(0.85f), 1.0f, 8.0f, 0.08f);
                    drawCubeColored(shader, I, dryerX, intFloor+1.00f, sinkZ2+0.40f, 0,0,0,
                                    0.08f, 0.04f, 0.16f, darkS, 1.0f, 4.0f, 0.06f);

                    
                    float binX = hCX + 0.80f;
                    setCylI(glm::vec3(0.35f,0.36f,0.38f), 8.0f, 0.12f);
                    drawCylinder(shader, I, binX, intFloor+0.28f, wrZ0+0.30f, 0,0,0,
                                 0.16f, 0.52f, 0.16f);
                    drawHalfSphere(shader, I, binX, intFloor+0.55f, wrZ0+0.30f, 0,0,0,
                                   0.18f, 0.06f, 0.18f, glm::vec3(0.30f,0.32f,0.34f));
                }
            }
        }


        {
            glm::vec3 plPos[NR_TERMINAL_INTERIOR_POINT_LIGHTS];
            airportFillTerminalInteriorPointLightPositions(plPos);
            const float yCeilUnderside = GND + bH - 0.19f;
            const float canopyEmbed = 0.012f;
            const float hCanopy = 0.028f;
            const float rCanopy = 0.044f;
            const float Rglobe = 0.068f;
            const float hSocket = 0.034f;
            const float rSocket = 0.024f;
            const float rCord = 0.016f;
            glm::vec3 bulbEm = wrmCol * 1.05f;
            glm::vec3 glassTint(1.00f, 0.94f, 0.82f);
            glm::vec3 roseTint(0.97f, 0.95f, 0.91f);   
            glm::vec3 sockTint(0.82f, 0.78f, 0.70f);   
            glm::vec3 cordTint(0.42f, 0.38f, 0.34f); 
            glm::vec3 hotCore(1.0f, 0.96f, 0.82f);
            unsigned int texRose   = (texPendantCanopy != 0u) ? texPendantCanopy : texCeil;
            unsigned int texCordTx = (texPendantCord   != 0u) ? texPendantCord   : texWall2;
            unsigned int texSockTx = (texPendantSocket != 0u) ? texPendantSocket : texFuselage;

            for (int li = 0; li < NR_TERMINAL_INTERIOR_POINT_LIGHTS; li++) {
                float px = plPos[li].x, pz = plPos[li].z;
                float pyBulb = plPos[li].y;

                float yCanopyCenter = yCeilUnderside + canopyEmbed - hCanopy * 0.5f;
                float yCanopyBottom = yCanopyCenter - hCanopy * 0.5f;
                float ySocketCenter = pyBulb + Rglobe + hSocket * 0.5f + 0.002f;
                float ySocketTop = ySocketCenter + hSocket * 0.5f;
                float cordLen = yCanopyBottom - ySocketTop;
                if (cordLen < 0.035f) cordLen = 0.035f;
                float yCordMid = (yCanopyBottom + ySocketTop) * 0.5f;

                drawCylinderTextured(shader, I, px, yCanopyCenter, pz, 0,0,0,
                                     rCanopy * 2.0f, hCanopy, rCanopy * 2.0f, texRose, roseTint, 2,
                                     12.0f, glm::vec2(1.2f, 1.2f));
                drawCylinderTextured(shader, I, px, yCordMid, pz, 0,0,0,
                                     rCord * 2.0f, cordLen, rCord * 2.0f, texCordTx, cordTint, 2,
                                     14.0f, glm::vec2(2.2f, cordLen * 5.5f));
                drawCylinderTextured(shader, I, px, ySocketCenter, pz, 0,0,0,
                                     rSocket * 2.0f, hSocket, rSocket * 2.0f, texSockTx, sockTint, 2,
                                     SH_STEEL, glm::vec2(1.6f, 1.0f));

                drawBulbHotCore(shader, I, px, pyBulb, pz, hotCore);
                drawFilamentCoil(shader, I, px, pyBulb, pz, bulbEm);
                unsigned int bulbTex = (texBulbGlass != 0u) ? texBulbGlass : texSphere;
                drawPendantGlobeSphere(shader, I, px, pyBulb, pz, Rglobe, bulbTex, glassTint,
                                       bulbEm * 0.62f + glm::vec3(0.12f, 0.08f, 0.02f),
                                       0.78f, glm::vec2(1.0f, 1.0f));
            }
        }
    }


    {
        float fDoorW  = 1.80f;
        float doorH   = yH0 - yDoor;
        float doorCY  = (yDoor + yH0) * 0.5f;
        float jt      = 0.06f;
        float dXf     = fX - 0.03f;  
        glm::vec3 ffrm = {0.13f, 0.13f, 0.16f};
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);
        drawCubeColored(shader, I, dXf, doorCY, cz - fDoorW*0.5f - jt*0.5f, 0,0,0,
                        WT+0.06f, doorH+0.12f, jt+0.02f, ffrm, 1.0f, 16.0f, 0.35f);
        drawCubeColored(shader, I, dXf, doorCY, cz + fDoorW*0.5f + jt*0.5f, 0,0,0,
                        WT+0.06f, doorH+0.12f, jt+0.02f, ffrm, 1.0f, 16.0f, 0.35f);
        drawCubeColored(shader, I, dXf, yH0 + jt*0.5f, cz, 0,0,0,
                        WT+0.06f, jt+0.02f, fDoorW + (jt+0.02f)*2.0f, ffrm, 1.0f, 16.0f, 0.35f);
        drawCubeColored(shader, I, dXf, GND + 0.015f, cz, 0,0,0,
                        WT+0.06f, 0.04f, fDoorW + jt*2.0f, ffrm, 1.0f, 16.0f, 0.35f);
        glDisable(GL_POLYGON_OFFSET_FILL);
        float lW2f = fDoorW * 0.5f - 0.08f;
        // As the door opens, move glass X from in-front-of-wall (dXf) to inside wall centre
        float glassXf = dXf + (fX + WT * 0.5f - dXf) * frontDoorSlide;
        glDepthMask(GL_FALSE);
        for (int lf : {-1, 1}) {
            // slide each panel outward in Z; also move into wall in X
            float lfZ = cz + lf * (lW2f * 0.5f + 0.05f + lW2f * frontDoorSlide);
            drawGlassPanel(shader, I, glassXf, yDoor + doorH*0.5f, lfZ, 0,0,0,
                            0.05f, doorH - 0.07f, lW2f, texHeliBody, glass, 0.35f);
        }
        glDepthMask(GL_TRUE);
    }

    glDepthMask(GL_FALSE);

    for (int c = 0; c < NW; c++) {
        bool door = isDoor[c];
        for (int r = 0; r < 3; r++) {
            if (door && r == 0) continue;
            glassPane(fX, +1.0f, rowY[r], winZ[c], WIN_H, WIN_W - 0.06f);
        }
    }

    {
        float bkDoorW = 1.80f;
        float bkDoorZ[1] = {0.0f};  
        for (int c = 0; c < NW; c++) {
            float wz = winZ[c];
            bool doorCol = false;
            for (int d = 0; d < 1; d++)
                if (fabs(wz - bkDoorZ[d]) < bkDoorW * 0.5f + 0.2f) doorCol = true;
            for (int r = 0; r < 3; r++) {
                if (doorCol && r == 0) continue;
                glassPane(bkX, -1.0f, rowY[r], wz, WIN_H, WIN_W - 0.06f);
            }
        }
    }


    for (int s : {-1, 1}) {
        float faceZ2 = cz + s * (bW * 0.5f);
        float inZ2   = -(float)s;
        for (int r = 0; r < 3; r++) {
            float h   = WIN_H;
            float cY2 = rowY[r];
            int   NWS      = 10;
            float sideSpan = bD - WT*2.0f - 2.0f;
            float sideStep = sideSpan / (float)(NWS - 1);
            float sideX0   = bodyFX + 1.0f;
            for (int wx = 0; wx < NWS; wx++) {
                float lPierCX = (wx == 0)      ? bodyFX + 0.01f
                                               : sideX0 + (wx - 0.5f) * sideStep;
                float rPierCX = (wx == NWS-1) ? bodyBX - 0.01f
                                               : sideX0 + (wx + 0.5f) * sideStep;
                float lHW = (wx == 0)      ? 0.40f : 0.30f;
                float rHW = (wx == NWS-1) ? 0.40f : 0.30f;
                float openL = lPierCX + lHW + 0.06f;
                float openR = rPierCX - rHW - 0.06f;
                float gxx   = (openL + openR) * 0.5f;
                float gWW   = openR - openL;
                float rt    = 0.04f;
                float rfZ   = faceZ2 + inZ2 * 0.07f;

                drawGlassPanel(shader, I, gxx, cY2, faceZ2 + inZ2 * WT * 0.5f, 0,0,0,
                               gWW, h, WT * 0.70f, texHeliBody, glass, 0.35f);

                glDepthMask(GL_TRUE);
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(4.0f, 8.0f);  
                drawCubeColored(shader, I, gxx, cY2+h*0.5f+rt*0.5f, rfZ, 0,0,0,
                               gWW+rt, rt, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx,                   cY2-h*0.5f-rt*0.5f, rfZ, 0,0,0,
                                gWW+rt, rt, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx-gWW*0.5f-rt*0.5f, cY2,                rfZ, 0,0,0,
                                rt, h, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx+gWW*0.5f+rt*0.5f, cY2,                rfZ, 0,0,0,
                                rt, h, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                glDisable(GL_POLYGON_OFFSET_FILL);
                glDepthMask(GL_FALSE);  
            }
        }
    }

    glDepthMask(GL_TRUE);  
}

//control tower
void drawControlTower(Shader& shader, float chairAngle[20])
{
    glm::mat4 I = glm::mat4(1.0f);

   
    unsigned int txCTConc  = (texConcrete != 0u) ? texConcrete : texWall;
    unsigned int txCTW2    = (texWall2 != 0u) ? texWall2 : ((texWall != 0u) ? texWall : txCTConc);
    unsigned int txCTW1    = (texWall != 0u) ? texWall : txCTW2;
    unsigned int txCTMetal = (texFuselage != 0u) ? texFuselage : texWall;
    unsigned int txCTRad   = (texRadarDome != 0u) ? texRadarDome : txCTW2;
    unsigned int txCTFloor = (texFloor != 0u) ? texFloor : txCTConc;
    unsigned int txCTCeil  = (texCeil != 0u) ? texCeil : txCTW2;
    unsigned int txCTMarble = (texMarble != 0u) ? texMarble : txCTW2;
    unsigned int txCTDoor  = (texDoor != 0u) ? texDoor : txCTMetal;
    unsigned int txCTCorr  = (texCorrugatedTank != 0u) ? texCorrugatedTank : txCTMetal;

    glm::vec3 twAccent = {0.88f, 0.84f, 0.80f};
    glm::vec3 marbTower = {0.96f, 0.94f, 0.92f};
    glm::vec3 woodLift  = {0.60f, 0.50f, 0.38f};
    glm::vec3 floorTint = {0.95f, 0.95f, 0.97f};
    glm::vec3 ceilTint  = {0.88f, 0.88f, 0.90f};

    glm::vec3 glass  = {0.20f,0.68f,0.88f};
    glm::vec3 gframe = {0.13f,0.13f,0.16f};
    glm::vec3 roof_c = {0.28f,0.30f,0.34f};
    glm::vec3 conc   = {0.62f,0.60f,0.58f};
    glm::vec3 steel  = {0.58f,0.60f,0.64f};
    glm::vec3 cabWallTint = {0.82f, 0.80f, 0.76f};
    glm::vec3 dark   = {0.10f,0.10f,0.13f};
    glm::vec3 orange = {0.95f,0.48f,0.05f};
    glm::vec3 white  = {1.00f,1.00f,1.00f};

    const float SH_WALL =8.0f, SP_WALL=0.10f;
    const float SH_CONC =4.0f, SP_CONC=0.06f;
    const float SH_GLASS=96.f, SP_GLASS=0.85f;
    const float SH_FRAME=16.f, SP_FRAME=0.22f;
    const float SH_STEEL=32.f, SP_STEEL=0.42f;
    const float SH_DARK =8.0f, SP_DARK =0.08f;

    float tx=8.0f, tz=-22.0f;
    const float WT=0.26f;

    const float shaftW  = 1.80f;            
    const float shaftH  = 12.00f;          
    const float flareY  = GND + shaftH;    
    const float cabBot  = flareY + 0.70f;   
    const float cabH    = 3.00f;            
    const float cabW    = 7.00f;            
    const float cabTop2 = cabBot + cabH;   
    const float deckY   = cabTop2 + 0.60f; 
    const float antBase = deckY  + 0.60f;  


    drawCubeTextured(shader, I, tx, GND + 0.15f, tz, 0, 0, 0,
                     3.0f, 0.30f, 3.0f, txCTFloor, floorTint, 2, SH_WALL,
                     glm::vec2(1.2f, 1.2f));

    //lift shaft
    float sCY = GND + shaftH * 0.5f;
    drawCubeTextured(shader, I, tx - shaftW * 0.5f + WT * 0.5f, sCY, tz, 0, 0, 0,
                     WT, shaftH, shaftW, txCTW1, twAccent, 2, SH_WALL,
                     glm::vec2(shaftW * 0.35f, shaftH * 0.22f));
    drawCubeTextured(shader, I, tx, sCY, tz + shaftW * 0.5f - WT * 0.5f, 0, 0, 0,
                     shaftW - 2 * WT, shaftH, WT, txCTW2, cabWallTint, 2, SH_WALL,
                     glm::vec2((shaftW - 2 * WT) * 0.22f, shaftH * 0.20f));
    drawCubeTextured(shader, I, tx, sCY, tz - shaftW * 0.5f + WT * 0.5f, 0, 0, 0,
                     shaftW - 2 * WT, shaftH, WT, txCTW2, cabWallTint, 2, SH_WALL,
                     glm::vec2((shaftW - 2 * WT) * 0.22f, shaftH * 0.20f));
    glDepthMask(GL_FALSE);
    drawGlassPanel(shader,I, tx+shaftW*0.5f-WT*0.5f, sCY, tz, 0,0,0,
                    WT, shaftH, shaftW, texHeliBody, glass, 0.35f);
    glDepthMask(GL_TRUE);
    const float floorSlabT = 0.22f;
    const float cabFloorTop = cabBot + floorSlabT;
    const float ceilSlabT   = 0.22f;
    const float cabCeilBot  = cabTop2 - ceilSlabT;
    float shaftColH = cabCeilBot - cabFloorTop;
    if (shaftColH > 0.01f)
        drawCubeTextured(shader, I, tx, cabFloorTop + shaftColH * 0.5f, tz, 0, 0, 0,
                         shaftW, shaftColH, shaftW, txCTMarble, marbTower, 2, SH_STEEL,
                         glm::vec2(0.55f, shaftColH * 0.18f));

    //lift door
    {
        float dFX = tx - shaftW*0.5f;
        float dH = 2.00f;
        float dY = GND + 0.10f + dH*0.5f;
        drawCubeTextured(shader, I, dFX, dY, tz, 0, 0, 0, 0.04f, dH + 0.12f, 0.94f, txCTMetal, gframe, 2, SH_FRAME,
                         glm::vec2(1.0f, (dH + 0.12f) * 0.35f));
        float dSlide0 = (liftFloor==0 && !liftMoving) ? liftDoorOpen*0.34f : 0.0f;
        drawCubeTextured(shader, I, dFX, dY, tz - 0.14f - dSlide0, 0, 0, 0, 0.05f, dH, 0.34f, txCTDoor, woodLift, 2, 14.0f,
                         glm::vec2(0.55f, dH * 0.45f));
        drawCubeTextured(shader, I, dFX, dY, tz + 0.14f + dSlide0, 0, 0, 0, 0.05f, dH, 0.34f, txCTDoor, woodLift, 2, 14.0f,
                         glm::vec2(0.55f, dH * 0.45f));
        drawCubeColored(shader, I, dFX-0.02f, GND+1.20f, tz+0.58f, 0,0,0,
                               0.04f, 0.24f, 0.20f, dark,1.0f,SH_DARK,SP_DARK);
    }

    //lift
    {
        const float lcH = 2.14f;
        const float lcW = shaftW - 2.0f*WT - 0.14f;  
        const float lcD = shaftW - 2.0f*WT - 0.14f;  
        glm::vec3 carWall = {0.55f,0.56f,0.58f};
        glm::vec3 carTrim = {0.42f,0.44f,0.48f};
        float carCY = liftY + lcH * 0.5f;
        drawCubeTextured(shader, I, tx + 0.04f, carCY, tz, 0, 0, 0, lcW, lcH, lcD, txCTW2, carWall, 2, SH_WALL,
                         glm::vec2(lcW * 0.9f, lcH * 0.55f));
        drawCubeTextured(shader, I, tx + 0.04f, liftY + lcH - 0.05f, tz, 0, 0, 0, lcW - 0.08f, 0.08f, lcD - 0.08f,
                         txCTCeil, carTrim, 2, SH_DARK, glm::vec2((lcW - 0.08f) * 0.5f, 0.35f));
        drawCubeTextured(shader, I, tx + 0.04f, liftY + 0.05f, tz, 0, 0, 0, lcW - 0.06f, 0.08f, lcD - 0.06f,
                         txCTFloor, floorTint, 2, SH_WALL, glm::vec2((lcW - 0.06f) * 1.2f, (lcD - 0.06f) * 1.2f));

        drawCubeColored(shader,I, tx+0.04f+lcW*0.5f-0.03f, liftY+1.08f, tz+lcD*0.22f, 0,0,0,
                        0.05f,0.42f,0.26f, dark,1.0f,SH_DARK,SP_DARK);
        float dFaceX = tx - shaftW*0.5f;
        float dSlide = liftDoorOpen * 0.32f;
        float doorCY = liftY + lcH*0.5f;
        drawCubeTextured(shader, I, dFaceX, doorCY, tz - 0.15f - dSlide, 0, 0, 0, 0.06f, lcH - 0.12f, 0.32f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.5f, (lcH - 0.12f) * 0.5f));
        drawCubeTextured(shader, I, dFaceX, doorCY, tz + 0.15f + dSlide, 0, 0, 0, 0.06f, lcH - 0.12f, 0.32f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.5f, (lcH - 0.12f) * 0.5f));
    }


    {
        const float fh = (shaftW + 0.28f) * 0.5f;
        auto flareRing = [&](float cy, float thick, float oHalf, unsigned int tid, glm::vec3 const& tint, float shin) {
            float dz = oHalf - fh;
            float zN = tz + (oHalf + fh) * 0.5f;
            glm::vec2 ringTS(oHalf * 0.35f, thick * 2.5f);
            drawCubeTextured(shader, I, tx, cy, zN, 0, 0, 0, oHalf * 2.0f, thick, dz, tid, tint, 2, shin, ringTS);
            float zS = tz - (oHalf + fh) * 0.5f;
            drawCubeTextured(shader, I, tx, cy, zS, 0, 0, 0, oHalf * 2.0f, thick, dz, tid, tint, 2, shin, ringTS);
            float dx = oHalf - fh;
            float xE = tx + (oHalf + fh) * 0.5f;
            float xW = tx - (oHalf + fh) * 0.5f;
            float zSpan = fh * 2.0f;
            glm::vec2 sideTS(dx * 0.35f, thick * 2.5f);
            drawCubeTextured(shader, I, xE, cy, tz, 0, 0, 0, dx, thick, zSpan, tid, tint, 2, shin, sideTS);
            drawCubeTextured(shader, I, xW, cy, tz, 0, 0, 0, dx, thick, zSpan, tid, tint, 2, shin, sideTS);
        };
        flareRing(flareY + 0.14f, 0.28f, 1.40f, txCTConc, conc, SH_CONC);
        flareRing(flareY + 0.42f, 0.28f, 2.40f, txCTW1, twAccent, SH_WALL);
        flareRing(flareY + 0.62f, 0.22f, 3.20f, txCTMarble, marbTower, SH_STEEL);
    }

    //observartion room
    const float holeHalf = (shaftW + 0.28f) * 0.5f;   
    const float outHalf  = cabW * 0.5f + 0.10f;
    const float floorCY  = cabBot + floorSlabT * 0.5f;
    const float ceilCY   = cabTop2 - ceilSlabT * 0.5f;
    {
        float zN = tz + (outHalf + holeHalf) * 0.5f;
        float dzN = outHalf - holeHalf;
        glm::vec2 slabTopFloor(outHalf * 0.28f, dzN * 0.28f);
        glm::vec2 slabTopCeil(outHalf * 0.24f, dzN * 0.24f);
        drawCubeTextured(shader, I, tx, floorCY, zN, 0, 0, 0, outHalf * 2.0f, floorSlabT, dzN, txCTFloor, floorTint, 2, SH_WALL, slabTopFloor);
        drawCubeTextured(shader, I, tx, ceilCY, zN, 0, 0, 0, outHalf * 2.0f, ceilSlabT, dzN, txCTCeil, ceilTint, 2, SH_WALL, slabTopCeil);
        float zS = tz - (outHalf + holeHalf) * 0.5f;
        drawCubeTextured(shader, I, tx, floorCY, zS, 0, 0, 0, outHalf * 2.0f, floorSlabT, dzN, txCTFloor, floorTint, 2, SH_WALL, slabTopFloor);
        drawCubeTextured(shader, I, tx, ceilCY, zS, 0, 0, 0, outHalf * 2.0f, ceilSlabT, dzN, txCTCeil, ceilTint, 2, SH_WALL, slabTopCeil);
    }
    {
        float dxSide = outHalf - holeHalf;
        float xE = tx + (outHalf + holeHalf) * 0.5f;
        float xW = tx - (outHalf + holeHalf) * 0.5f;
        float dzHole = holeHalf * 2.0f;
        glm::vec2 slabSideFloor(dxSide * 0.28f, dzHole * 0.28f);
        glm::vec2 slabSideCeil(dxSide * 0.24f, dzHole * 0.24f);
        drawCubeTextured(shader, I, xE, floorCY, tz, 0, 0, 0, dxSide, floorSlabT, dzHole, txCTFloor, floorTint, 2, SH_WALL, slabSideFloor);
        drawCubeTextured(shader, I, xE, ceilCY, tz, 0, 0, 0, dxSide, ceilSlabT, dzHole, txCTCeil, ceilTint, 2, SH_WALL, slabSideCeil);
        drawCubeTextured(shader, I, xW, floorCY, tz, 0, 0, 0, dxSide, floorSlabT, dzHole, txCTFloor, floorTint, 2, SH_WALL, slabSideFloor);
        drawCubeTextured(shader, I, xW, ceilCY, tz, 0, 0, 0, dxSide, ceilSlabT, dzHole, txCTCeil, ceilTint, 2, SH_WALL, slabSideCeil);
    }
    float cabBodyW = cabW - 2*WT - 0.04f;
    float cabBodyH = cabH - 0.44f;
    float cabBodyCY= cabBot + cabH*0.5f;

    {
        float exitFX = tx - shaftW*0.5f;
        float exitDoorY = LIFT_FLOOR1 + 1.05f;
        float dSlide2 = (liftFloor==1 && !liftMoving) ? liftDoorOpen*0.36f : 0.0f;
        drawCubeTextured(shader, I, exitFX, exitDoorY, tz - 0.15f - dSlide2, 0, 0, 0, 0.06f, 2.02f, 0.36f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.55f, 1.0f));
        drawCubeTextured(shader, I, exitFX, exitDoorY, tz + 0.15f + dSlide2, 0, 0, 0, 0.06f, 2.02f, 0.36f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.55f, 1.0f));
        drawCubeColored(shader,I,exitFX-0.03f,exitDoorY+0.35f,tz+0.55f,0,0,0,
                        0.03f,0.18f,0.16f, dark,1.0f,SH_DARK,SP_DARK);
    }

    {
        const int NPANES=5;
        float paneW=1.10f, paneH=cabH-0.50f, mullW=0.09f, paneStep=paneW+mullW;
        float glassTotalW = NPANES*paneW + (NPANES-1)*mullW;
        float glassStart  = -glassTotalW*0.5f;
        float paneY       = cabBodyCY;
        struct CabFace { bool xFace; float faceV; float inDir; };
        CabFace faces[4]={
            {true,  tx+cabW*0.5f, -1.0f},
            {true,  tx-cabW*0.5f, +1.0f},
            {false, tz+cabW*0.5f, -1.0f},
            {false, tz-cabW*0.5f, +1.0f}
        };
        for (auto& f : faces) {
            float hco = glassTotalW*0.5f + WT*0.5f;
            for (int s:{-1,1}) {
                float off=s*hco;
                if (f.xFace) drawCubeTextured(shader, I, f.faceV + f.inDir * WT * 0.5f, cabBodyCY, tz + off, 0, 0, 0,
                                              WT, cabH, WT, txCTMarble, marbTower, 2, SH_STEEL, glm::vec2(0.42f, cabH * 0.14f));
                else          drawCubeTextured(shader, I, tx + off, cabBodyCY, f.faceV + f.inDir * WT * 0.5f, 0, 0, 0,
                                              WT, cabH, WT, txCTMarble, marbTower, 2, SH_STEEL, glm::vec2(0.42f, cabH * 0.14f));
            }
            for (int m=0;m<=NPANES;m++) {
                float off=glassStart-mullW*0.5f+m*paneStep;
                if (f.xFace) drawCubeTextured(shader, I, f.faceV + f.inDir * WT * 0.5f, cabBodyCY, tz + off, 0, 0, 0,
                                              WT, cabH + 0.05f, mullW, txCTMetal, gframe, 2, SH_FRAME, glm::vec2(0.8f, 1.2f));
                else          drawCubeTextured(shader, I, tx + off, cabBodyCY, f.faceV + f.inDir * WT * 0.5f, 0, 0, 0,
                                              mullW, cabH + 0.05f, WT, txCTMetal, gframe, 2, SH_FRAME, glm::vec2(1.2f, 0.8f));
            }
            glDepthMask(GL_FALSE);
            for (int p=0;p<NPANES;p++) {
                float off=glassStart+p*paneStep+paneW*0.5f;
                if (f.xFace) drawGlassPanel(shader,I,f.faceV+f.inDir*WT*0.5f,paneY,tz+off,0,0,0,WT*0.70f,paneH,paneW, texHeliBody, glass, 0.35f);
                else          drawGlassPanel(shader, I, tx+off, paneY, f.faceV+f.inDir*WT*0.5f, 0,0,0,
                               paneW, paneH, WT*0.70f, texHeliBody, glass, 0.35f);
            }
            glDepthMask(GL_TRUE);
        }
    }

    {
        const int NPANES=5;
        float paneW=1.10f, paneH=cabH-0.50f, mullW=0.09f, paneStep=paneW+mullW;
        float glassTotalW = NPANES*paneW + (NPANES-1)*mullW;
        float glassStart  = -glassTotalW*0.5f;
        float paneY       = cabBodyCY;
        float sillBot     = paneY - paneH*0.5f;
        float sillTop     = paneY + paneH*0.5f;
        float linD        = 0.08f;
        float innerRoomW  = cabW - 2.0f*WT;
        float linXP = tx + cabW*0.5f - WT - linD*0.5f;
        float linXN = tx - cabW*0.5f + WT + linD*0.5f;
        float linZP = tz + cabW*0.5f - WT - linD*0.5f;
        float linZN = tz - cabW*0.5f + WT + linD*0.5f;
        auto spandrelXP = [&](float y0,float y1) {
            float cy=(y0+y1)*0.5f;
            float h = y1 - y0;
            drawCubeTextured(shader, I, linXP, cy, tz, 0, 0, 0, linD, h, innerRoomW, txCTW1, twAccent, 2, SH_WALL,
                             glm::vec2(innerRoomW * 0.12f, h * 0.18f));
        };
        auto spandrelXN = [&](float y0,float y1) {
            float cy=(y0+y1)*0.5f;
            float h = y1 - y0;
            drawCubeTextured(shader, I, linXN, cy, tz, 0, 0, 0, linD, h, innerRoomW, txCTW1, twAccent, 2, SH_WALL,
                             glm::vec2(innerRoomW * 0.12f, h * 0.18f));
        };
        auto spandrelZP = [&](float y0,float y1) {
            float cy=(y0+y1)*0.5f;
            float h = y1 - y0;
            drawCubeTextured(shader, I, tx, cy, linZP, 0, 0, 0, innerRoomW, h, linD, txCTW2, cabWallTint, 2, SH_WALL,
                             glm::vec2(innerRoomW * 0.10f, h * 0.16f));
        };
        auto spandrelZN = [&](float y0,float y1) {
            float cy=(y0+y1)*0.5f;
            float h = y1 - y0;
            drawCubeTextured(shader, I, tx, cy, linZN, 0, 0, 0, innerRoomW, h, linD, txCTW2, cabWallTint, 2, SH_WALL,
                             glm::vec2(innerRoomW * 0.10f, h * 0.16f));
        };
        float ceilLinBot = cabCeilBot - 0.04f;
        spandrelXP(cabFloorTop, sillBot);
        spandrelXP(sillTop, ceilLinBot);
        spandrelXN(cabFloorTop, sillBot);
        spandrelXN(sillTop, ceilLinBot);
        spandrelZP(cabFloorTop, sillBot);
        spandrelZP(sillTop, ceilLinBot);
        spandrelZN(cabFloorTop, sillBot);
        spandrelZN(sillTop, ceilLinBot);
        for (int m=1; m<NPANES; m++) {
            float off = glassStart - mullW*0.5f + m*paneStep;
            drawCubeTextured(shader, I, linXP, paneY, tz + off, 0, 0, 0, linD, paneH, mullW, txCTMetal, gframe, 2, SH_FRAME,
                             glm::vec2(0.6f, paneH * 0.08f));
            drawCubeTextured(shader, I, linXN, paneY, tz + off, 0, 0, 0, linD, paneH, mullW, txCTMetal, gframe, 2, SH_FRAME,
                             glm::vec2(0.6f, paneH * 0.08f));
            drawCubeTextured(shader, I, tx + off, paneY, linZP, 0, 0, 0, mullW, paneH, linD, txCTMetal, gframe, 2, SH_FRAME,
                             glm::vec2(0.6f, paneH * 0.08f));
            drawCubeTextured(shader, I, tx + off, paneY, linZN, 0, 0, 0, mullW, paneH, linD, txCTMetal, gframe, 2, SH_FRAME,
                             glm::vec2(0.6f, paneH * 0.08f));
        }
        float gIn = 0.04f;
        float gxP = linXP - linD*0.5f - gIn*0.5f;
        float gxN = linXN + linD*0.5f + gIn*0.5f;
        float gzP = linZP - linD*0.5f - gIn*0.5f;
        float gzN = linZN + linD*0.5f + gIn*0.5f;
        glDepthMask(GL_FALSE);
        for (int p=0;p<NPANES;p++) {
            float off=glassStart+p*paneStep+paneW*0.5f;
            drawGlassPanel(shader, I, gxP, paneY, tz+off, 0,0,0,
                               gIn, paneH, paneW, texHeliBody, glass, 0.35f);
            drawGlassPanel(shader, I, gxN, paneY, tz+off, 0,0,0,
                               gIn, paneH, paneW, texHeliBody, glass, 0.35f);
            drawGlassPanel(shader, I, tx+off, paneY, gzP, 0,0,0,
                               paneW, paneH, gIn, texHeliBody, glass, 0.35f);
            drawGlassPanel(shader, I, tx+off, paneY, gzN, 0,0,0,
                               paneW, paneH, gIn, texHeliBody, glass, 0.35f);
        }
        glDepthMask(GL_TRUE);
    }

  
    drawCubeTextured(shader, I, tx, cabTop2 - 0.12f, tz, 0, 0, 0,
                     cabW + 0.60f, 0.12f, cabW + 0.60f, txCTCorr, steel, 2, 24.0f, glm::vec2(2.2f, 2.2f));
    drawCubeTextured(shader, I, tx, cabTop2 + 0.22f, tz, 0, 0, 0,
                     cabW + 0.80f, 0.44f, cabW + 0.80f, txCTCeil, roof_c, 2, SH_WALL, glm::vec2((cabW + 0.80f) * 0.14f, 0.55f));

    


    {
        float deskH=0.88f, deskD=0.52f;
        float deskL = cabBodyW - 0.55f;
        float cHW   = cabBodyW * 0.5f;
        glm::vec3 deskCol = {0.14f,0.15f,0.18f};
        glm::vec3 fabCol  = {0.22f,0.24f,0.28f};
        auto addDesk = [&](float cx, float cz, float sx, float sz) {
            drawCubeTextured(shader, I, cx, cabFloorTop + deskH * 0.5f, cz, 0, 0, 0, sx, deskH, sz, texDex, deskCol, 2, SH_DARK,
                             glm::vec2(sx * 0.5f, deskH * 0.5f));
            drawCubeTextured(shader, I, cx, cabFloorTop + deskH + 0.03f, cz, 0, 0, 0, sx + 0.02f, 0.06f, sz + 0.02f,
                             texDex, deskCol, 2, SH_STEEL, glm::vec2((sx + 0.02f) * 0.5f, (sz + 0.02f) * 0.5f));
        };
        addDesk(tx+cHW-deskD*0.5f, tz,               deskD,  deskL);
        addDesk(tx-cHW+deskD*0.5f, tz,               deskD,  deskL);
        addDesk(tx,               tz+cHW-deskD*0.5f, deskL,  deskD);
        addDesk(tx,               tz-cHW+deskD*0.5f, deskL,  deskD);

        auto addFascia = [&](float cx, float cz, float sx, float sz) {
            drawCubeTextured(shader, I, cx, cabFloorTop + 0.14f, cz, 0, 0, 0, sx, 0.22f, sz, txCTW1, fabCol, 2, SH_DARK,
                             glm::vec2(sx * 0.4f, 0.35f));
        };
        addFascia(tx+cHW-deskD*0.5f, tz,               deskD*0.85f, deskL*0.96f);
        addFascia(tx-cHW+deskD*0.5f, tz,               deskD*0.85f, deskL*0.96f);
        addFascia(tx,               tz+cHW-deskD*0.5f, deskL*0.96f, deskD*0.85f);
        addFascia(tx,               tz-cHW+deskD*0.5f, deskL*0.96f, deskD*0.85f);
        //monitors
        float workY = cabFloorTop + deskH + 0.06f;
        auto setCylCab = [&](glm::vec3 c, float sh, float sp) {
            shader.use();
            shader.setInt("texMode", 0);
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };
        glm::vec3 monBezC  = {0.06f, 0.06f, 0.08f};
        glm::vec3 monBackC = {0.12f, 0.13f, 0.16f};
        glm::vec3 scrBlC   = {0.10f, 0.46f, 0.92f};
        glm::vec3 scrGnC   = {0.05f, 0.88f, 0.28f};
        glm::vec3 sframC   = {0.42f, 0.44f, 0.48f};
        auto drawCheckInMonitor = [&](glm::mat4 P, float deskTop) {
            drawCubeColored(shader, P, 0.04f, deskTop+0.02f, 0.f, 0,0,0,
                               0.08f, 0.03f, 0.10f, sframC, 1.0f, SH_STEEL, SP_STEEL);
            setCylCab(sframC, SH_STEEL, SP_STEEL);
            drawCylinder(shader,P, 0.04f, deskTop+0.08f, 0.f, 0,0,0, 0.025f, 0.12f, 0.025f);
            drawCubeColored(shader,P, -0.02f, deskTop+0.14f, 0.f, 0,0,0,
                            0.12f, 0.03f, 0.03f, sframC, 1.0f, SH_STEEL, SP_STEEL);
            drawHalfSphere(shader,P, -0.06f, deskTop+0.15f, 0.f, 0,0,0,
                           0.025f, 0.025f, 0.025f, sframC);
            drawCubeColored(shader,P, -0.04f, deskTop+0.30f, 0.f, 0,0,0,
                            0.04f, 0.28f, 0.42f, monBackC, 1.0f, 8.0f, 0.10f);
            drawCubeColored(shader,P, -0.065f, deskTop+0.30f, 0.f, 0,0,0,
                            0.02f, 0.30f, 0.44f, monBezC, 1.0f, 4.0f, 0.06f);
            shader.use();
            drawCubeTextured(shader, P, -0.076f, deskTop+0.30f, 0.f, 0,0,0,
                             0.008f, 0.26f, 0.38f, texMonitor, glm::vec3(1.0f), 1, 4.0f, glm::vec2(1.0f),
                             true, 1.0f, glm::vec2(0.0f), glm::vec3(0.15f));
            drawCubeColored(shader,P, -0.065f, deskTop+0.16f, 0.f, 0,0,0,
                            0.02f, 0.02f, 0.44f, monBezC, 1.0f, 4.0f, 0.06f);
            shader.setVec3("material.emissive", scrGnC * 0.60f);
            drawCubeColored(shader,P, -0.078f, deskTop+0.165f, 0.16f, 0,0,0,
                            0.004f, 0.008f, 0.008f, scrGnC, 1.0f, 4.0f, 0.05f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));

            // Desk Peripherals (Keyboard & Mouse)
            glm::vec3 kbCol = {0.14f, 0.14f, 0.16f};
            drawCubeColored(shader, P, -0.22f, deskTop+0.012f, 0.0f, 0,0,0,
                            0.12f, 0.018f, 0.24f, kbCol, 1.0f, 4.0f, 0.05f);
            drawFlatTex(shader, P, -0.22f, deskTop+0.0215f, 0.0f, 0.235f, 0.115f, texWorkKB, glm::vec3(1.0f), 0.0f, -90.0f, 0.0f);

            glm::vec3 padCol = {0.12f, 0.12f, 0.14f};
            drawCubeColored(shader, P, -0.22f, deskTop+0.004f, 0.26f, 0,0,0,
                            0.20f, 0.004f, 0.20f, padCol, 1.0f, 2.0f, 0.03f);
            drawHalfSphereTextured(shader, P, -0.22f, deskTop+0.006f, 0.26f, 0, 0.0f, 0,
                           0.10f, 0.04f, 0.05f, texWorkMouse, glm::vec3(1.0f), 32.0f, glm::vec2(1.0f));
        };
        for (int m=-1;m<=1;m++) {
            float mo = m * 1.60f;
            float mxP = tx + cHW - 0.20f;
            float mxN = tx - cHW + 0.20f;
            glm::mat4 PN = glm::translate(I, glm::vec3(mxN, 0.f, tz+mo))
                         * glm::rotate(I, glm::radians(180.0f), glm::vec3(0,1,0));
            drawCheckInMonitor(PN, workY);
            glm::mat4 PP = glm::translate(I, glm::vec3(mxP, 0.f, tz+mo));
            drawCheckInMonitor(PP, workY);
            glm::mat4 PZp = glm::translate(I, glm::vec3(tx+mo, 0.f, tz + cHW - 0.20f))
                          * glm::rotate(I, glm::radians(-90.0f), glm::vec3(0,1,0));
            drawCheckInMonitor(PZp, workY);
            glm::mat4 PZn = glm::translate(I, glm::vec3(tx+mo, 0.f, tz - cHW + 0.20f))
                          * glm::rotate(I, glm::radians(90.0f), glm::vec3(0,1,0));
            drawCheckInMonitor(PZn, workY);
        }
        // chairs
        glm::vec3 seatAC  = {0.18f, 0.35f, 0.68f};
        glm::vec3 headrstC= {0.12f, 0.16f, 0.22f};
        glm::vec3 darkSC  = {0.10f, 0.12f, 0.16f};
        auto drawStaffChairCab = [&](glm::mat4 P) {
            float F = cabFloorTop;
            for (int leg = 0; leg < 5; leg++) {
                float ang = leg * 72.0f;
                float dx = 0.18f * glm::sin(glm::radians(ang));
                float dz = 0.18f * glm::cos(glm::radians(ang));
                drawCubeTextured(shader,P, dx*0.5f, F+0.03f, dz*0.5f, 0,ang,0,
                                0.03f, 0.03f, 0.18f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));
                drawCylinderTextured(shader,P, dx, F+0.025f, dz, 0,0, glm::radians(90.0f),
                             0.02f, 0.02f, 0.02f, texDarkPlastic, darkSC, 2, 4.0f, glm::vec2(1.0f));

            }
            drawCylinderTextured(shader,P, 0, F+0.16f, 0, 0,0,0, 0.03f, 0.26f, 0.03f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));
            drawCylinderTextured(shader,P, 0, F+0.25f, 0, 0,0,0, 0.04f, 0.14f, 0.04f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));
            drawCubeTextured(shader,P, 0, F+0.35f, 0, 0,0,0,
                            0.20f, 0.03f, 0.20f, texDarkPlastic, darkSC, 2, 4.0f, glm::vec2(1.0f));

            drawCubeTextured(shader,P, 0, F+0.40f, 0, 0,0,0,
                            0.36f, 0.06f, 0.38f, texChairFabric, seatAC, 2, 8.0f, glm::vec2(1.0f));

            drawHalfSphere(shader,P, -0.16f, F+0.41f, 0, 0,0,0, 0.04f, 0.025f, 0.18f, seatAC);
            drawCubeTextured(shader,P, 0.18f, F+0.55f, 0, 0,0,0,
                            0.03f, 0.26f, 0.04f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));

            drawCubeTextured(shader,P, 0.20f, F+0.68f, 0, 0,0,0,
                            0.04f, 0.36f, 0.34f, texChairFabric, seatAC, 2, 8.0f, glm::vec2(1.0f));

            drawHalfSphere(shader,P, 0.17f, F+0.62f, 0, 180,0,0, 0.03f, 0.06f, 0.14f, seatAC);
            drawCubeTextured(shader,P, 0.20f, F+0.92f, 0, 0,0,0,
                            0.04f, 0.10f, 0.22f, texDarkPlastic, headrstC, 2, 8.0f, glm::vec2(1.0f));

            drawHalfSphere(shader,P, 0.17f, F+0.92f, 0, 180,0,0, 0.02f, 0.04f, 0.10f, headrstC);
            for (int hp : {-1, 1})
                drawCubeTextured(shader,P, 0.20f, F+0.86f, hp*0.08f, 0,0,0,
                                0.02f, 0.04f, 0.02f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));
            for (int s : {-1, 1}) {
                float armZ = s * 0.20f;
                drawCubeTextured(shader,P, 0.08f, F+0.50f, armZ, 0,0,0,
                                0.03f, 0.20f, 0.03f, texMetalFrame, sframC, 2, SH_STEEL, glm::vec2(1.0f));
                drawCubeTextured(shader,P, 0.04f, F+0.61f, armZ, 0,0,0,
                                0.14f, 0.025f, 0.05f, texDarkPlastic, darkSC, 2, 4.0f, glm::vec2(1.0f));
                drawHalfSphere(shader,P, 0.04f, F+0.624f, armZ, 0,0,0,
                               0.07f, 0.008f, 0.025f, darkSC);
            }

        };
        int idx = 8;
        for (int m=-1;m<=1;m++) {
            float mo = m * 1.60f;
            glm::mat4 Cp = glm::translate(I, glm::vec3(tx + cHW - deskD - 0.72f, 0.f, tz+mo))
                         * glm::rotate(I, glm::radians(180.0f + (chairAngle ? chairAngle[idx] : 0.0f)), glm::vec3(0,1,0));
            drawStaffChairCab(Cp);
            idx++;
            glm::mat4 Cn = glm::translate(I, glm::vec3(tx - cHW + deskD + 0.72f, 0.f, tz+mo))
                         * glm::rotate(I, glm::radians((chairAngle ? chairAngle[idx] : 0.0f)), glm::vec3(0,1,0));
            drawStaffChairCab(Cn);
            idx++;
            glm::mat4 Czp = glm::translate(I, glm::vec3(tx+mo, 0.f, tz + cHW - deskD - 0.72f))
                          * glm::rotate(I, glm::radians(90.0f + (chairAngle ? chairAngle[idx] : 0.0f)), glm::vec3(0,1,0));
            drawStaffChairCab(Czp);
            idx++;
            glm::mat4 Czn = glm::translate(I, glm::vec3(tx+mo, 0.f, tz - cHW + deskD + 0.72f))
                          * glm::rotate(I, glm::radians(-90.0f + (chairAngle ? chairAngle[idx] : 0.0f)), glm::vec3(0,1,0));
            drawStaffChairCab(Czn);
            idx++;
        }

        drawCubeTextured(shader, I, tx, cabFloorTop + 0.02f, tz, 0, 0, 0, shaftW + 0.32f, 0.04f, shaftW + 0.32f,
                         txCTCorr, steel, 2, 24.0f, glm::vec2(1.8f, 1.8f));
        glm::vec3 ceilCol = {0.35f,0.36f,0.38f};
        drawCubeTextured(shader, I, tx, cabCeilBot - 0.06f, tz, 0, 0, 0, cabBodyW * 0.92f, 0.10f, cabBodyW * 0.92f,
                         txCTCeil, ceilCol, 2, SH_DARK, glm::vec2(cabBodyW * 0.92f * 0.12f, 0.35f));
        glm::vec3 warmW={1.0f,0.95f,0.80f};
        shader.setVec3("material.emissive", warmW*0.65f);
        drawCubeColored(shader,I,tx,cabCeilBot-0.14f,tz,0,0,0,
                        cabBodyW*0.42f,0.04f,cabBodyW*0.42f, warmW,1.0f,4.0f,0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
    }


    drawCubeTextured(shader, I, tx, deckY + 0.35f, tz, 0, 0, 0, 2.0f, 0.70f, 2.0f, txCTCorr, dark, 2, 24.0f,
                     glm::vec2(2.4f, 2.4f));
    drawCubeTextured(shader, I, tx - 0.6f, deckY + 1.10f + 0.15f, tz, 0, 0, 0, 0.28f, 0.28f, 0.28f, txCTMetal, dark, 2, SH_DARK,
                     glm::vec2(0.9f, 0.9f));
    {
        glm::mat4 rm=glm::translate(I,glm::vec3(tx-0.6f,deckY+1.40f,tz));
        rm=glm::rotate(rm,glm::radians(10.0f),glm::vec3(1,0,0));
        drawCubeTextured(shader, rm, 0, 0, 0, 0, 0, 0, 0.05f, 1.00f, 1.80f, txCTCorr, steel, 2, 32.0f, glm::vec2(2.0f, 3.5f));
        drawCubeTextured(shader, rm, 0, 0, 0, 0, 0, 0, 0.05f, 0.08f, 1.80f, txCTMetal, dark, 2, SH_DARK, glm::vec2(0.5f, 2.0f));
    }
    float wsX=tx+1.5f, wsZ=tz;
    drawCubeTextured(shader, I, wsX, deckY + 1.0f, wsZ, 0, 0, 0, 0.07f, 2.0f, 0.07f, txCTMetal, steel, 2, SH_STEEL,
                     glm::vec2(0.4f, 2.5f));
    {
        glm::vec3 wd=globalWindDir;
        if (glm::length(glm::vec2(wd.x,wd.z))<0.001f) wd=glm::vec3(0,0,1);
        float sockYaw=atan2f(wd.x,wd.z);
        glm::mat4 WS=glm::translate(I,glm::vec3(wsX,deckY+2.0f,wsZ));
        WS=glm::rotate(WS,sockYaw,glm::vec3(0,1,0));
        drawCubeTextured(shader, WS, 0, 0, 0.40f, 0, 0, 0, 0.05f, 0.05f, 0.80f, txCTMetal, steel, 2, SH_STEEL, glm::vec2(0.35f, 1.2f));
        for (int b=0;b<4;b++) {
            glm::vec3 sc=(b%2==0)?orange:white;
            drawCubeTextured(shader, WS, 0, 0, 0.82f + b * 0.22f, 0, 0, 0, 0.06f, 0.14f - b * 0.02f, 0.22f,
                             (b % 2 == 0) ? txCTCorr : txCTW2, sc, 2, (b % 2 == 0) ? 24.0f : SH_WALL, glm::vec2(0.8f, 0.5f));
        }
    }
    drawCubeTextured(shader, I, tx, antBase + 2.0f, tz, 0, 0, 0, 0.08f, 4.0f, 0.08f, txCTCorr, dark, 2, 24.0f, glm::vec2(0.5f, 4.0f));
    for (int s:{-1,1}) {
        drawCubeTextured(shader, I, tx + s * 0.5f, antBase + 3.0f, tz, 0, 0, 0, 1.0f, 0.05f, 0.05f, txCTMetal, dark, 2, SH_DARK,
                         glm::vec2(2.0f, 0.2f));
        drawCubeTextured(shader, I, tx, antBase + 3.0f, tz + s * 0.5f, 0, 0, 0, 0.05f, 0.05f, 1.0f, txCTMetal, dark, 2, SH_DARK,
                         glm::vec2(0.2f, 2.0f));
    }
    drawCubeTextured(shader, I, tx + 0.5f, antBase + 2.8f, tz + 0.2f, 0, 0, 0, 0.04f, 1.4f, 0.04f, txCTMetal, steel, 2, SH_STEEL,
                     glm::vec2(0.25f, 2.0f));
    drawSphereTextured(shader, I, tx, antBase + 4.10f, tz, 0, 0, 0, 0.50f, 0.50f, 0.50f,
                       txCTRad, glm::vec3(0.94f, 0.94f, 0.96f), 2, 32.0f, glm::vec2(1.2f, 1.0f));
    drawConeTextured(shader, I, tx, antBase + 4.10f + 0.25f + 0.30f, tz, 0, 0, 0, 0.30f, 0.60f, 0.30f,
                     txCTW1, twAccent, 2, 16.0f, glm::vec2(1.2f, 1.0f));
}

//fuel tank
void drawFuelTanks(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 tankCol  = glm::vec3(0.90f, 0.90f, 0.92f);
    glm::vec3 steelCol = glm::vec3(0.50f, 0.53f, 0.58f);
    glm::vec3 pipeCol  = glm::vec3(0.38f, 0.40f, 0.44f);
    glm::vec3 ladderC  = glm::vec3(0.18f, 0.18f, 0.20f);

    const float tankData[2][2] = { {-16.0f, 12.0f}, {-16.0f, 21.0f} };
    const float tankR  = 1.50f;
    const float tankH  = 5.20f;
    const float baseY  = GND + 0.04f;
    const float tankCY = baseY + tankH * 0.5f;

    for (int t = 0; t < 2; t++) {
        float px = tankData[t][0];
        float pz = tankData[t][1];

        drawCubeTextured(shader, I, px, GND + 0.02f, pz, 0, 0, 0,
                         (tankR + 0.55f) * 2.0f, 0.06f, (tankR + 0.55f) * 2.0f,
                         texCorrugatedTank, steelCol, 2, 16.0f, glm::vec2(1.5f, 1.5f));


        drawCylinderTextured(shader, I,
                             px, tankCY, pz, 0, 0, 0,
                             tankR * 2.0f, tankH, tankR * 2.0f,
                             texCorrugatedTank, tankCol, 2, 32.0f,
                             glm::vec2(6.0f, 3.0f));


        drawSphereTextured(shader, I,
                           px, baseY + tankH + tankR * 0.28f-0.5f, pz, 0, 0, 0,
                           tankR * 2.0f, tankR * 0.56f, tankR * 2.0f,
                           texCorrugatedTank, tankCol, 1, 32.0f,
                           glm::vec2(4.0f, 0.6f));

        drawCylinderTextured(shader, I,
                             px, baseY + tankH * 0.76f, pz, 0, 0, 0,
                             (tankR + 0.18f) * 2.0f, 0.10f, (tankR + 0.18f) * 2.0f,
                             texCorrugatedTank, steelCol, 2, 64.0f,
                             glm::vec2(3.0f, 0.2f));

        drawCubeColored(shader, I, px + tankR - 0.04f, tankCY, pz,
                        0, 0, 0, 0.08f, tankH, 0.12f, ladderC, 1.0f, 8.0f, 0.05f);


        const float pipeRad = 0.12f;
        const float horizLen = 1.10f;
        const float shellInset = 0.04f;   
        float       surfZ = pz - tankR;   
        float       pipeX = px;           
        float       pipeY = baseY + 0.55f;
 
        float hPipeZ = surfZ + shellInset - horizLen * 0.5f;
        float hEndZ  = hPipeZ - horizLen * 0.5f;   

        drawCylinderTextured(shader, I,
                             pipeX, pipeY, hPipeZ,
                             90, 0, 0,
                             pipeRad, horizLen, pipeRad,
                             texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 1.0f));

        drawSphereTextured(shader, I,
                           pipeX, pipeY, hEndZ,
                           0, 0, 0,
                           0.16f, 0.16f, 0.16f,
                           texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 0.5f));

        float vBot   = GND - 0.22f;
        float vTop   = pipeY + 0.03f;    
        float vLen   = vTop - vBot;
        float vCentY = (vBot + vTop) * 0.5f;
        drawCylinderTextured(shader, I,
                             pipeX, vCentY, hEndZ,
                             0, 0, 0,
                             pipeRad, vLen, pipeRad,
                             texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 1.0f));
    }


    float midZ    = (tankData[0][1] + tankData[1][1]) * 0.5f;
    float pipeLen = (tankData[1][1] - tankData[0][1]) + 0.50f;
    drawCylinderTextured(shader, I,
                         tankData[0][0], baseY + 1.6f, midZ,
                         90, 0, 0,
                         0.16f, pipeLen, 0.16f,
                         texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 1.0f));
}


void drawTrafficCones(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 orange   = glm::vec3(1.00f, 0.40f, 0.02f);
    glm::vec3 whiteRef = glm::vec3(0.95f, 0.95f, 0.95f);
    glm::vec3 darkBase = glm::vec3(0.15f, 0.15f, 0.16f);

    const float coneBaseR = 0.14f;
    const float coneH     = 0.52f;
    const float coneX     = 9.5f;
    const float coneY     = GND + 0.01f + coneH * 0.5f;  
    const float coneZs[]  = { -12.0f, -8.0f, -4.0f, 0.0f, 4.0f, 8.0f, 12.0f };

    for (int i = 0; i < 7; i++) {
        float pz = coneZs[i];

    
        drawConeTextured(shader, I,
                         coneX, coneY, pz, 0, 0, 0,
                         coneBaseR * 2.0f, coneH, coneBaseR * 2.0f,
                         texTrafficCone, orange, 2, 8.0f,
                         glm::vec2(1.0f, 1.0f));

       
        const float bandR = coneBaseR * 0.44f;
        const float bandY = GND + 0.01f + coneH * 0.72f;
        drawCylinderTextured(shader, I,
                             coneX, bandY, pz, 0, 0, 0,
                             bandR * 2.0f, 0.05f, bandR * 2.0f,
                             texTrafficCone, whiteRef, 1, 64.0f,
                             glm::vec2(1.0f, 0.3f));

        
        drawCylinderTextured(shader, I,
                             coneX, GND + 0.013f, pz, 0, 0, 0,
                             coneBaseR * 2.8f, 0.026f, coneBaseR * 2.8f,
                             texTrafficCone, darkBase, 2, 8.0f,
                             glm::vec2(1.0f, 0.2f));
    }
}


static void drawMiniaturePlane(Shader& shader, glm::mat4 basePose, float s)
{
    glm::vec3 white  = glm::vec3(0.97f, 0.97f, 0.97f);
    glm::vec3 orange = glm::vec3(0.98f, 0.40f, 0.08f);
    glm::vec3 glass  = glm::vec3(0.25f, 0.85f, 0.90f);

    glm::mat4 I = glm::mat4(1.0f);


    glm::mat4 pose = basePose * glm::scale(I, glm::vec3(s));
    glm::mat4 P    = I;

    float bodyR   = 1.20f;
    float bodyLen = 8.0f;
    float zFront  = bodyLen * 0.5f;
    float zBack   = -bodyLen * 0.5f;

    glm::mat4 fus = glm::rotate(P, glm::radians(90.0f), glm::vec3(1, 0, 0));

    glm::mat4 fuselageVisual = glm::rotate(pose * fus, glm::radians(-90.0f), glm::vec3(1, 0, 0));


    shader.use();
    shader.setBool("useObjectColor", false);
    shader.setFloat("alpha", 1.0f);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setVec3("material.ambient",  white * 0.3f);
    shader.setVec3("material.diffuse",  white);
    shader.setVec3("material.specular", glm::vec3(0.4f));
    shader.setFloat("material.shininess", 32.0f);
    drawCylinder(shader, pose * fus, 0, 0, 0, 0, 0, 0, bodyR - 0.02f, bodyLen, bodyR);

    shader.setVec3("material.ambient",  white * 0.3f);
    shader.setVec3("material.diffuse",  white);
    shader.setVec3("material.specular", glm::vec3(0.4f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setFloat("alpha", 1.0f);
    drawHalfSphere(shader, pose, 0.0f, 0.0f, 3.99f, 90.0f, 0.0f, 0.0f,
                   bodyR - 0.02f, 2.0f, bodyR, white);


    drawGlassPanel(shader, pose * P, 0.0f, bodyR * 0.45f, zFront - 1.0f, 0, 0, 0,
                    bodyR * 0.6f, bodyR * 0.1f, bodyR * 0.5f, texHeliBody, glass, 0.35f);


    float winZ[5] = { zFront-3.6f, zFront-4.3f, zFront-5.0f, zFront-5.7f, zFront-6.4f };
    for (int i = 0; i < 5; i++) {
        drawGlassPanel(shader, fuselageVisual, -0.58f, 0.0f, winZ[i], 0,0,0,
                               0.06f, 0.30f, 0.42f, texHeliBody, glass, 0.35f);
        drawGlassPanel(shader, fuselageVisual, +0.58f, 0.0f, winZ[i], 0,0,0,
                               0.06f, 0.30f, 0.42f, texHeliBody, glass, 0.35f);
    }

    float wingZ       = zFront - 4.4f;
    float wingY       = -0.22f;
    float wingLenX    = 6.4f;
    float wingThkY    = 0.12f;
    float wingWidZ    = 1.0f;
    float halfWing    = wingLenX * 0.5f;
    float gap         = bodyR * 1.005f;
    float wingHalfLen = halfWing - gap;

    drawCubeColored(shader, pose * P,  +((gap + wingHalfLen) * 0.48f), wingY, wingZ, 0, 0, 0,
                    wingHalfLen, wingThkY, wingWidZ, white, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P,  -((gap + wingHalfLen) * 0.48f), wingY, wingZ, 0, 0, 0,
                    wingHalfLen, wingThkY, wingWidZ, white, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P,  +((gap + wingHalfLen) * 0.48f), wingY + 0.05f, wingZ + 0.385f, 0, 0, 0,
                    wingHalfLen + 0.05f, 0.04f, 0.22f, orange, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P,  -((gap + wingHalfLen) * 0.48f), wingY + 0.05f, wingZ + 0.385f, 0, 0, 0,
                    wingHalfLen + 0.05f, 0.04f, 0.22f, orange, 1.0f, 32.0f, 0.4f);

    float tipLenX   = 1.1f;
    float wingEdgeX = (gap * 0.5f) + wingHalfLen;
    float tipX      = wingEdgeX + tipLenX * 0.48f;
    drawTriPrism(shader, pose * P, +tipX - 0.05f, wingY, wingZ, 0.0f,   0.0f,   0.0f, tipLenX, wingThkY, wingWidZ, orange);
    drawTriPrism(shader, pose * P, -tipX + 0.05f, wingY, wingZ, 180.0f, 180.0f, 0.0f, tipLenX, wingThkY, wingWidZ, orange);

    for (int sv : {-1, 1}) {
        float ex = 1.75f * sv, ez = wingZ, ey = wingY - 0.3f;
        glm::mat4 eng = glm::rotate(glm::translate(P, glm::vec3(ex, ey, ez)),
                                    glm::radians(90.0f), glm::vec3(1, 0, 0));
        shader.use();
        shader.setBool("useObjectColor", false);
        shader.setFloat("alpha", 1.0f);
        shader.setVec3("material.ambient",  orange * 0.3f);
        shader.setVec3("material.diffuse",  orange);
        shader.setVec3("material.specular", glm::vec3(0.4f));
        shader.setFloat("material.shininess", 32.0f);
        drawCylinder(shader, pose * eng, 0, 0, 0, 0, 0, 0, 0.62f, 1.50f, 0.62f);

        glm::mat4 fan = glm::rotate(glm::translate(P, glm::vec3(ex, ey, ez + 0.83f)),
                                    glm::radians(90.0f), glm::vec3(1, 0, 0));
        shader.setVec3("material.ambient",  glm::vec3(0.21f));
        shader.setVec3("material.diffuse",  glm::vec3(0.70f));
        shader.setVec3("material.specular", glm::vec3(0.6f));
        shader.setFloat("material.shininess", 64.0f);
        drawCylinder(shader, pose * fan, 0, 0, 0, 0, 0, 0, 0.10f, 0.10f, 0.10f);
        for (int b = 0; b < 10; b++) {
            float ang = b * 36.0f;
            glm::mat4 blade = glm::rotate(fan, glm::radians(ang), glm::vec3(0, 1, 0));
            drawCubeColored(shader, pose * blade, 0, 0, 0.18f, 0, 0, 0,
                            0.05f, 0.02f, 0.36f, glm::vec3(0.70f), 1.0f, 64.0f, 0.6f);
        }
    }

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
    float orangeLen       = rightWingLen + 0.25f;

    drawCubeColored(shader, pose * P,  (tailWingCenterX + rightWingLen * 0.5f), tailWingY, tailWingZ,
                    0, 0, 0, orangeLen, tailWingThkY, tailWingWidZ, white, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P, -(tailWingCenterX + rightWingLen * 0.5f), tailWingY, tailWingZ,
                    0, 0, 0, orangeLen, tailWingThkY, tailWingWidZ, white, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P,  (tailWingCenterX + rightWingLen * 0.5f), tailWingY + 0.04f, tailWingZ + 0.27f,
                    0, 0, 0, orangeLen, 0.04f, 0.16f, orange, 1.0f, 32.0f, 0.4f);
    drawCubeColored(shader, pose * P, -(tailWingCenterX + rightWingLen * 0.5f), tailWingY + 0.04f, tailWingZ + 0.27f,
                    0, 0, 0, orangeLen, 0.04f, 0.16f, orange, 1.0f, 32.0f, 0.4f);

    float tailTipLenX = 0.55f;
    float tailTipX    = tailHalf + tailTipLenX * 0.48f;
    drawTriPrism(shader, pose * P, +tailTipX, tailWingY, tailWingZ, 0.0f,   0.0f,   0.0f, tailTipLenX, tailWingThkY, tailWingWidZ, orange);
    drawTriPrism(shader, pose * P, -tailTipX, tailWingY, tailWingZ, 180.0f, 180.0f, 0.0f, tailTipLenX, tailWingThkY, tailWingWidZ, orange);

    float finHeight  = 1.25f;
    float finBaseY   = bodyR * 0.98f;
    float finCenterY = finBaseY + finHeight * 0.5f;
    drawTriPrism(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.75f,
                 90.0f, 180.0f, 90.0f, finHeight, 0.12f, 1.90f, white);
    drawCubeColored(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.1f, 0, 0, 0,
                    0.15f, finHeight + 0.65f, 0.10f, orange, 1.0f, 32.0f, 0.4f);

    shader.setVec3("material.emissive", glm::vec3(0.0f));
}

static glm::mat4 matAlignLocalYToWorldDir(const glm::vec3& dir)
{
    const glm::vec3 y(0.0f, 1.0f, 0.0f);
    glm::vec3       d = glm::normalize(dir);
    float           c = glm::dot(y, d);
    if (c > 0.9999f)
        return glm::mat4(1.0f);
    if (c < -0.9999f)
        return glm::rotate(glm::mat4(1.0f), glm::pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));
    glm::vec3 axis = glm::cross(y, d);
    float     s    = glm::length(axis);
    axis /= s;
    float angle = std::atan2(s, c);
    return glm::rotate(glm::mat4(1.0f), angle, axis);
}


void drawGlobeDecoration(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 pedCol  = glm::vec3(0.48f, 0.50f, 0.54f);
    glm::vec3 ringCol = glm::vec3(0.62f, 0.64f, 0.68f);


    const float gx     = 50.0f;
    const float gz     = 0.0f;
    const float globeR = 1.20f;
    const float pedH   = 1.80f;
    const float pedR   = 0.16f;
    const float baseR  = 0.70f;


    const float discTop  = GND + 0.14f;
    const float poleTop  = discTop + pedH;               
    const float capCY    = poleTop + 0.06f;              
    const float capTop   = capCY   + 0.06f;              
    const float globeCY  = capTop  + globeR;            

    drawCylinderTextured(shader, I,
                         gx, GND + 0.07f, gz, 0, 0, 0,
                         baseR * 2.0f, 0.14f, baseR * 2.0f,
                         texCorrugatedTank, pedCol, 2, 32.0f, glm::vec2(1.5f, 0.3f));

    drawCylinderTextured(shader, I,
                         gx, discTop + pedH * 0.5f, gz, 0, 0, 0,
                         pedR * 2.0f, pedH, pedR * 2.0f,
                         texCorrugatedTank, pedCol, 2, 64.0f, glm::vec2(0.5f, 2.0f));

    drawCylinderTextured(shader, I,
                         gx, capCY, gz, 0, 0, 0,
                         0.36f, 0.12f, 0.36f,
                         texCorrugatedTank, ringCol, 2, 64.0f, glm::vec2(0.5f, 0.2f));

    const float spinRad = static_cast<float>(glfwGetTime()) * -0.35f;
    glm::mat4   Ry      = glm::rotate(I, spinRad, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec3   C(gx, globeCY, gz);

    {
        glm::mat4 globeM = glm::translate(I, C) * Ry;
        drawSphereTextured(shader, globeM,
                           0, 0, 0, 0, 0, 0,
                           globeR * 2.0f, globeR * 2.0f, globeR * 2.0f,
                           texEarthGlobe, glm::vec3(1.0f), 1, 32.0f,
                           glm::vec2(1.0f, 1.0f));
    }

    {
        const float s = 0.075f;
        const float slotPhi = 1.05f;
        glm::vec3   n0(cosf(slotPhi), 0.0f, sinf(slotPhi));
        glm::vec3   t0(-sinf(slotPhi), 0.0f, cosf(slotPhi));
        glm::vec3   n = glm::vec3(Ry * glm::vec4(n0, 0.0f));
        glm::vec3   t = glm::vec3(Ry * glm::vec4(t0, 0.0f));

        
        const float clearance  = 0.25f;
        const float attachDown = 0.034f;   
        float       orbitR     = globeR + clearance;
        glm::vec3   planePos   = C + orbitR * n;

        glm::vec3 right = glm::normalize(glm::cross(t, n));
        glm::mat4 baseRot(1.0f);
        baseRot[0] = glm::vec4(right, 0.0f);
        baseRot[1] = glm::vec4(n, 0.0f);
        baseRot[2] = glm::vec4(t, 0.0f);
        baseRot[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

        glm::mat4 basePose = glm::translate(I, planePos) * baseRot;

        glm::vec3 surf     = C + globeR * n;
        glm::vec3 pylonTop = planePos - attachDown * n;
        float     pylonLen = glm::length(pylonTop - surf);
        glm::vec3 pylonMid = 0.5f * (surf + pylonTop);
        const float strutR = 0.038f;

        shader.use();
        shader.setBool("useObjectColor", false);
        shader.setInt("texMode", 0);
        shader.setFloat("alpha", 1.0f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
        glm::vec3 strutCol = ringCol * 0.92f;
        shader.setVec3("material.ambient",  strutCol * 0.35f);
        shader.setVec3("material.diffuse",  strutCol);
        shader.setVec3("material.specular", glm::vec3(0.45f));
        shader.setFloat("material.shininess", 48.0f);

        glm::mat4 pylonParent = glm::translate(I, pylonMid) * matAlignLocalYToWorldDir(n);
        drawCylinder(shader, pylonParent, 0, 0, 0, 0, 0, 0, strutR, pylonLen, strutR);

        drawSphereTextured(shader, glm::translate(I, pylonTop), 0, 0, 0, 0, 0, 0,
                           strutR * 2.8f, strutR * 2.8f, strutR * 2.8f,
                           texCorrugatedTank, strutCol, 2, 48.0f, glm::vec2(0.4f, 0.4f));

        drawHalfSphere(shader,
                       glm::translate(I, surf + 0.018f * n) * matAlignLocalYToWorldDir(n),
                       0, 0, 0, 0, 0, 0,
                       0.085f, 0.085f, 0.085f, ringCol * 0.88f);

        drawMiniaturePlane(shader, basePose, s);
    }
}


static glm::vec3 fountainBezierPoint(glm::vec3 const& p0, glm::vec3 const& p1,
                                     glm::vec3 const& p2, glm::vec3 const& p3, float u)
{
    float o = 1.0f - u;
    return o * o * o * p0 + 3.0f * o * o * u * p1 + 3.0f * o * u * u * p2 + u * u * u * p3;
}

static glm::vec3 fountainBezierTangent(glm::vec3 const& p0, glm::vec3 const& p1,
                                       glm::vec3 const& p2, glm::vec3 const& p3, float u)
{
    float o = 1.0f - u;
    return 3.0f * o * o * (p1 - p0) + 6.0f * o * u * (p2 - p1) + 3.0f * u * u * (p3 - p2);
}

// Tube in world space along a cubic Bezier; start tangent matches nozzle aim so the jet leaves the fitting.
static void fountainStreamTubeFillVertsBezier(vector<float>& verts,
    glm::vec3 const& p0, glm::vec3 const& p1, glm::vec3 const& p2, glm::vec3 const& p3,
    float time, int streamIdx,
    int S, int R, float baseRadWorld)
{
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    const int nRing  = R;
    const int nSlice = S + 1;

    vector<glm::vec3> P(static_cast<size_t>(nSlice));
    for (int i = 0; i < nSlice; ++i) {
        float u = (S <= 0) ? 0.0f : (float)i / (float)S;
        glm::vec3 pt = fountainBezierPoint(p0, p1, p2, p3, u);
        // Tiny motion only away from the nozzle so the first rings stay locked to the head
        float wob = (u < 0.12f) ? 0.0f : (0.018f * sinf(time * 2.2f + streamIdx * 1.1f + u * 5.0f));
        pt.y += wob;
        P[static_cast<size_t>(i)] = pt;
    }

    verts.resize(static_cast<size_t>(nSlice) * nRing * 8);

    for (int i = 0; i < nSlice; ++i) {
        float u = (S <= 0) ? 0.0f : (float)i / (float)S;
        glm::vec3 T = fountainBezierTangent(p0, p1, p2, p3, u);
        if (glm::dot(T, T) < 1e-10f) {
            if (i == 0)
                T = fountainBezierTangent(p0, p1, p2, p3, 0.02f);
            else
                T = P[static_cast<size_t>(i)] - P[static_cast<size_t>(i - 1)];
        }
        T = glm::normalize(T);

        glm::vec3 Nn = glm::cross(worldUp, T);
        if (glm::dot(Nn, Nn) < 1e-8f)
            Nn = glm::cross(glm::vec3(1.0f, 0.0f, 0.0f), T);
        Nn = glm::normalize(Nn);
        glm::vec3 Bb = glm::normalize(glm::cross(T, Nn));

        float taperIn = glm::smoothstep(0.0f, 0.14f, u);
        float flare   = 1.0f + 0.12f * sinf(u * 25.132741f + time * 2.8f + streamIdx * 0.7f);
        float thinEnd = 1.0f - 0.18f * u * u;
        float rad     = baseRadWorld * taperIn * flare * thinEnd;
        rad           = glm::max(rad, 0.0035f);

        for (int j = 0; j < nRing; ++j) {
            float th = (float)j / (float)nRing * 6.2831853f;
            float co = cosf(th), si = sinf(th);
            glm::vec3 pos = P[static_cast<size_t>(i)] + rad * (co * Nn + si * Bb);
            glm::vec3 nrm = glm::normalize(co * Nn + si * Bb);
            float tcU = (float)j / (float)nRing;
            float tcV = u;
            size_t o = (static_cast<size_t>(i) * nRing + static_cast<size_t>(j)) * 8;
            verts[o + 0] = pos.x; verts[o + 1] = pos.y; verts[o + 2] = pos.z;
            verts[o + 3] = nrm.x; verts[o + 4] = nrm.y; verts[o + 5] = nrm.z;
            verts[o + 6] = tcU;   verts[o + 7] = tcV;
        }
    }
}


void drawFountain(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);
    float time = static_cast<float>(glfwGetTime());

    // Materials
    glm::vec3 marbleCol = glm::vec3(0.96f, 0.97f, 0.98f);
    glm::vec3 waterCol  = glm::vec3(0.75f, 0.90f, 1.00f);
    glm::vec3 foamCol   = glm::vec3(0.95f, 0.98f, 1.00f);

    // Position: In front of the globe, at the entry forecourt
    float fx = 56.0f;
    float fz = 0.0f;
    float fy = GND;

    // --- 1. Architectural Foundation (Stone Steps) ---
    drawCubeTextured(shader, I, fx, fy + 0.05f, fz, 0, 0, 0, 8.0f, 0.10f, 8.0f, 
                     texConcrete, glm::vec3(0.7f), 2, 4.0f, glm::vec2(2.0f, 2.0f));
    drawCylinderTextured(shader, I, fx, fy + 0.12f, fz, 0, 0, 0, 7.2f, 0.14f, 7.2f, 
                         texMarble, marbleCol * 0.9f, 2, 32.0f, glm::vec2(2.0f, 0.1f));

    // Lambda to draw a realistic basin with an inner floor and an raised rim for 'storing' water
    auto drawBasin = [&](float yBase, float widthOuter, float heightBlock, float rimHeight, float rimThick) {
        float innerR = (widthOuter / 2.0f) - rimThick;
        // The solid block forming the base and floor of the basin
        drawCylinderTextured(shader, I, fx, yBase + heightBlock * 0.5f, fz, 0, 0, 0, 
                             widthOuter, heightBlock, widthOuter, 
                             texMarble, marbleCol, 2, 64.0f, glm::vec2(2.0f, heightBlock*0.5f));
        // The raised rim structured as a loop of blocks
        float rimCY = yBase + heightBlock + rimHeight * 0.5f;
        float r = innerR + rimThick * 0.5f;
        int sides = 36;
        float stepAng = 360.0f / sides;
        float pieceLen = (2.0f * 3.14159f * r) / sides * 1.02f; 
        for (int j = 0; j < sides; ++j) {
            float angDeg = j * stepAng;
            float angRad = glm::radians(angDeg);
            float cx = fx + r * cosf(angRad);
            float cz = fz + r * sinf(angRad);
            drawCubeTextured(shader, I, cx, rimCY, cz, 0, -angDeg, 0, 
                             rimThick, rimHeight, pieceLen, 
                             texMarble, marbleCol, 2, 64.0f, glm::vec2(rimThick*2.0f, rimHeight*2.0f));
        }
    };

    // --- 2. Three-Tiered Ornate Basins (Marble) ---
    // Level 1: Bottom Basin
    drawBasin(fy + 0.19f, 6.0f, 0.35f, 0.20f, 0.20f);
    // Level 2: Middle Basin
    drawBasin(fy + 1.25f, 3.40f, 0.30f, 0.15f, 0.16f);
    // Level 3: Small Top Basin
    drawBasin(fy + 2.20f, 1.60f, 0.20f, 0.12f, 0.12f);

    // --- 3. Sculpted Ornate Pedestal (Lathed Look) ---
    drawCylinderTextured(shader, I, fx, fy + 0.90f, fz, 0, 0, 0, 1.00f, 1.40f, 1.00f, texMarble, marbleCol * 0.95f, 2, 64.0f, glm::vec2(0.5f, 1.0f));
    drawCylinderTextured(shader, I, fx, fy + 1.85f, fz, 0, 0, 0, 0.60f, 1.20f, 0.60f, texMarble, marbleCol * 0.95f, 2, 64.0f, glm::vec2(0.4f, 0.8f));
    drawCylinderTextured(shader, I, fx, fy + 2.70f, fz, 0, 0, 0, 0.35f, 0.60f, 0.35f, texMarble, marbleCol * 0.95f, 2, 64.0f, glm::vec2(0.2f, 0.5f));
    drawSphereTextured(shader, I, fx, fy + 0.80f, fz, 0, 0, 0, 1.15f, 0.40f, 1.15f, texMarble, marbleCol, 2, 64.0f, glm::vec2(1.0f, 0.5f));
    drawSphereTextured(shader, I, fx, fy + 1.70f, fz, 0, 0, 0, 0.75f, 0.30f, 0.75f, texMarble, marbleCol, 2, 64.0f, glm::vec2(0.8f, 0.4f));

    // --- 4. Water Systems ---
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // --- 4a. Water Surface Grid (generated once) ---
    static unsigned int waterVAO = 0;
    static unsigned int waterIndexCount = 0;
    if (waterVAO == 0) {
        std::vector<float> verts;
        std::vector<unsigned int> inds;
        int N = 48; // Reduced from 64 for performance
        for (int i = 0; i <= N; ++i) {
            for (int j = 0; j <= N; ++j) {
                float x = -1.0f + 2.0f * (float)i / N;
                float z = -1.0f + 2.0f * (float)j / N;
                float u = (float)i / N;
                float v = (float)j / N;
                verts.push_back(x); verts.push_back(0.0f); verts.push_back(z);
                verts.push_back(0.0f); verts.push_back(1.0f); verts.push_back(0.0f);
                verts.push_back(u); verts.push_back(v);
            }
        }
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < N; ++j) {
                float cx = -1.0f + 2.0f * (i + 0.5f) / N;
                float cz = -1.0f + 2.0f * (j + 0.5f) / N;
                if (cx * cx + cz * cz <= 1.05f) { // slightly larger to embed in walls
                    int tl = i * (N + 1) + j;
                    int tr = tl + 1;
                    int bl = (i + 1) * (N + 1) + j;
                    int br = bl + 1;
                    inds.push_back(tl); inds.push_back(bl); inds.push_back(tr);
                    inds.push_back(tr); inds.push_back(bl); inds.push_back(br);
                }
            }
        }
        waterIndexCount = (unsigned int)inds.size();
        unsigned int VBO, EBO;
        glGenVertexArrays(1, &waterVAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        glBindVertexArray(waterVAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, inds.size() * sizeof(unsigned int), inds.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
    }

    // --- 4b. Precompute impact points for the 8 local nozzle jets ---
    const int numNozzles = 8;
    float nozzleAngles[8];
    glm::vec3 impactPoints[8];
    for (int i = 0; i < numNozzles; ++i) {
        nozzleAngles[i] = glm::radians(i * (360.0f / numNozzles));
        float cosA = cosf(nozzleAngles[i]);
        float sinA = sinf(nozzleAngles[i]);
        float rE = (i % 2 == 0) ? 0.55f : 1.1f;
        impactPoints[i] = glm::vec3(fx + rE * cosA, fy + 1.68f, fz + rE * sinA);
    }

    // --- 4c. Water Surfaces (single pass per basin, Fresnel-enhanced) ---
    auto drawWaterSurface = [&](float yLevel, float diam, float safeR, int basinType) {
        glm::mat4 m1 = glm::translate(I, glm::vec3(fx, yLevel, fz));
        m1 = glm::scale(m1, glm::vec3(diam / 2.0f, 1.0f, diam / 2.0f));
        m1 = glm::rotate(m1, time * 0.04f, glm::vec3(0, 1, 0));

        shader.use();
        shader.setInt("isWaterSurface", 1);
        shader.setInt("isWater", 1);
        shader.setFloat("time", time);
        shader.setInt("uvUseRemap", 0);
        shader.setVec3("fountainCenter", glm::vec3(fx, 0.0f, fz));
        shader.setFloat("basinRadius", safeR);

        if (basinType == 1) {
            shader.setInt("numImpacts", 8);
            for(int i=0; i<8; ++i) {
                shader.setVec3("impactPoints[" + std::to_string(i) + "]", impactPoints[i]);
            }
        } else if (basinType == 2) {
            // Central falling droplet array simulates a large, continuous circular ripple exactly at fountain center
            shader.setInt("numImpacts", 1);
            shader.setVec3("impactPoints[0]", glm::vec3(fx, 0.0f, fz)); // landing at true center
        } else {
            shader.setInt("numImpacts", 0);
        }

        shader.setInt("texMode", 2);
        shader.setInt("texUnit", 0);
        shader.setBool("useObjectColor", false);
        shader.setVec3("material.ambient", waterCol * 0.3f);
        shader.setVec3("material.diffuse", waterCol * 0.9f);
        shader.setVec3("material.specular", glm::vec3(0.8f));
        shader.setFloat("material.shininess", 196.0f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
        shader.setFloat("alpha", 0.65f);
        shader.setVec2("texScale", glm::vec2(2.5f, 2.5f));
        shader.setVec2("texOffset", glm::vec2(time * 0.02f, time * 0.015f));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texFountainWater);

        shader.setMat4("model", m1);
        glBindVertexArray(waterVAO);
        glDrawElements(GL_TRIANGLES, waterIndexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        shader.setInt("isWaterSurface", 0);
        shader.setInt("isWater", 0);
        shader.setInt("numImpacts", 0); // reset
        shader.setVec2("texOffset", glm::vec2(0.0f));
    };

    // Make basin water scale entirely past the marble corners (radius 1.71 and 0.81 respectively)
    drawWaterSurface(fy + 0.720f, 5.60f, 2.65f, 0);   // Bottom basin
    drawWaterSurface(fy + 1.702f, 3.42f, 1.71f, 1);  // Middle basin (Flush with rim top and perfectly wide)
    drawWaterSurface(fy + 2.522f, 1.62f, 0.81f, 2);  // Top basin (Flush with rim top and perfectly wide)

    // --- 4d. Nozzle Mechanics (8 brass nozzles in lower basin) ---
    glm::vec3 brassCol = glm::vec3(0.85f, 0.60f, 0.20f);

    for (int i = 0; i < numNozzles; ++i) {
        float cosA = cosf(nozzleAngles[i]);
        float sinA = sinf(nozzleAngles[i]);
        float rS = 2.4f, yS = fy + 0.72f;
        float rE = (i % 2 == 0) ? 0.55f : 1.1f;
        float yE = (i % 2 == 0) ? fy + 2.50f : fy + 1.68f;

        // Nozzle direction perfectly aligns to target
        glm::vec3 basePos = glm::vec3(fx + rS * cosA, yS + 0.05f, fz + rS * sinA);
        glm::vec3 nDir = glm::normalize(glm::vec3((rE - rS) * cosA, (yE - yS) * 2.5f, (rE - rS) * sinA));
        glm::mat4 nM = glm::translate(I, basePos) * matAlignLocalYToWorldDir(nDir);

        // Flange + pipe
        drawCylinderTextured(shader, nM, 0, 0, 0, 0, 0, 0, 0.05f, 0.12f, 0.03f, texWcChrome, brassCol, 2, 64.0f, glm::vec2(1.0f));
    }

    // --- 4e. Central Top Nozzle Assembly ---
    drawCylinderTextured(shader, I, fx, fy + 2.52f, fz, 0, 0, 0, 0.20f, 0.04f, 0.20f, texWcChrome, brassCol, 2, 64.0f, glm::vec2(1.0f)); 
    drawCylinderTextured(shader, I, fx, fy + 2.57f, fz, 0, 0, 0, 0.10f, 0.14f, 0.10f, texWcChrome, brassCol, 2, 64.0f, glm::vec2(1.0f)); 
    drawSphereTextured(shader, I, fx, fy + 2.66f, fz, 0, 0, 0, 0.22f, 0.08f, 0.22f, texWcChrome, brassCol, 2, 64.0f, glm::vec2(1.0f)); 

    // --- 5. Water Streams: one smooth tube per nozzle along the arc (no stacked cylinder segments) ---
    shader.setInt("isWater", 1);
    shader.setInt("isWaterStream", 0);
    shader.setInt("isWaterfall", 0);
    shader.setFloat("time", time);

    const int streamSlices = 48;
    const int streamRings  = 16;
    const float streamRad  = 0.020f;

    static unsigned int streamTubeVAO = 0, streamTubeVBO = 0, streamTubeEBO = 0;
    static unsigned int streamTubeIndexCount = 0;
    static vector<float> streamTubeVerts;
    static vector<unsigned int> streamTubeInds;

    if (streamTubeVAO == 0) {
        streamTubeInds.clear();
        for (int si = 0; si < streamSlices; ++si) {
            for (int rj = 0; rj < streamRings; ++rj) {
                int rjn = (rj + 1) % streamRings;
                unsigned a = (unsigned)(si * streamRings + rj);
                unsigned b = (unsigned)(si * streamRings + rjn);
                unsigned c = (unsigned)((si + 1) * streamRings + rj);
                unsigned d = (unsigned)((si + 1) * streamRings + rjn);
                streamTubeInds.push_back(a); streamTubeInds.push_back(c); streamTubeInds.push_back(b);
                streamTubeInds.push_back(b); streamTubeInds.push_back(c); streamTubeInds.push_back(d);
            }
        }
        streamTubeIndexCount = (unsigned)streamTubeInds.size();
        glGenVertexArrays(1, &streamTubeVAO);
        glGenBuffers(1, &streamTubeVBO);
        glGenBuffers(1, &streamTubeEBO);
        glBindVertexArray(streamTubeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, streamTubeVBO);
        glBufferData(GL_ARRAY_BUFFER,
                     (size_t)(streamSlices + 1) * (size_t)streamRings * 8 * sizeof(float),
                     nullptr, GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, streamTubeEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     streamTubeInds.size() * sizeof(unsigned int),
                     streamTubeInds.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
    }

    // --- 5a. Upward arc streams (Bezier matches nozzle aim + exit offset; no gap at brass) ---
    for (int i = 0; i < numNozzles; ++i) {
        float cosA = cosf(nozzleAngles[i]);
        float sinA = sinf(nozzleAngles[i]);
        float rS = 2.4f, yS = fy + 0.72f;
        float rE = (i % 2 == 0) ? 0.55f : 1.1f;
        float yE = (i % 2 == 0) ? fy + 2.50f : fy + 1.68f;

        glm::vec3 basePos(fx + rS * cosA, yS + 0.05f, fz + rS * sinA);
        glm::vec3 nDir = glm::normalize(glm::vec3((rE - rS) * cosA, (yE - yS) * 2.5f, (rE - rS) * sinA));
        glm::vec3 P0 = basePos + nDir * 0.052f;
        glm::vec3 P3(fx + rE * cosA, yE, fz + rE * sinA);
        glm::vec3 P1 = P0 + nDir * 1.05f;
        glm::vec3 vEnd((P3.x - P0.x) * 0.28f, -1.0f, (P3.z - P0.z) * 0.28f);
        if (glm::dot(vEnd, vEnd) < 1e-8f)
            vEnd = glm::vec3(0.0f, -1.0f, 0.0f);
        vEnd = glm::normalize(vEnd);
        glm::vec3 P2 = P3 - vEnd * 0.92f;

        fountainStreamTubeFillVertsBezier(streamTubeVerts, P0, P1, P2, P3,
                                          time, i, streamSlices, streamRings, streamRad);

        glBindBuffer(GL_ARRAY_BUFFER, streamTubeVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, streamTubeVerts.size() * sizeof(float), streamTubeVerts.data());

        shader.use();
        shader.setInt("uvUseRemap", 0);
        shader.setInt("isWaterSurface", 0);
        shader.setInt("isWaterfall", 0);
        shader.setInt("isWaterStream", 0);
        shader.setInt("isWater", 1);
        shader.setInt("numImpacts", 0);
        shader.setFloat("time", time);
        shader.setInt("texMode", 2);
        shader.setInt("texUnit", 0);
        shader.setBool("useObjectColor", false);
        shader.setVec3("material.ambient", waterCol * 0.45f);
        shader.setVec3("material.diffuse", waterCol * 0.92f);
        shader.setVec3("material.specular", glm::vec3(0.92f));
        shader.setFloat("material.shininess", 96.0f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
        shader.setFloat("alpha", 0.58f);
        shader.setVec2("texScale", glm::vec2(3.0f, 7.0f));
        shader.setVec2("texOffset", glm::vec2(0.0f, -time * 6.0f));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texFountainWater);
        shader.setMat4("model", I);

        glBindVertexArray(streamTubeVAO);
        glDrawElements(GL_TRIANGLES, streamTubeIndexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        // Physics-based spray droplets ejected from alongside the stream near the nozzle.
        // Each particle is launched with stream-tangent velocity + small angular spread,
        // then follows a real gravity arc so they visibly fly off the jet, not float along it.
        const int sprayN = 30;
        const glm::vec3 wUp(0.0f, 1.0f, 0.0f);
        for (int sp = 0; sp < sprayN; ++sp) {
            // Deterministic per-particle seeds (no time-varying seeds for launch params —
            // time only drives the lifecycle age so the trajectory stays coherent).
            float r0 = sinf((float)sp * 17.3f  + (float)i * 11.7f);
            float r1 = sinf((float)sp * 29.1f  + (float)i *  5.3f);
            float r2 = cosf((float)sp * 41.7f  + (float)i *  7.9f);
            float r3 = cosf((float)sp * 13.3f  + (float)i * 23.1f);

            // Lifecycle: slightly different rate per particle so resets stagger
            float lifeRate  = 2.2f + fabsf(r0) * 1.4f;           // 2.2 – 3.6 cycles/sec
            float phaseOff  = (float)sp / sprayN + r1 * 0.12f;
            float age       = fmod(time * lifeRate + phaseOff, 1.0f);  // 0..1

            // Launch position: biased toward nozzle exit (low u), some scatter further along
            float uLaunch = 0.04f + fabsf(r2) * 0.42f;
            uLaunch = glm::clamp(uLaunch, 0.03f, 0.95f);
            glm::vec3 launchPos = fountainBezierPoint(P0, P1, P2, P3, uLaunch);
            glm::vec3 streamDir = fountainBezierTangent(P0, P1, P2, P3, uLaunch);
            if (glm::dot(streamDir, streamDir) < 1e-10f)
                streamDir = fountainBezierTangent(P0, P1, P2, P3, glm::clamp(uLaunch, 0.04f, 0.96f));
            streamDir = glm::normalize(streamDir);

            // Perpendicular frame at launch point
            glm::vec3 Nn = glm::cross(wUp, streamDir);
            if (glm::dot(Nn, Nn) < 1e-8f) Nn = glm::cross(glm::vec3(1.0f, 0.0f, 0.0f), streamDir);
            Nn = glm::normalize(Nn);
            glm::vec3 Bb = glm::normalize(glm::cross(streamDir, Nn));

            // Launch velocity: stream direction ± small sideways cone (6–26°)
            float halfCone   = glm::radians(6.0f + fabsf(r3) * 20.0f);
            float lateralAng = r0 * 3.14159265f;   // full 360° around the stream axis
            glm::vec3 launchDir =
                streamDir  * cosf(halfCone) +
                (Nn * cosf(lateralAng) + Bb * sinf(lateralAng)) * sinf(halfCone);
            float speed    = 2.0f + fabsf(r1) * 2.5f;   // 2.0 – 4.5 m/s
            glm::vec3 launchVel = launchDir * speed;

            // Newtonian ballistic: pos = p0 + v*t - ½g·t²
            float lifetime  = 0.30f + fabsf(r2) * 0.35f;   // 0.30 – 0.65 sec
            float t_phys    = age * lifetime;
            const float G   = 9.8f;
            glm::vec3 pos   = launchPos
                            + launchVel * t_phys
                            - glm::vec3(0.0f, 0.5f * G * t_phys * t_phys, 0.0f);

            // Velocity at t_phys for elongation direction
            glm::vec3 velNow = launchVel - glm::vec3(0.0f, G * t_phys, 0.0f);
            float velLen = glm::length(velNow);
            if (velLen < 0.01f) velLen = 0.01f;
            glm::vec3 velDir = velNow / velLen;

            // Appearance: fade out, stretch along travel direction
            float alpha  = (1.0f - age * 0.80f) * 0.62f;
            float sz     = 0.0038f + fabsf(r3) * 0.0065f;
            float elongY = 1.0f + velLen * 0.030f;

            glm::mat4 dM = glm::translate(I, pos) * matAlignLocalYToWorldDir(velDir);
            drawSphereTextured(shader, dM, 0, 0, 0, 0, 0, 0,
                               sz, sz * elongY, sz,
                               texFountainWater, waterCol * (0.88f + 0.12f * fabsf(r0)),
                               2, 56.0f, glm::vec2(1.0f), true, alpha);
        }

        // Small splash rebounds at impact point
        const int splashN = 6;
        for (int sd = 0; sd < splashN; ++sd) {
            float sAge  = fmod(time * 3.8f + (float)sd / splashN + (float)i * 0.17f, 1.0f);
            float sH    = 0.18f * sAge - 0.18f * sAge * sAge;
            float sSpr  = 0.18f * sAge;
            float sdAng = sd * 60.0f + nozzleAngles[i] * 57.3f;
            float sdx   = fx + rE * cosA + sSpr * cosf(glm::radians(sdAng));
            float sdz   = fz + rE * sinA + sSpr * sinf(glm::radians(sdAng));
            float sdy   = yE + sH;
            glm::vec3 sVel = glm::normalize(glm::vec3(
                sSpr * cosf(glm::radians(sdAng)), sH + 0.01f,
                sSpr * sinf(glm::radians(sdAng))));
            glm::mat4 sM = glm::translate(I, glm::vec3(sdx, sdy, sdz))
                         * matAlignLocalYToWorldDir(sVel);
            float sDropR = 0.007f + 0.005f * sinf((float)sd * 31.4f + (float)i * 7.7f);
            drawSphereTextured(shader, sM, 0, 0, 0, 0, 0, 0,
                               sDropR * 1.1f, sDropR,  sDropR * 1.1f,
                               texFountainWater, foamCol, 2, 32.0f,
                               glm::vec2(1.0f), true, 0.72f * (1.0f - sAge));
        }
    }

    // --- 5b. 360-Degree Physics Sprinkler (Top Nozzle) ---
    shader.setInt("isWaterStream", 0);
    shader.setInt("isWater", 1);
    const int sprinkleN = 250;
    const float G = 9.8f;
    for (int d = 0; d < sprinkleN; ++d) {
        float r0 = sinf((float)d * 12.9898f);
        float r1 = cosf((float)d * 78.233f);
        float r2 = sinf((float)d * 37.719f);
        
        float lifeRate = 0.5f + fabsf(r0) * 0.4f; // 0.5 - 0.9 cycles/sec
        float age = fmod(time * lifeRate + (float)d / sprinkleN, 1.0f);
        
        // Nozzle is at fy + 2.66f
        float launchH = fy + 2.66f;
        
        // Random 360 degree 
        float ang = (float)d * 137.508f; // Golden ratio spherical dist approx
        
        // Velocity (up and out)
        float speedOut = 1.0f + fabsf(r1) * 1.5f; 
        float speedUp  = 2.5f + fabsf(r2) * 1.2f; 
        
        glm::vec3 launchDir = glm::normalize(glm::vec3(cosf(glm::radians(ang)) * speedOut, speedUp, sinf(glm::radians(ang)) * speedOut));
        float totalSpeed = 2.0f + fabsf(r0);
        glm::vec3 vel0 = launchDir * totalSpeed;
        
        float t_phys = age * 2.5f; // life up to 2.5 seconds
        
        glm::vec3 pos = glm::vec3(fx, launchH, fz) + vel0 * t_phys - glm::vec3(0.0f, 0.5f * G * t_phys * t_phys, 0.0f);
        
        // Velocity now
        glm::vec3 velNow = vel0 - glm::vec3(0.0f, G * t_phys, 0.0f);
        glm::vec3 velDir = glm::normalize(velNow);
        if (glm::length(velNow) < 0.01f) velDir = glm::vec3(0, -1, 0);
        
        float elongY = 1.0f + glm::length(velNow) * 0.06f; 
        float sz = 0.007f + fabsf(r1) * 0.008f;
        
        float alpha = (1.0f - age * age) * 0.75f;
        if(pos.y > fy + 0.7f) {
            glm::mat4 dM = glm::translate(I, pos) * matAlignLocalYToWorldDir(velDir);
            drawSphereTextured(shader, dM, 0, 0, 0, 0, 0, 0, sz, sz * elongY, sz,
                               texFountainWater, foamCol, 2, 48.0f, glm::vec2(1.0f), true, alpha);
        }
    }

    // --- 5c. Overflow Cascades (Irregular Cylinder Sheet) ---
    // Using capless open-cylinder mesh with 12 vertical stacks so
    // the isWaterfall vertex shader has enough rings to produce torn, jagged
    // edges at both the top lip and the bottom landing.
    shader.setInt("isWaterStream", 0);
    shader.setInt("isWaterfall", 1);
    shader.setInt("isWater", 1);
    shader.setFloat("time", time);

    static unsigned int wfVAO = 0, wfVBO = 0, wfEBO = 0;
    static unsigned int wfIdxCount = 0;
    if (wfVAO == 0) {
        const int WN = 72;   // angular segments
        const int WM = 16;   // vertical stacks for jaggy edges
        vector<float>        wv;
        vector<unsigned int> wi;
        wv.reserve((WN + 1) * (WM + 1) * 8);
        for (int j = 0; j <= WN; ++j) {
            float ang = (float)j / WN * 6.2831853f;
            float cosA = cosf(ang), sinA = sinf(ang);
            for (int i = 0; i <= WM; ++i) {
                float vv = (float)i / WM;           // 0 = top, 1 = bottom
                float y  = 0.5f - vv;               // +0.5 top … -0.5 bottom
                wv.insert(wv.end(), {
                    cosA * 0.5f, y, sinA * 0.5f,    // pos (r=0.5)
                    cosA, 0.0f, sinA,                // outward normal
                    (float)j / WN, vv                // uv
                });
            }
        }
        for (int j = 0; j < WN; ++j) {
            for (int i = 0; i < WM; ++i) {
                unsigned a = (unsigned)(j * (WM + 1) + i);
                unsigned b = a + 1;
                unsigned c = (unsigned)((j + 1) * (WM + 1) + i);
                unsigned d = c + 1;
                // front + back faces
                wi.insert(wi.end(), { a, c, b,  b, c, d });
                wi.insert(wi.end(), { b, c, a,  d, c, b });
            }
        }
        wfIdxCount = (unsigned int)wi.size();
        glGenVertexArrays(1, &wfVAO);
        glGenBuffers(1, &wfVBO);
        glGenBuffers(1, &wfEBO);
        glBindVertexArray(wfVAO);
        glBindBuffer(GL_ARRAY_BUFFER, wfVBO);
        glBufferData(GL_ARRAY_BUFFER, wv.size() * sizeof(float), wv.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wfEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, wi.size() * sizeof(unsigned int), wi.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
    }

    auto drawOpenCurtain = [&](float cy, float scX, float scY,
                               glm::vec3 tint, float alpha, float texU, float texV, float scroll) {
        glm::mat4 m = glm::translate(I, glm::vec3(fx, cy, fz));
        m = glm::scale(m, glm::vec3(scX, scY, scX));
        shader.use();
        shader.setInt("uvUseRemap", 0);
        shader.setInt("isWaterSurface", 0);
        shader.setInt("isWaterfall", 1);  // TURNED ON for irregular surfaces!
        shader.setInt("isWaterStream", 0);
        shader.setInt("isWater", 1);
        shader.setFloat("time", time);
        shader.setInt("texMode", 2);
        shader.setInt("texUnit", 0);
        shader.setBool("useObjectColor", false);
        shader.setVec3("material.ambient",   tint * 0.35f);
        shader.setVec3("material.diffuse",   tint);
        shader.setVec3("material.specular",  glm::vec3(0.90f));
        shader.setFloat("material.shininess", 96.0f);
        shader.setVec3("material.emissive",  glm::vec3(0.0f));
        shader.setFloat("alpha", alpha);
        shader.setVec2("texScale",  glm::vec2(texU, texV));
        shader.setVec2("texOffset", glm::vec2(0.0f, -time * scroll));
        shader.setMat4("model", m);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texFountainWater);
        glBindVertexArray(wfVAO);
        glDrawElements(GL_TRIANGLES, wfIdxCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    };

    // Make heights mathematically perfect so bottom edge exactly touches lower basin surface 
    // to allow 'botMask' in shader to jag the edge nicely above water
    float topCenterY = (2.52f + 1.68f) / 2.0f; // 2.10 
    float topHeight = 2.52f - 1.68f;           // 0.84
    float midCenterY = (1.70f + 0.72f) / 2.0f; // 1.21
    float midHeight = 1.70f - 0.72f;           // 0.98

    // The scaleX corresponds to the exact diam we set for the water geometries so they intersect properly!
    drawOpenCurtain(fy + topCenterY, 1.62f, topHeight, waterCol * 0.95f, 0.78f,  8.0f, 2.5f, 5.5f);
    drawOpenCurtain(fy + midCenterY, 3.42f, midHeight, waterCol * 0.88f, 0.72f, 16.0f, 3.0f, 4.5f);

    shader.setInt("isWater", 0);
    glDisable(GL_BLEND);
    drawAnalogClock(shader, I);
}


void drawAirport(Shader& shader, float stallDoorAngle[6], float chairAngle[20])
{
    drawRunway(shader);
    drawTerminalBuilding(shader, stallDoorAngle, chairAngle);
    drawControlTower(shader, chairAngle);
    drawFuelTanks(shader);
    drawTrafficCones(shader);
    drawFountain(shader);
    drawGlobeDecoration(shader);
    // commented out so humans remain in code but are not rendered
    // drawHumans(shader);
    drawTrees(shader, windTimer);   // Fractal trees beside fuel tanks

    // Landside Front Gate Entrance Arch explicitly evaluated cleanly forward of the facade avoiding interior clipping
    extern void drawGateArchBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float scaleFactor, glm::vec3 color, float spec, float shininess, unsigned int texID);
    extern unsigned int texWcWall; // A bright beige aesthetic structural texture loaded globally in main
    drawGateArchBSA(shader, glm::mat4(1.0f), 44.0f, -1.5f, 0.0f, 1.0f, glm::vec3(0.9f, 0.85f, 0.70f), 1.0f, 64.0f, texWcWall);

    // Render Wide Parallel B-Spline Banner overlay placed directly flush out-front of structural arch
    extern void drawGateBannerBSA(Shader& shader, glm::mat4 parentTrans, float posX, float posY, float posZ, float scaleFactor, glm::vec3 color, unsigned int texID);
    extern unsigned int texArcBanner;
    drawGateBannerBSA(shader, glm::mat4(1.0f), 44.0f, -1.5f, 0.0f, 1.0f, glm::vec3(1.0f), texArcBanner);
}


// ── Deferred transparent glass pass ─────────
// Flushes the glass queue populated during drawAirport()
void drawAirportGlass(Shader& shader)
{
    extern void replayAndClearGlassQueue(Shader& shader);
    replayAndClearGlassQueue(shader);
}




