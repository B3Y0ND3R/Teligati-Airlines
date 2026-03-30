#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "airplane.h"
#include "airport.h"
#include "stb_image.h"   // stbi_info Ã¢â‚¬â€ reads image dimensions without loading pixels
using namespace std;

static const float GND = -0.5f;   // Y of green ground top surface

// World positions for terminal interior point lights (18 on the 3×3 lobby grid + 2 washroom).
// drawTerminalBuilding draws matching pendant geometry at these locations.
void airportFillTerminalInteriorPointLightPositions(glm::vec3 out[NR_TERMINAL_INTERIOR_POINT_LIGHTS])
{
    const float cx  = 26.5f, bD = 28.0f, WT = 0.26f, bH = 5.0f;
    float fX = cx - bD * 0.5f, bkX = cx + bD * 0.5f;
    float bodyFX = fX + WT, bodyBX = bkX - WT;
    // Same partition X as TERMINAL INTERIOR floor slabs (drawTerminalBuilding)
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
    // Washroom block (Zone 3, +Z): one pendant per half — same Y as main terminal grid.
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

namespace {

// Textured sphere with optional translucency + emissive (restaurant-style glass bulb).
void drawPendantGlobeSphere(Shader& shader, glm::mat4 const& I,
                              float px, float py, float pz, float radius,
                              unsigned int texID, glm::vec3 const& tint,
                              glm::vec3 const& emissive, float alpha,
                              glm::vec2 const& texScale)
{
    int mode = (texMode > 0) ? texMode : 2;
    shader.use();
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
    // createSphereTex uses radius 0.5 in model space → world radius = 0.5 * scale
    glm::mat4 m = glm::translate(I, glm::vec3(px, py, pz));
    m = glm::scale(m, glm::vec3(radius * 2.0f));
    shader.setMat4("model", m);
    glBindVertexArray(sphereTexVAO);
    glDrawElements(GL_TRIANGLES, sphereTexIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
    if (alpha < 0.999f)
        glDisable(GL_BLEND);
}

void drawFilamentCoil(Shader& shader, glm::mat4 const& I,
                      float px, float py, float pz, glm::vec3 const& em)
{
    // Unit cylinder radius 0.5 in mesh → world radius = 0.5 * scX (same ×2 rule as tanks).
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

// Small unlit “hot” core so the lamp reads bright even when point lights are dimmed.
void drawBulbHotCore(Shader& shader, glm::mat4 const& I, float px, float py, float pz,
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

} // namespace

// Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
//  WALL-WITH-HOLES APPROACH
//  Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
//  Instead of one solid-slab wall + glass overlaid on top (Z-fight), every
//  facade is built from wall PANELS that go AROUND the openings.  Glass panes
//  are placed INSIDE the holes, never on the same plane as any solid panel,
//  so Z-fighting is geometrically impossible.
//
//  Walls are 0.26 units thick.  The inner body of each building is shifted so
//  its front/back faces sit exactly behind the facade panels (no face overlap).
// Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬

// Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ Runway (matte materials, no changes needed) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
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

    // Main asphalt runway with realistic tiling (repeats every 4 units)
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

    // Terminal concrete surround Ã¢â‚¬â€ same Y as runway shoulder strips (GND+0.01)
    // so the surfaces are flush, no visible step between them.
    // Starts at X=9.5 (half-metre past shoulder strip edge at X=9) so they
    // never share the same XZ area Ã¢â€ â€™ no z-fighting, just a thin grass seam.
    // Main pad: covers building perimeter, fX airside, bkX landside.
    drawCubeTextured(shader, I, 24.0f, GND+0.01f, 0.0f, 0,0,0,
                    30.0f, 0.03f, 34.0f, texConcrete, concrete, 2, SH_CONC, glm::vec2(7.5f, 8.5f));
    // Small pad extending to cover the control tower area (Z=-22, outside main pad)
    drawCubeTextured(shader, I, 12.25f, GND+0.01f, -21.0f, 0,0,0,
                    5.5f, 0.03f, 12.0f, texConcrete, concrete, 2, SH_CONC, glm::vec2(2.75f, 3.0f));
    // Apron guide lines Ã¢â‚¬â€ Y just above concrete top (GND+0.025)
    drawCubeColored(shader, I, 14.0f, GND+0.038f, 0, 0,0,0,
                    0.12f, 0.01f, 30.0f, yellow, 1.0f, SH_MRK, SP_MRK);
    for (int i : {-1,1})
        drawCubeColored(shader, I, 14.0f, GND+0.038f, i*9.0f, 0,0,0,
                        0.12f, 0.01f, 6.0f, yellow, 1.0f, SH_MRK, SP_MRK);
    for (int b : {-1,1})
        drawCubeColored(shader, I, rW/2+0.4f, ry+0.03f, b*0.4f, 0,0,0,
                        0.15f, 0.01f, 5.1f, yellow, 1.0f, SH_MRK, SP_MRK);
}

// Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ Terminal building Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
//
//  Interior reference (for later interior design):
//    Lobby   (ground floor): xÃ¢Ë†Ë†[17.76, 26.24],  yÃ¢Ë†Ë†[GND,   GND+1.22], zÃ¢Ë†Ë†[Ã¢Ë†â€™15,+15]
//    Depart  (floor 1)     : xÃ¢Ë†Ë†[17.76, 26.24],  yÃ¢Ë†Ë†[GND+2.02,GND+2.84]
//    Mezzanine (floor 2)   : xÃ¢Ë†Ë†[17.76, 26.24],  yÃ¢Ë†Ë†[GND+3.60,GND+4.42]
// Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
void drawTerminalBuilding(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    // Ã¢â€â‚¬Ã¢â€â‚¬ Colours Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    glm::vec3 cwall  = {0.88f, 0.85f, 0.82f};
    glm::vec3 gframe = {0.13f, 0.13f, 0.16f};
    // Same RGB as control-tower glass. Facade panes must use high alpha — low alpha + bright interior
    // lets (1-alpha)*background dominate so panes read as white; tower shaft reads blue on dark brick.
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

    // Ã¢â€â‚¬Ã¢â€â‚¬ Geometry Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    float cx  = 26.5f, cz = 0.0f;
    float bW  = 30.0f;  // width  (Z)
    float bH  =  5.0f;  // height (Y)
    float bD  = 28.0f;  // depth  (X)   Ã¢â‚¬â€ widened for realistic interior space
    float WT  =  0.26f; // wall thickness

    float fX  = cx - bD*0.5f;   // 17.50  exterior front face
    float bkX = cx + bD*0.5f;   // 26.50  exterior back  face

    // Main body: inner box, its own faces DON'T coincide with facade panels
    float bodyFX = fX  + WT;   // 17.76
    float bodyBX = bkX - WT;   // 26.24
    float bodyCX = (bodyFX + bodyBX) * 0.5f;  // 22.00
    float bodyDX = bodyBX - bodyFX;            //  8.48

    // Ã¢â€â‚¬Ã¢â€â‚¬ Y boundaries (absolute world Y) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Layout: sillÃ¢â‚¬â€œwindowÃ¢â‚¬â€œhead, repeated for 3 floors, plus base and topband
    //
    //  yBot                           Ã¢â€â‚¬ bottom of wall (GND = Ã¢Ë†â€™0.5)
    //  yS0 = yBot + 0.40              Ã¢â€â‚¬ sill of ground-floor windows
    //  yH0 = yS0  + WIN_H             Ã¢â€â‚¬ head of GF windows  (also top of door opening)
    //  yS1 = yH0  + 0.80              Ã¢â€â‚¬ sill of floor-1 windows
    //  yH1 = yS1  + WIN_H
    //  yS2 = yH1  + 0.76
    //  yH2 = yS2  + WIN_H
    //  yTop= yH2  + 0.58              Ã¢â€â‚¬ roofline (total = 5.00)

    const float WIN_H = 0.82f;
    const float WIN_W = 1.40f;  // window width (Z)

    float yBot = GND;                 // Ã¢Ë†â€™0.50
    float yS0  = GND + 0.40f;        // Ã¢Ë†â€™0.10
    float yH0  = yS0  + WIN_H;       //  0.72
    float yS1  = yH0  + 0.80f;       //  1.52
    float yH1  = yS1  + WIN_H;       //  2.34
    float yS2  = yH1  + 0.76f;       //  3.10
    float yH2  = yS2  + WIN_H;       //  3.92
    float yTop = GND  + bH;          //  4.50

    // Row centres (for glass pane Y position)
    float rowY[3] = {(yS0+yH0)*0.5f, (yS1+yH1)*0.5f, (yS2+yH2)*0.5f};

    // Door openings (GF windows at z=Ã¢Ë†â€™1.0 and z=+1.0 are doors reaching the floor)
    float yDoor = yBot + 0.20f;  // door threshold (above floor plate by step height)

    // Ã¢â€â‚¬Ã¢â€â‚¬ Z window columns Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // 12 columns, each at winZ[c] Ã‚Â±WIN_W/2 = Ã‚Â±0.70
    const int NW = 12;
    float winZ[NW] = {-13.5f,-11.0f,-8.5f,-6.0f,-3.5f,-1.0f,
                        1.0f,  3.5f, 6.0f, 8.5f,11.0f,13.5f};
    // Door column indices (GF only)
    bool isDoor[NW] = {false,false,false,false,false,true,
                        true, false,false,false,false,false};

    // Pier segments (Z wall solid sections between / around window openings)
    // 13 segments for 12 windows (also covers the building edges at z=Ã‚Â±15)
    struct Pier { float zL, zR; };
    Pier piers[13] = {
        {-15.0f,-14.2f},{-12.8f,-11.7f},{-10.3f, -9.2f},
        { -7.8f, -6.7f},{ -5.3f, -4.2f},{ -2.8f, -1.7f},
        { -0.3f, +0.3f},{ +1.7f, +2.8f},{ +4.2f, +5.3f},
        { +6.7f, +7.8f},{ +9.2f,+10.3f},{+11.7f,+12.8f},
        {+14.2f,+15.0f}
    };
    const int NP = 13;

    // Ã¢â€â‚¬Ã¢â€â‚¬ Facade helper lambdas Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬

    // Draw a horizontal wall strip spanning the full facade width
    // (no window openings Ã¢â‚¬â€ used for base, spandrels, top-band)
    // faceX   : exterior face X (panels protrude inward by WT)
    // inward  : +1 if face faces +X (front), Ã¢Ë†â€™1 if faces -X (back)
    // stripY  : Y centre, stripH : strip height
    // stripW    : pass 0 (or omit) to use bW; pass ibZ for inner walls.
    // tsYScale  : explicit V tiling; 0 (or omit) uses the default formula.
    //             Pass (stripH/2) for texWall2 surfaces to match partition-wall density.
    auto hStrip = [&](float faceX, float inward, float stripY, float stripH,
                      unsigned int texID, float stripW = 0.0f, float tsYScale = 0.0f) {
        float cx_ = faceX + inward * WT * 0.5f;
        float w   = (stripW > 0.0f) ? stripW : bW;
        float tsV = (tsYScale > 0.0f) ? tsYScale : fmaxf(1.5f, stripH * 2.0f);
        drawCubeTextured(shader, I, cx_, stripY, cz, 0,0,0,
                        WT, stripH, w, texID, cwall, 2, SH_WALL, glm::vec2(w/2.0f, tsV));
    };

    // Draw a horizontal window-row strip  using piers (solid wall between openings)
    // rowY0, rowY1 : absolute Y bottom/top of the row
    auto hRowPiers = [&](float faceX, float inward,
                         float rowY0, float rowY1,
                         int row, unsigned int texID) {
        float h   = rowY1 - rowY0;
        float cY  = (rowY0 + rowY1) * 0.5f;
        float cx_ = faceX + inward * WT * 0.5f;
        for (int p = 0; p < NP; p++) {
            float pW = piers[p].zR - piers[p].zL;
            float pZ = (piers[p].zL + piers[p].zR) * 0.5f;
            // Same (W/2, H/2) density as interior partition walls
            drawCubeTextured(shader, I, cx_, cY, cz+pZ, 0,0,0,
                            WT, h, pW, texID, cwall, 2, SH_WALL, glm::vec2(pW/2.0f, h/2.0f));
        }
    };

    // Draw a glass pane in a window opening
    // faceX, inward : same as above
    // wY, wZ : window centre (world Y, local Z)
    // wH, wW : opening height/width
    // alpha  : glass transparency
    auto glassPane = [&](float faceX, float inward,
                         float wY, float wZ,
                         float wH, float wW, float alpha = 0.82f) {
        // Glass sits centred in the wall thickness, so its faces are
        // recessed from the exterior by ~WT/4, nothing at the exterior plane
        float cx_ = faceX + inward * WT * 0.5f;
        // Transparent glass must NOT write to depth buffer Ã¢â‚¬â€ otherwise objects
        // behind it (interior furniture, planes) fail the depth test and vanish.
        glDepthMask(GL_FALSE);
        drawCubeColored(shader, I, cx_, wY, cz+wZ, 0,0,0,
                        WT * 0.70f, wH, wW, glass, alpha, SH_GLASS, SP_GLASS);
        glDepthMask(GL_TRUE);
        // Reveals only Ã¢â‚¬â€ no sill geometry (sills z-fight with the spandrel face).
        float rt = 0.04f;
        float rx = faceX + inward * 0.07f;   // 7 cm inside wall, clear of pier face
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);          // stronger offset Ã¢â€ â€™ less flicker on reveals
        // Top reveal
        drawCubeColored(shader, I, rx, wY+wH*0.5f+rt*0.5f, cz+wZ, 0,0,0,
                        0.06f, rt, wW+rt, gframe, 1.0f, SH_FRAME, SP_FRAME);
        // Bottom reveal
        drawCubeColored(shader, I, rx, wY-wH*0.5f-rt*0.5f, cz+wZ, 0,0,0,
                        0.06f, rt, wW+rt, gframe, 1.0f, SH_FRAME, SP_FRAME);
        // Left reveal
        drawCubeColored(shader, I, rx, wY, cz+wZ-wW*0.5f-rt*0.5f, 0,0,0,
                        0.06f, wH, rt, gframe, 1.0f, SH_FRAME, SP_FRAME);
        // Right reveal
        drawCubeColored(shader, I, rx, wY, cz+wZ+wW*0.5f+rt*0.5f, 0,0,0,
                        0.06f, wH, rt, gframe, 1.0f, SH_FRAME, SP_FRAME);
        glDisable(GL_POLYGON_OFFSET_FILL);
    };

    // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    //  BUILD THE BUILDING
    // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬

    // Ã¢â€â‚¬Ã¢â€â‚¬ Foundation slab Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Trimmed to building footprint (bD Ãƒâ€” bW) Ã¢â‚¬â€ the 1 m over-run each side
    // was creating a visible raised grey platform outside the walls.
    drawCubeTextured(shader, I, cx, GND+0.12f, cz, 0,0,0,
                    bD, 0.24f, bW, texConcrete, conc, 2, SH_CONC, glm::vec2(bD/4.0f, bW/4.0f));

    // (Entrance steps are at landside bkX face, see below)

    // Ã¢â€â‚¬Ã¢â€â‚¬ Inner body (wall segments with door openings) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Built as separate wall panels instead of one solid box so that
    // front doors, back doors, and interior doors have real openings.
    {
        float ibZ = bW - 2.0f*WT - 0.02f;
        float ibY = bH;
        float ibCY = GND + ibY * 0.5f;
        // Ceiling slab (visible from inside)
        drawCubeTextured(shader, I, bodyCX, GND+bH-0.10f, cz, 0,0,0,
                        bodyDX - 0.02f, 0.18f, ibZ, texCeil, cwall, 2, SH_WALL, glm::vec2((bodyDX-0.02f)/2.0f, ibZ/2.0f));
        // Floor slab Ã¢â‚¬â€ placed on top of the foundation (foundation top = GND+0.24)
        // so that floor_tiles.jpg is actually visible from inside.
        drawCubeTextured(shader, I, bodyCX, GND+0.27f, cz, 0,0,0,
                        bodyDX - 0.02f, 0.08f, ibZ, texFloor, glm::vec3(1.0f), 2, SH_WALL,
                        glm::vec2(bodyDX/2.0f, ibZ/2.0f));
        // Ã‚Â±Z side walls intentionally removed:
        // the exterior side facade glass is only ~0.15 m further out, so a solid
        // inner slab there would immediately block every side window.

        // Ã¢â€â‚¬Ã¢â€â‚¬ Front inner wall (airside gate wall, x = bodyFX) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        // Uses the same pier+opening layout as the exterior front facade so that
        // every exterior window aligns with an opening in this inner wall, giving
        // a clear sightline into the building interior.
        {
            float cx_ = bodyFX + WT * 0.5f;
            // Airside inner GF: single door @ z=0 (1.8 m) replaces twin bays @ z=±1 — same as landside inner.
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
            // Spandrel and top-band solid strips Ã¢â‚¬â€ W/2,H/2 density for texWall2
            hStrip(bodyFX, +1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, ibZ, (yS1-yH0)/2.0f);
            hStrip(bodyFX, +1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, ibZ, (yS2-yH1)/2.0f);
            hStrip(bodyFX, +1.0f, (yH2+yTop)*0.5f, yTop-yH2, texWall2, ibZ, (yTop-yH2)/2.0f);
            // Base strip with front door openings at z = Ã‚Â±1.0 (each 1.8 m wide)
            {
                float h  = yS0 - yBot;
                float cY = (yBot + yS0) * 0.5f;
                float w  = ibZ * 0.5f - 1.9f;  // width of each base panel beside doors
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

        // Ã¢â€â‚¬Ã¢â€â‚¬ Back inner wall (landside x = bodyBX) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        // Same windowed-pier treatment so back-facade windows are not bricked over.
        {
            float cx_ = bodyBX - WT * 0.5f;
            // Landside inner GF row: single door at z=0 replaced twin windows at z=±1. Skip the
            // narrow centre pier between those bays and infill the Z strips outside the door
            // (±0.9 m) so frame sides do not show open holes (upper floors unchanged).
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
            // Base strip with back door openings at z = Ã¢Ë†â€™7, 0, +7 (each 1.8 m wide)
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

    // Ã¢â€â‚¬Ã¢â€â‚¬ FRONT FACADE (facing runway, exterior face at x=fX) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // inward = +1 (panels protrude toward +X interior)

    // Horizontal solid strips
    // Base strip: split at door openings
    {
        float h = yS0 - yBot, cY = (yBot+yS0)*0.5f;
        float cx_ = fX + WT*0.5f;
        // V fixed to 1.5 so the brick pattern is fully visible on this short strip
        // Left section (z: Ã¢Ë†â€™15 Ã¢â€ â€™ Ã¢Ë†â€™1.7)
        // Single door at z=0 (width=1.8) -- left and right sections only, no centre post
        float w0 = (-0.9f) - (-15.0f);
        drawCubeTextured(shader, I, cx_, cY, cz + (-15.0f + (-0.9f))*0.5f, 0,0,0,
                        WT, h, w0, texWall2, cwall, 2, SH_WALL, glm::vec2(w0/2.0f, h/2.0f));
        // right section (z:Ã¢Ë†â€™0.3 Ã¢â€ â€™ +0.3)
        // Right section (z: +0.9Ã¢â€ â€™ +15.0)
        float w1 = (15.0f) - (0.9f);
        drawCubeTextured(shader, I, cx_, cY, cz + (0.9f + 15.0f)*0.5f, 0,0,0,
                        WT, h, w1, texWall2, cwall, 2, SH_WALL, glm::vec2(w1/2.0f, h/2.0f));
    }
    // Spandrel A  (between GF head and FL1 sill)
    hStrip(fX, +1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, 0.0f, (yS1-yH0)/2.0f);
    // Spandrel B  (between FL1 head and FL2 sill)
    hStrip(fX, +1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, 0.0f, (yS2-yH1)/2.0f);
    // Top accent band  (FL2 head Ã¢â€ â€™ roofline)
    {   // Use accent colour for the top band
        float h=yTop-yH2, cY=(yH2+yTop)*0.5f;
        float cx_=fX+WT*0.5f;
        drawCubeTextured(shader, I, cx_, cY, cz, 0,0,0,
                        WT, h, bW, texWall, accent, 2, SH_WALL, glm::vec2(bW/2.0f, h/2.0f));
    }

    // Windowed rows: piers Ã¢â‚¬â€ all floors white brick
    // GF airside: skip centre pier in door zone + side infill (matches bkX / bodyFX treatment).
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
            const float doorHalf = 0.90f;
            const float winHalf  = WIN_W * 0.5f;
            float lLo = -1.0f - winHalf;
            float lHi = -doorHalf;
            float rLo = doorHalf;
            float rHi = 1.0f + winHalf;
            float lW = lHi - lLo;
            float rW = rHi - rLo;
            if (lW > 0.02f)
                drawCubeTextured(shader, I, fx_cx, cY, cz + (lLo + lHi) * 0.5f, 0, 0, 0,
                                 WT, rowH, lW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(lW / 2.0f, rowH / 2.0f));
            if (rW > 0.02f)
                drawCubeTextured(shader, I, fx_cx, cY, cz + (rLo + rHi) * 0.5f, 0, 0, 0,
                                 WT, rowH, rW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(rW / 2.0f, rowH / 2.0f));
        }
    }
    hRowPiers(fX, +1.0f, yS1, yH1, 1, texWall2);
    hRowPiers(fX, +1.0f, yS2, yH2, 2, texWall2);

    //Ã¢â€â‚¬Ã¢â€â‚¬ Structural column fins Ã¢â‚¬â€ all four sides, marble (floor.jpg) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // colW = 0.60 m (parallel to wall face, visible width)
    // colD = 0.35 m (protrusion outward)
    // texScale = (colW, colH): preserves the outward-face aspect ratio Ã¢â€ â€™ square marble
    //   tiles, no shear, consistent appearance on every side.
    {
        const float colW = 0.60f, colD = 0.35f;
        const float colH = bH + 0.30f;
        const glm::vec3 colC  = glm::vec3(0.90f, 0.88f, 0.85f);
        const glm::vec2 colTS = glm::vec2(colW, colH);

        // Ã¢â€â‚¬Ã¢â€â‚¬ Front / back: 4 columns Ã¢â‚¬â€ outer pair on each side, middle 3 removed
        //    to keep the central entrance zone open.
        const int NFC = 4;
        float colZ[NFC] = {-15.0f,-10.0f,10.0f,15.0f};

        // Ã¢â€â‚¬Ã¢â€â‚¬ Side facades: 7 positions chosen as midpoints between consecutive
        //    side-window centres.  The side facade has 10 windows (NWS=10) so there
        //    are 9 inter-window midpoints; we take every other one (indices 0,2,4,6,8)
        //    plus the two building corners (fX, bkX) which lie outside all windows.
        //    This guarantees no column ever overlaps a window opening.
        const int NSC = 7;
        float sideStep_ = (bD - WT*2.0f - 2.0f) / (10.0f - 1.0f);  // same as side-window loop
        float sideX0_   = bodyFX + 1.0f;
        float colXS[NSC] = {
            fX,
            sideX0_ + 0.5f * sideStep_,   // between W0 and W1
            sideX0_ + 2.5f * sideStep_,   // between W2 and W3
            sideX0_ + 4.5f * sideStep_,   // between W4 and W5
            sideX0_ + 6.5f * sideStep_,   // between W6 and W7
            sideX0_ + 8.5f * sideStep_,   // between W8 and W9
            bkX
        };

        // Front facade (protrudes outward in Ã¢Ë†â€™X)
        for (int c = 0; c < NFC; c++)
            drawCubeTextured(shader, I, fX - colD*0.5f, GND+colH*0.5f, cz+colZ[c], 0,0,0,
                            colD, colH, colW, texMarble, colC, 2, SH_STEEL, colTS);

        // Back facade (protrudes outward in +X)
        for (int c = 0; c < NFC; c++)
            drawCubeTextured(shader, I, bkX + colD*0.5f, GND+colH*0.5f, cz+colZ[c], 0,0,0,
                            colD, colH, colW, texMarble, colC, 2, SH_STEEL, colTS);

        // Left side (Z = Ã¢Ë†â€™bW/2, protrudes in Ã¢Ë†â€™Z)
        for (int c = 0; c < NSC; c++)
            drawCubeTextured(shader, I, colXS[c], GND+colH*0.5f, cz-bW*0.5f-colD*0.5f, 0,0,0,
                            colW, colH, colD, texMarble, colC, 2, SH_STEEL, colTS);

        // Right side (Z = +bW/2, protrudes in +Z)
        for (int c = 0; c < NSC; c++)
            drawCubeTextured(shader, I, colXS[c], GND+colH*0.5f, cz+bW*0.5f+colD*0.5f, 0,0,0,
                            colW, colH, colD, texMarble, colC, 2, SH_STEEL, colTS);
    }

    // Front-facade glass Ã¢â‚¬â€ deferred to glass pass at end of function

    // Ã¢â€â‚¬Ã¢â€â‚¬ BACK FACADE (exterior face at x=bkX, inward = Ã¢Ë†â€™1) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // 3 passenger exit doors at z = -7, 0, +7 on ground floor
    {
        float bk_cx = bkX - WT * 0.5f;
        float bkDoorW = 1.80f;
        float bkDoorZ[3] = {-7.0f, 0.0f, 7.0f};

        // GF base strip: split around single middle door at z=0 only
        float baseH2 = yS0 - yBot, baseCY2 = (yBot + yS0) * 0.5f;
        float segL[2] = {-15.0f, 0.0f + bkDoorW*0.5f + 0.10f};
        float segR[2] = {0.0f - bkDoorW*0.5f - 0.10f, 15.0f};
        for (int s = 0; s < 2; s++) {
            float zw = segR[s] - segL[s];
            if (zw > 0.05f)
                drawCubeTextured(shader, I, bk_cx, baseCY2, cz + (segL[s]+segR[s])*0.5f, 0,0,0,
                                WT, baseH2, zw, texWall2, cwall, 2, SH_WALL, glm::vec2(zw/2.0f, baseH2/2.0f));
        }
    }
    // Spandrels + top band (upper floors remain solid) Ã¢â‚¬â€ marble accent bands
    hStrip(bkX, -1.0f, (yH0+yS1)*0.5f, yS1-yH0, texWall2, 0.0f, (yS1-yH0)/2.0f);
    hStrip(bkX, -1.0f, (yH1+yS2)*0.5f, yS2-yH1, texWall2, 0.0f, (yS2-yH1)/2.0f);
    {   float h=yTop-yH2, cY=(yH2+yTop)*0.5f;
        float cx_=bkX-WT*0.5f;
        drawCubeTextured(shader, I, cx_, cY, cz, 0,0,0,
                        WT, h, bW, texWall, accent, 2, SH_WALL, glm::vec2(bW/2.0f, h/2.0f));
    }
    // GF window-row piers (with door openings)
    {
        float rowH = yH0 - yS0;
        float cY   = (yS0 + yH0) * 0.5f;
        float bk_cx = bkX - WT * 0.5f;
        float bkDoorW = 1.80f;
        float bkDoorZ[1] = {0.0f};
        // Piers: same as generic but skip door positions (only middle door at z=0)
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
        // Match inner landside infill: solid stone beside door in former twin window bays (GF only).
        {
            const float doorHalf = 0.90f;
            const float winHalf  = WIN_W * 0.5f;
            float lLo = -1.0f - winHalf;
            float lHi = -doorHalf;
            float rLo = doorHalf;
            float rHi = 1.0f + winHalf;
            float lW = lHi - lLo;
            float rW = rHi - rLo;
            if (lW > 0.02f)
                drawCubeTextured(shader, I, bk_cx, cY, cz + (lLo + lHi) * 0.5f, 0, 0, 0,
                                 WT, rowH, lW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(lW / 2.0f, rowH / 2.0f));
            if (rW > 0.02f)
                drawCubeTextured(shader, I, bk_cx, cY, cz + (rLo + rHi) * 0.5f, 0, 0, 0,
                                 WT, rowH, rW, texWall2, cwall, 2, SH_WALL,
                                 glm::vec2(rW / 2.0f, rowH / 2.0f));
        }
    }
    // Upper floor piers + windows as before Ã¢â‚¬â€ white brick
    hRowPiers(bkX, -1.0f, yS1, yH1, 1, texWall2);
    hRowPiers(bkX, -1.0f, yS2, yH2, 2, texWall2);
    // Back-facade glass Ã¢â‚¬â€ deferred to glass pass at end of function
    // (Back door frames + canopy are now part of the landside entrance section above)

    // Ã¢â€â‚¬Ã¢â€â‚¬ SIDE FACADES  Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Build each side as panels with a few window openings.
    // Side panels are perpendicular (face Ã‚Â±Z) so faceX Ã¢â€ â€™ faceZ, inward Ã¢â€ â€™ Ã‚Â±Z direction.
    // We use a dedicated inline build rather than the lambda (different axis).
    for (int s : {-1, 1}) {
        float faceZ  = cz + s*(bW*0.5f);   // exterior Z face = Ã‚Â±15.0
        float inZ    = -(float)s;           // inward in Z direction
        float panCZ  = faceZ + inZ*(WT*0.5f);
        // Solid strips on side faces (vertical strips at each X level)
        // Horizontal strips
        // i==3 (top band) is drawn as accent stripe below Ã¢â‚¬â€ skip here to avoid duplicate.
        // scaleX reduced by 0.02 so end-faces sit at x=17.77/26.23, giving a 0.01 gap
        // from the front/back facade panel inner-faces at x=17.76/26.24.
        float sideH[4] = {yS0-yBot, yS1-yH0, yS2-yH1, yTop-yH2};
        float sideCY[4]= {(yBot+yS0)*0.5f,(yH0+yS1)*0.5f,(yH1+yS2)*0.5f,(yH2+yTop)*0.5f};
        // Horizontal side strips: base=white brick, spandrelA=marble, spandrelB=white brick
        unsigned int sideTex[3] = {texWall2, texWall2, texWall2};
        for (int i=0; i<3; i++) {
            float sw_ = bD-WT*2.0f-0.02f;
            // All strips now texWall2 Ã¢â‚¬â€ use W/2,H/2 density throughout
            float tsV = sideH[i]/2.0f;
            drawCubeTextured(shader, I, cx, sideCY[i], panCZ, 0,0,0,
                            sw_, sideH[i], WT, sideTex[i], cwall, 2, SH_WALL, glm::vec2(sw_/2.0f, tsV));
        }
        // Windowed rows: 4 windows per side per floor
        for (int r=0; r<3; r++) {
            float h = WIN_H, cY = rowY[r];
            int NWS = 10;
            float sideSpan = bD - WT*2.0f - 2.0f;
            float sideStep = sideSpan / (float)(NWS - 1);
            float sideX0   = bodyFX + 1.0f;
            // Piers at edges and between windows
            unsigned int pierTex = texWall2;
            for (int p = 0; p <= NWS; p++) {
                float px = (p == 0) ? bodyFX+0.01f : (p == NWS) ? bodyBX-0.01f
                           : sideX0 + ((float)p - 0.5f)*sideStep;
                float pw = (p==0||p==NWS) ? 0.80f : 0.60f;
                drawCubeTextured(shader, I, px, cY, panCZ, 0,0,0,
                                pw, h, WT, pierTex, cwall, 2, SH_WALL, glm::vec2(pw/2.0f, h/2.0f));
            }
            // Side-facade glass Ã¢â‚¬â€ deferred to glass pass at end of function
        }
        // Side accent stripe (top band)
        float sa_w = bD-WT*2.0f-0.02f;
        drawCubeTextured(shader, I, cx, (yH2+yTop)*0.5f, panCZ, 0,0,0,
                        sa_w, yTop-yH2, WT, texWall, accent, 2, SH_WALL, glm::vec2(sa_w/2.0f, (yTop-yH2)/2.0f));
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Entrance canopy (porte-cochÃƒÂ¨re) at LANDSIDE (bkX face) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    float canoX  = bkX + 2.8f;   // canopy extends outward from landside
    float canoY  = yH0 + 1.50f;  // raised: well above door opening
    float canoWz = 12.0f, canoDx = 5.6f;
    drawCubeTextured(shader, I, canoX, canoY+0.10f, cz, 0,0,0,
                     canoDx, 0.18f, canoWz, texConcrete, accent, 2, SH_CONC,
                     glm::vec2(canoDx * 0.5f, canoWz * 0.5f));
    drawCubeColored(shader, I, canoX, canoY-0.04f, cz, 0,0,0,
                    canoDx, 0.05f, canoWz+0.1f, steel, 1.0f, SH_STEEL, SP_STEEL);
    // Cylindrical canopy columns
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
    // Signage panel on canopy face (landside)
    float signFaceX = canoX + canoDx*0.5f - 0.05f;
    drawCubeColored(shader, I, signFaceX, canoY+0.10f, cz, 0,0,0,
                    0.10f, 0.35f, 9.0f, signBg, 1.0f, SH_WALL, SP_WALL);
    for (int t=-3; t<=3; t++)
        drawCubeColored(shader, I, signFaceX+0.07f, canoY+0.10f, cz+t*1.2f, 0,0,0,
                        0.04f, 0.12f, 0.70f, signFg, 1.0f, 4.0f, 0.05f);

    // Ã¢â€â‚¬Ã¢â€â‚¬ Entrance door frames + steps at LANDSIDE (bkX face) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // 3 main entrance doors at z = -7, 0, +7 (matching facade openings)
    {
        glm::vec3 frm = {0.22f, 0.23f, 0.26f};
        // Single middle door at z=0 only; frame protrudes outside wall face
        float dX      = bkX + 0.03f;  // protrude frame slightly beyond wall exterior
        float bkDoorW = 1.80f;
        float dBot2   = yDoor, dTop2 = yH0;
        float dH2     = dTop2 - dBot2;
        float doorCY2 = GND + dH2 * 0.5f + 0.06f;
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);
        // Left jamb
        drawCubeColored(shader, I, dX, doorCY2, cz - (bkDoorW*0.5f + 0.05f), 0,0,0,
                        WT+0.06f, dH2+0.12f, 0.09f, frm, 1.0f, 16.0f, 0.35f);
        // Right jamb
        drawCubeColored(shader, I, dX, doorCY2, cz + (bkDoorW*0.5f + 0.05f), 0,0,0,
                        WT+0.06f, dH2+0.12f, 0.09f, frm, 1.0f, 16.0f, 0.35f);
        // Header
        drawCubeColored(shader, I, dX, dTop2 + 0.05f, cz, 0,0,0,
                        WT+0.06f, 0.09f, bkDoorW+0.22f, frm, 1.0f, 16.0f, 0.35f);
        // Floor threshold (connects frame to ground)
        drawCubeColored(shader, I, dX, GND + 0.015f, cz, 0,0,0,
                        WT+0.06f, 0.04f, bkDoorW+0.22f, frm, 1.0f, 16.0f, 0.35f);
        glDisable(GL_POLYGON_OFFSET_FILL);
        // Glass leaves (sliding door effect)
        float lW2 = bkDoorW * 0.5f - 0.08f;
        glDepthMask(GL_FALSE);
        for (int lf : {-1,1}) {
            float lfZ = cz + lf * (lW2 * 0.5f + 0.05f);
            drawCubeColored(shader, I, dX, dBot2 + dH2*0.5f, lfZ, 0,0,0,
                            0.05f, dH2-0.07f, lW2, glass, 0.68f, SH_GLASS, SP_GLASS);
        }
        glDepthMask(GL_TRUE);
        // Step pad under middle door
        drawCubeColored(shader, I, bkX+0.65f, GND+0.07f, cz, 0,0,0,
                        1.30f, 0.12f, bkDoorW+0.40f, col_c, 1.0f, SH_CONC, SP_CONC);
        // Entrance steps (3 concrete steps at landside)
        for (int s=1; s<=3; s++)
            drawCubeTextured(shader, I, bkX+0.10f+s*0.40f, GND+s*0.07f-0.035f, cz, 0,0,0,
                             0.40f, 0.07f, 10.0f, texConcrete, conc, 2, SH_CONC,
                             glm::vec2(5.0f, 1.0f));
        // Yellow safety bollards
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

    // Ã¢â€â‚¬Ã¢â€â‚¬ FRONT GATE DECORATION (landside approach to entrance) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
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

        float gateX = fX - 3.5f;  // area in front of entrance

        // Ã¢â€â‚¬Ã¢â€â‚¬ Welcome arch / gateway (landside, facing +X away from building) Ã¢â€â‚¬
        float archX = bkX + 8.0f;
        float archH = 3.80f;
        float archSpan = 10.0f;
        // Two pillars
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
        // Arch beam
        drawCubeTextured(shader, I, archX, GND+archH+0.35f, cz, 0,0,0,
                        0.60f, 0.30f, archSpan+0.60f, texWall, archC, 2, SH_STEEL, glm::vec2(0.30f, (archSpan+0.6f)/2.0f));
        // Welcome sign (facing +X, outward from building)
        drawCubeColored(shader, I, archX+0.32f, GND+archH+0.35f, cz, 0,0,0,
                        0.08f, 0.18f, 6.0f, signBg, 1.0f, SH_WALL, SP_WALL);
        shader.setVec3("material.emissive", goldC * 0.60f);
        for (int t = -4; t <= 4; t++)
            drawCubeColored(shader, I, archX+0.37f, GND+archH+0.35f, cz+t*0.60f, 0,0,0,
                            0.04f, 0.10f, 0.40f, goldC, 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));
        // Globe lights on pillars
        for (int s : {-1, 1}) {
            float pz = cz + s * archSpan * 0.5f;
            drawHalfSphere(shader, I, archX, GND+archH+0.50f, pz, 0,0,0,
                           0.18f, 0.18f, 0.18f, glm::vec3(0.95f,0.92f,0.80f));
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Flagpoles (3 on each side of entrance) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        for (int s : {-1, 1}) {
            for (int f = 0; f < 3; f++) {
                float fpZ = cz + s * (6.0f + f * 2.5f);
                float fpX = bkX + 5.5f;
                setCylFG(flagPole, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, fpX, GND+2.0f, fpZ, 0,0,0, 0.05f, 4.0f, 0.05f);
                drawCubeTextured(shader, I, fpX, GND+0.08f, fpZ, 0,0,0,
                                 0.20f, 0.16f, 0.20f, texConcrete, conc, 2, SH_CONC,
                                 glm::vec2(0.1f, 0.1f));
                glm::vec3 fc = (f % 2 == 0) ? flagRed : flagBlu;
                drawCubeColored(shader, I, fpX-0.02f, GND+3.60f, fpZ+0.35f, 0,0,0,
                                0.03f, 0.52f, 0.65f, fc, 1.0f, 4.0f, 0.05f);
                drawHalfSphere(shader, I, fpX, GND+4.02f, fpZ, 0,0,0,
                               0.06f, 0.06f, 0.06f, goldC);
            }
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Hedgerow borders along the approach Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        for (int s : {-1, 1}) {
            float hedgeZ = cz + s * 4.5f;
            drawCubeColored(shader, I, bkX+6.0f, GND+0.35f, hedgeZ, 0,0,0,
                            5.0f, 0.60f, 0.60f, hedgeGn, 1.0f, 4.0f, 0.04f);
            drawCubeTextured(shader, I, bkX+6.0f, GND+0.06f, hedgeZ, 0,0,0,
                             5.2f, 0.10f, 0.70f, texConcrete, planterC, 2, SH_CONC,
                             glm::vec2(2.6f, 0.35f));
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Decorative planters with flowers Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        float planterXs[3] = {bkX+2.5f, bkX+4.5f, bkX+6.5f};
        for (int s : {-1, 1}) {
            for (int p = 0; p < 3; p++) {
                float pX2 = planterXs[p];
                float pZ2 = cz + s * 3.2f;
                drawCubeTextured(shader, I, pX2, GND+0.22f, pZ2, 0,0,0,
                                 0.60f, 0.40f, 0.60f, texConcrete, planterC, 2, SH_CONC,
                                 glm::vec2(0.3f, 0.2f));
                drawCubeColored(shader, I, pX2, GND+0.40f, pZ2, 0,0,0,
                                0.50f, 0.04f, 0.50f, glm::vec3(0.30f,0.22f,0.14f), 1.0f, 2.0f, 0.02f);
                glm::vec3 flC = (p % 2 == 0) ? flowerR : flowerY;
                drawHalfSphere(shader, I, pX2, GND+0.48f, pZ2, 0,0,0,
                               0.28f, 0.22f, 0.28f, flC);
            }
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Ornamental trees flanking the entrance Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        for (int s : {-1, 1}) {
            float treeZ = cz + s * 8.5f;
            float treeX = bkX + 4.0f;
            setCylFG(trunkBrn, 4.0f, 0.06f);
            drawCylinder(shader, I, treeX, GND+1.20f, treeZ, 0,0,0, 0.16f, 2.40f, 0.16f);
            drawHalfSphere(shader, I, treeX, GND+2.40f, treeZ, 0,0,0,
                           1.10f, 0.90f, 1.10f, foliage);
            drawHalfSphere(shader, I, treeX+0.20f, GND+2.70f, treeZ+0.15f, 0,0,0,
                           0.70f, 0.60f, 0.70f, foliage * 1.1f);
            drawCubeColored(shader, I, treeX, GND+0.06f, treeZ, 0,0,0,
                            1.00f, 0.10f, 1.00f, planterC, 1.0f, SH_CONC, SP_CONC);
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Drop-off lane (road in front of entrance) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        float roadY = GND + 0.01f;
        // Concrete forecourt pad: building exit (bkX) to road start — covers the gap so zebra sits on paved surface
        float forecourtCX = bkX + 3.5f;   // centre of 7-unit-wide forecourt (bkX to bkX+7)
        drawCubeTextured(shader, I, forecourtCX, GND+0.008f, cz, 0,0,0,
                         7.0f, 0.02f, 20.0f, texConcrete, conc, 2, SH_CONC,
                         glm::vec2(3.5f, 10.0f));
        // Drop-off road lane (bkX+7 to bkX+13)
        drawCubeTextured(shader, I, bkX+10.0f, roadY, cz, 0,0,0,
                         6.0f, 0.02f, 20.0f, texRunway, roadGrey, 2, SH_CONC,
                         glm::vec2(3.0f, 10.0f));
        for (int s : {-1, 1})
            drawCubeColored(shader, I, bkX+10.0f, GND+0.08f, cz+s*10.2f, 0,0,0,
                            6.0f, 0.14f, 0.25f, curbC, 1.0f, SH_CONC, SP_CONC);
        // Road centre dashes
        for (int d = -4; d <= 4; d++)
            drawCubeColored(shader, I, bkX+10.0f, roadY+0.02f, cz+d*2.2f, 0,0,0,
                            0.10f, 0.01f, 1.00f, glm::vec3(1.0f), 1.0f, 4.0f, 0.05f);
        // Zebra crossing — moved to bkX+8.5 so it sits fully within the road surface (bkX+7 to bkX+13)
        for (int z2 = -3; z2 <= 3; z2++)
            drawCubeColored(shader, I, bkX+8.5f, roadY+0.02f, cz+z2*0.60f, 0,0,0,
                            2.00f, 0.01f, 0.30f, glm::vec3(1.0f), 1.0f, 4.0f, 0.05f);

        // Ã¢â€â‚¬Ã¢â€â‚¬ Taxi / ride-share sign Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        float taxiX = bkX + 10.0f;
        setCylFG(flagPole, SH_STEEL, SP_STEEL);
        drawCylinder(shader, I, taxiX, GND+1.20f, cz+8.0f, 0,0,0, 0.05f, 2.40f, 0.05f);
        drawCubeColored(shader, I, taxiX, GND+2.20f, cz+8.0f, 0,0,0,
                        0.06f, 0.40f, 0.80f, glm::vec3(0.95f,0.85f,0.10f), 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.95f,0.85f,0.10f) * 0.50f);
        drawCubeColored(shader, I, taxiX+0.04f, GND+2.20f, cz+8.0f, 0,0,0,
                        0.03f, 0.25f, 0.60f, glm::vec3(0.95f,0.85f,0.10f), 1.0f, 4.0f, 0.05f);
        shader.setVec3("material.emissive", glm::vec3(0.0f));

        // Ã¢â€â‚¬Ã¢â€â‚¬ Ground lighting along approach path Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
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

        // Ã¢â€â‚¬Ã¢â€â‚¬ Parking area (landside, beyond drop-off lane) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        glm::vec3 parkGrey = glm::vec3(0.35f, 0.35f, 0.38f);
        glm::vec3 lineWht  = glm::vec3(0.90f);
        float parkX = bkX + 18.0f;  // parking lot center
        // Asphalt surface
        drawCubeTextured(shader, I, parkX, GND+0.005f, cz, 0,0,0,
                         10.0f, 0.01f, 24.0f, texRunway, parkGrey, 2, SH_CONC,
                         glm::vec2(5.0f, 12.0f));
        // Parking space line markings (two rows of 8 spaces each side)
        for (int row : {-1, 1}) {
            float rowZ = cz + row * 6.0f;
            for (int sp = -4; sp <= 4; sp++) {
                float spX = parkX - 4.0f + sp * 1.1f;
                // Perpendicular line
                drawCubeColored(shader, I, spX, GND+0.02f, rowZ, 0,0,0,
                                0.04f, 0.005f, 1.80f, lineWht, 1.0f, 4.0f, 0.05f);
            }
            // Front line of row
            drawCubeColored(shader, I, parkX, GND+0.02f, rowZ - row*0.90f, 0,0,0,
                            9.0f, 0.005f, 0.04f, lineWht, 1.0f, 4.0f, 0.05f);
        }
        // Parking lane center dashes
        for (int d = -4; d <= 4; d++)
            drawCubeColored(shader, I, parkX - 4.0f + d*1.1f, GND+0.02f, cz, 0,0,0,
                            0.04f, 0.005f, 0.60f, glm::vec3(0.95f,0.80f,0.10f), 1.0f, 4.0f, 0.05f);
        // Parked cars (simple colored blocks representing vehicles)
        glm::vec3 carColors[6] = {
            {0.85f,0.15f,0.15f}, {0.15f,0.35f,0.85f}, {0.90f,0.90f,0.90f},
            {0.20f,0.20f,0.20f}, {0.10f,0.55f,0.20f}, {0.80f,0.70f,0.20f}
        };
        for (int ci = 0; ci < 6; ci++) {
            float cX = parkX - 3.5f + ci * 1.6f;
            float cZoff = (ci % 2 == 0) ? -6.0f : 6.0f;
            // Car body
            drawCubeColored(shader, I, cX, GND+0.28f, cz+cZoff, 0,0,0,
                            0.80f, 0.50f, 1.50f, carColors[ci], 1.0f, 8.0f, 0.15f);
            // Car roof/cabin (smaller box on top)
            drawCubeColored(shader, I, cX, GND+0.58f, cz+cZoff, 0,0,0,
                            0.60f, 0.28f, 1.00f, carColors[ci]*0.85f, 1.0f, 8.0f, 0.15f);
            // Wheels (4 small dark cylinders)
            for (int ws : {-1,1}) {
                for (int wf : {-1,1}) {
                    setCylFG(glm::vec3(0.12f), 4.0f, 0.08f);
                    drawCylinder(shader, I, cX+ws*0.35f, GND+0.10f, cz+cZoff+wf*0.55f,
                                 0,0,glm::radians(90.0f), 0.10f, 0.08f, 0.10f);
                }
            }
        }
        // Parking lot lamp posts
        for (int lp = 0; lp < 3; lp++) {
            float lpX = parkX - 4.0f + lp * 4.0f;
            for (int s : {-1, 1}) {
                setCylFG(steel, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, lpX, GND+2.0f, cz+s*10.5f, 0,0,0, 0.06f, 4.0f, 0.06f);
                drawHalfSphere(shader, I, lpX, GND+4.0f, cz+s*10.5f, 0,0,0,
                               0.25f, 0.15f, 0.25f, glm::vec3(0.95f,0.92f,0.80f));
            }
        }
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Flat roof Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    drawCubeTextured(shader, I, cx, yTop+0.22f, cz, 0,0,0,
                    bD+0.6f, 0.40f, bW+0.6f, texConcrete, conc, 2, SH_CONC,
                    glm::vec2((bD+0.6f)/4.0f, (bW+0.6f)/4.0f));
    // Parapet: bottom at yTop+0.42 (above roof slab top at yTop+0.40) Ã¢â‚¬â€ no Z-fight
    // Parapet wall sections
    drawCubeTextured(shader, I, fX -0.16f, yTop+0.67f, cz, 0,0,0, 0.32f,0.50f,bW+0.7f,texWall,cwall,2,SH_WALL,glm::vec2((bW+0.7f)/2.0f, 0.25f));
    drawCubeTextured(shader, I, bkX+0.16f, yTop+0.67f, cz, 0,0,0, 0.32f,0.50f,bW+0.7f,texWall,cwall,2,SH_WALL,glm::vec2((bW+0.7f)/2.0f, 0.25f));
    for (int s:{-1,1})
        drawCubeTextured(shader, I, cx, yTop+0.67f, cz+s*(bW*0.5f+0.20f), 0,0,0,
                        bD+0.70f,0.50f,0.32f,texWall,cwall,2,SH_WALL,glm::vec2((bD+0.7f)/2.0f, 0.25f));

    // Ã¢â€â‚¬Ã¢â€â‚¬ Roof mechanical Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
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

    // Ã¢â€â‚¬Ã¢â€â‚¬ Helipads (on roof, airside, symmetrical about Z=0) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Drawn as layered coloured geometry: no texture needed.
    // Roof slab top is at yTop + 0.22 + 0.20 = yTop + 0.42
    {
        float hpX = fX + 4.50f;
        // Start 3 mm above the concrete roof surface to clear z-fighting
        float hpY = yTop + 0.423f;

        glm::vec3 white  = glm::vec3(1.00f, 1.00f, 1.00f);
        glm::vec3 hpConc = glm::vec3(0.60f, 0.58f, 0.56f);  // matches roof concrete
        const float tH   = 0.005f;   // slab thickness for H bars

        for (int s : {-1, 1}) {
            float hz = cz + s * 10.0f;

            // Layer 1: white disc (r=2.4m) Ã¢â‚¬â€ forms the visible ring border
            drawDisc(shader, I, hpX, hpY,           hz, 2.4f, white);
            // Layer 2: concrete disc (r=2.0m) Ã¢â‚¬â€ fills centre, leaves 0.4m white ring
            drawDisc(shader, I, hpX, hpY + 0.003f,  hz, 2.0f, hpConc);
            // Layer 3: white H letter (three thin slabs 2 mm above yellow disc)
            float hH = hpY + 0.006f;
            // left vertical bar
            drawCubeColored(shader, I, hpX - 0.55f, hH, hz, 0,0,0,
                            0.28f, tH, 1.80f, white, 1.0f, 1.0f, 0.0f);
            // right vertical bar
            drawCubeColored(shader, I, hpX + 0.55f, hH, hz, 0,0,0,
                            0.28f, tH, 1.80f, white, 1.0f, 1.0f, 0.0f);
            // crossbar
            drawCubeColored(shader, I, hpX,          hH, hz, 0,0,0,
                            1.40f, tH, 0.28f, white, 1.0f, 1.0f, 0.0f);
        }
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Boarding bridges / jetways (3 gates on airside front facade) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
    // Each bridge: accordion boot Ã¢â€ â€™ inner tunnel Ã¢â€ â€™ outer tunnel Ã¢â€ â€™ nose cap.
    // Two cylindrical support legs under each bridge span.
    {
        glm::vec3 bInner  = {0.82f, 0.83f, 0.86f};   // lighter inner section
        glm::vec3 bOuter  = {0.70f, 0.71f, 0.74f};   // darker outer section
        glm::vec3 bootCol = {0.38f, 0.40f, 0.44f};   // dark accordion boot
        glm::vec3 noseCol = {0.28f, 0.30f, 0.34f};   // nose end cap

        float bH2   = 2.20f;           // tunnel height
        float bW2   = 1.25f;           // tunnel width (Z)
        float bBot  = GND + 0.24f;     // bridge underside
        float bCY   = bBot + bH2*0.5f; // tunnel centre Y
        float bRoof = bCY + bH2*0.5f + 0.06f; // roof slab Y centre

        float gZ3[2] = {-9.0f, 9.0f};   // two bridges only, centre removed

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

            // Ã¢â‚¬â€ Accordion boot at terminal face Ã¢â‚¬â€
            float bootD = 0.90f;
            float bootX = fX - bootD*0.5f - 0.02f;
            drawCubeTextured(shader, I, bootX, bCY, gz, 0,0,0,
                            bootD, bH2+0.22f, bW2+0.38f, texConcrete, bootCol, 2, 8.0f,
                            glm::vec2(bootD/2.0f, (bH2+0.22f)/2.0f));
            // Three accordion ribs (thin raised lines across the boot face)
            for (int rb = -1; rb <= 1; rb++)
                drawCubeColored(shader, I, bootX-bootD*0.5f-0.02f, bCY+rb*0.40f, gz, 0,0,0,
                                0.05f, 0.07f, bW2+0.42f, bootCol*0.65f, 1.0f, 4.0f, 0.06f);

            // Ã¢â‚¬â€ Inner tunnel section Ã¢â‚¬â€
            float inD  = 3.10f;
            float inCX = bootX - bootD*0.5f - inD*0.5f;
            drawCubeTextured(shader, I, inCX, bCY, gz, 0,0,0,
                            inD, bH2, bW2, texWall, bInner, 2, 8.0f, glm::vec2(inD/2.0f, bH2/2.0f));
            // Roof
            drawCubeTextured(shader, I, inCX, bRoof, gz, 0,0,0,
                            inD+0.05f, 0.10f, bW2+0.06f, texConcrete, roof_c, 2, SH_CONC,
                            glm::vec2((inD+0.05f)/2.0f, (bW2+0.06f)/2.0f));
            // Continuous strip window on each side of inner section
            glDepthMask(GL_FALSE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(bW2*0.5f+0.01f);
                drawCubeColored(shader, I, inCX, bCY+0.22f, wZ, 0,0,0,
                                inD-0.40f, 0.52f, 0.04f, glass, 0.65f, SH_GLASS, SP_GLASS);
            }
            glDepthMask(GL_TRUE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(bW2*0.5f+0.01f);
                // Frame around strip window
                drawCubeColored(shader, I, inCX, bCY+0.22f, wZ, 0,0,0,
                                inD-0.38f, 0.54f, 0.03f, gframe, 1.0f, SH_FRAME, SP_FRAME);
            }

            // Ã¢â‚¬â€ Outer tunnel section (slightly lower = telescoping effect) Ã¢â‚¬â€
            float outD  = 3.10f;
            float outCX = inCX - inD*0.5f - outD*0.5f;
            float outCY = bCY - 0.10f;              // sits slightly lower
            float outW  = bW2 - 0.12f;
            drawCubeTextured(shader, I, outCX, outCY, gz, 0,0,0,
                            outD, bH2-0.20f, outW, texWall, bOuter, 2, 8.0f, glm::vec2(outD/2.0f, (bH2-0.20f)/2.0f));
            // Roof of outer section
            drawCubeTextured(shader, I, outCX, bRoof-0.06f, gz, 0,0,0,
                            outD+0.05f, 0.10f, outW+0.06f, texConcrete, roof_c, 2, SH_CONC,
                            glm::vec2((outD+0.05f)/2.0f, (outW+0.06f)/2.0f));
            // Strip windows on outer section sides
            glDepthMask(GL_FALSE);
            for (int ss : {-1,1}) {
                float wZ = gz + ss*(outW*0.5f+0.01f);
                drawCubeColored(shader, I, outCX, outCY+0.18f, wZ, 0,0,0,
                                outD-0.50f, 0.44f, 0.04f, glass, 0.65f, SH_GLASS, SP_GLASS);
            }
            glDepthMask(GL_TRUE);

            // Ã¢â‚¬â€ Cylindrical support legs (2 per bridge) Ã¢â‚¬â€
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

            // Ã¢â‚¬â€ Nose cap + aircraft docking platform Ã¢â‚¬â€
            float noseX = outCX - outD*0.5f;
            drawCubeColored(shader, I, noseX-0.07f, outCY, gz, 0,0,0,
                            0.14f, bH2-0.20f, outW, noseCol, 1.0f, 8.0f, 0.22f);
            // Glass window in nose (view to aircraft)
            glDepthMask(GL_FALSE);
            drawCubeColored(shader, I, noseX-0.11f, outCY+0.05f, gz, 0,0,0,
                            0.06f, (bH2-0.20f)*0.55f, outW*0.55f, glass, 0.60f, SH_GLASS, SP_GLASS);
            glDepthMask(GL_TRUE);
            // Docking apron platform
            drawCubeColored(shader, I, noseX-0.38f, bBot-0.04f, gz, 0,0,0,
                            0.76f, 0.07f, bW2+0.22f, col_c, 1.0f, SH_CONC, SP_CONC);
        }
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Interior ceiling light fixtures (emissive panels) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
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

    // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
    //  TERMINAL INTERIOR  Ã¢â‚¬â€ 3-zone layout with security screening wall
    //
    //  Zone 1 (DEPARTURE LOUNGE): x Ã¢Ë†Ë† [bodyFX, 20.50]  Ã¢â‚¬â€ gates, lounge chairs
    //  Zone 2 (CHECK-IN HALL):    x Ã¢Ë†Ë† [20.50,  24.50]  Ã¢â‚¬â€ counters, kiosks
    //  Zone 3 (ARRIVALS LOBBY):   x Ã¢Ë†Ë† [24.50,  bodyBX] Ã¢â‚¬â€ info desk, baggage
    //
    //  Security screening wall at x = 20.50 (glass-and-frame, partial height)
    // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
    {
        // Helper: set shader material then draw cylinder (drawCylinder has no built-in material)
        auto setCylI = [&](glm::vec3 c, float sh, float sp){
            shader.use();
            shader.setBool("useObjectColor", false);
            shader.setVec3("material.diffuse",  c);
            shader.setVec3("material.ambient",  c * 0.3f);
            shader.setVec3("material.specular", glm::vec3(sp));
            shader.setFloat("material.shininess", sh);
            shader.setFloat("alpha", 1.0f);
        };

        // Colours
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
        float intZmax  = 14.50f;          // safe Z bound (inside walls at 14.74)
        float zoneSecX = 22.00f;          // security wall X (gate lounge ends here)
        float zoneLobX = 32.00f;          // arrivals divider X

        // Ã¢â€â‚¬Ã¢â€â‚¬ Zone floors (each zone gets a distinct tile colour) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        // Departure lounge floor (front zone: bodyFX Ã¢â€ â€™ zoneSecX)
        drawCubeColored(shader, I, (bodyFX+zoneSecX)*0.5f, GND+0.05f, cz, 0,0,0,
                        zoneSecX-bodyFX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileA, 1.0f, 24.0f, 0.22f);
        // Check-in hall floor (middle zone: zoneSecX Ã¢â€ â€™ zoneLobX)
        drawCubeColored(shader, I, (zoneSecX+zoneLobX)*0.5f, GND+0.05f, cz, 0,0,0,
                        zoneLobX-zoneSecX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileB, 1.0f, 24.0f, 0.22f);
        // Arrivals lobby floor (rear zone: zoneLobX Ã¢â€ â€™ bodyBX)
        drawCubeColored(shader, I, (zoneLobX+bodyBX)*0.5f, GND+0.05f, cz, 0,0,0,
                        bodyBX-zoneLobX-0.04f, 0.06f, bW-2.0f*WT-0.14f,
                        tileC, 1.0f, 24.0f, 0.22f);

        // Round structural columns at zone boundaries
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

        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        // PARTITION WALL 1 Ã¢â‚¬â€ Security wall at x=zoneSecX (full height)
        // 3 door openings at z = -7, 0, +7
        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        {
            float wX = zoneSecX;
            float wH = bH - 0.40f;
            float wCY = GND + wH * 0.5f + 0.10f;
            float doorH = 2.40f, doorW = 2.00f;
            float doorZ3[3] = {-7.0f, 0.0f, 7.0f};
            // Wall segments between doors
            float sL[4] = {-intZmax, -6.0f, 1.0f, 8.0f};
            float sR[4] = { -8.0f,   -1.0f, 6.0f, intZmax};
            for (int s = 0; s < 4; s++) {
                float zc = (sL[s]+sR[s])*0.5f, zw = sR[s]-sL[s];
                if (zw < 0.05f) continue;
                drawCubeTextured(shader, I, wX, wCY, zc, 0,0,0,
                                0.20f, wH, zw, texWall2, partC, 2, SH_WALL, glm::vec2(zw/2.0f, wH/2.0f));
            }
            // Door headers + frames + metal detectors
            for (int d = 0; d < 3; d++) {
                float dz = doorZ3[d];
                float hdH = wH - doorH;
                // Transom panel above door
                drawCubeTextured(shader, I, wX, intFloor+doorH+hdH*0.5f, dz, 0,0,0,
                                0.20f, hdH, doorW, texWall2, partC, 2, SH_WALL, glm::vec2(doorW/2.0f, hdH/2.0f));
                // Transom glass inset
                glDepthMask(GL_FALSE);
                drawCubeColored(shader, I, wX, intFloor+doorH+hdH*0.5f+0.20f, dz, 0,0,0,
                                0.06f, hdH-0.50f, doorW-0.20f, glsSec, 0.70f, SH_GLASS, SP_GLASS);
                glDepthMask(GL_TRUE);
                // Jamb posts
                for (int side : {-1, 1})
                    drawCubeColored(shader, I, wX, intFloor+doorH*0.5f, dz+side*doorW*0.5f, 0,0,0,
                                    0.24f, doorH, 0.10f, frmSec, 1.0f, SH_STEEL, SP_STEEL);
                // Header beam
                drawCubeColored(shader, I, wX, intFloor+doorH+0.04f, dz, 0,0,0,
                                0.24f, 0.08f, doorW+0.12f, frmSec, 1.0f, SH_STEEL, SP_STEEL);
                // Metal detector arch (gate side)
                float archX = wX - 0.40f, archH2 = 2.10f, archW2 = doorW*0.45f;
                setCylI(darkS, 4.0f, 0.08f);
                drawCylinder(shader, I, archX, intFloor+archH2*0.5f, dz-archW2, 0,0,0, 0.10f, archH2, 0.10f);
                drawCylinder(shader, I, archX, intFloor+archH2*0.5f, dz+archW2, 0,0,0, 0.10f, archH2, 0.10f);
                drawCubeColored(shader, I, archX, intFloor+archH2+0.05f, dz, 0,0,0,
                                0.10f, 0.10f, archW2*2.0f+0.12f, darkS, 1.0f, 4.0f, 0.08f);
                // X-ray belt (check-in side)
                float bltX = wX + 0.60f, bltH = 0.52f;
                drawCubeColored(shader, I, bltX, intFloor+bltH*0.5f, dz, 0,0,0,
                                1.40f, bltH, 0.54f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, bltX, intFloor+bltH+0.03f, dz, 0,0,0,
                                1.42f, 0.04f, 0.50f, beltC, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, bltX+0.50f, intFloor+bltH*0.5f+0.24f, dz, 0,0,0,
                                0.46f, bltH+0.48f, 0.58f, darkS, 1.0f, 4.0f, 0.06f);
            }
            // SECURITY overhead sign
            drawCubeColored(shader, I, wX, yTop-0.60f, 0.0f, 0,0,0,
                            0.04f, 1.10f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            drawCubeColored(shader, I, wX-0.08f, yTop-1.18f, 0.0f, 0,0,0,
                            0.08f, 0.52f, 4.0f, signBg, 1.0f, SH_WALL, SP_WALL);
            shader.setVec3("material.emissive", signFg * 0.55f);
            drawCubeColored(shader, I, wX-0.12f, yTop-1.18f, 0.0f, 0,0,0,
                            0.04f, 0.30f, 3.60f, signFg, 1.0f, 4.0f, 0.05f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
        }

        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        // PARTITION WALL 2 Ã¢â‚¬â€ Arrivals divider at x=zoneLobX (full height)
        // 2 door openings at z = -5, +5
        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        {
            float wX2 = zoneLobX;
            float wH2 = bH - 0.40f;
            float wCY2 = GND + wH2 * 0.5f + 0.10f;
            float dH2 = 2.40f, dW2 = 2.20f;
            float dZ2[2] = {-5.0f, 5.0f};
            // Wall panels: [-14.5,-6.1], [-3.9,+3.9], [+6.1,+14.5]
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

        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        // ZONE 1 Ã¢â‚¬â€ DEPARTURE LOUNGE (x: bodyFX Ã¢â€ â€™ zoneSecX)
        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â

        // Ã¢â€â‚¬Ã¢â€â‚¬ Gate signs on front wall (3 gates with backlit displays) Ã¢â€â‚¬Ã¢â€â‚¬
        {
            float sgnX = bodyFX + 0.06f;
            float sgnY = intFloor + 2.50f;
            float gZ[2] = {-9.0f, 9.0f};
            for (int g = 0; g < 2; g++) {
                // Sign housing
                drawCubeColored(shader, I, sgnX, sgnY, gZ[g], 0,0,0,
                                0.08f, 0.65f, 1.40f, darkS, 1.0f, 4.0f, 0.06f);
                // Emissive screen face
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, sgnX+0.05f, sgnY, gZ[g], 0,0,0,
                                0.03f, 0.50f, 1.20f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Frame border
                drawCubeColored(shader, I, sgnX+0.05f, sgnY+0.30f, gZ[g], 0,0,0,
                                0.04f, 0.04f, 1.42f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, sgnX+0.05f, sgnY-0.30f, gZ[g], 0,0,0,
                                0.04f, 0.04f, 1.42f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            }
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Gate agent podiums (desk with monitor, each gate) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        {
            glm::vec3 deskWd  = {0.48f, 0.35f, 0.22f};  // warm wood
            glm::vec3 monit   = {0.08f, 0.08f, 0.10f};
            float gZ[2] = {-9.0f, 9.0f};
            for (int g = 0; g < 2; g++) {
                float pdX = bodyFX + 0.60f;
                float pdZ = gZ[g];
                // Podium body (L-shaped: tall front panel + lower work surface)
                // Front panel (passenger-facing, taller)
                drawCubeColored(shader, I, pdX-0.18f, intFloor+0.55f, pdZ, 0,0,0,
                                0.08f, 1.06f, 1.20f, deskWd, 1.0f, 12.0f, 0.10f);
                // Work surface (lower, behind front panel)
                drawCubeColored(shader, I, pdX+0.10f, intFloor+0.76f, pdZ, 0,0,0,
                                0.48f, 0.05f, 1.20f, deskWd, 1.0f, 12.0f, 0.10f);
                // Privacy side panels
                for (int s : {-1, 1})
                    drawCubeColored(shader, I, pdX, intFloor+0.55f, pdZ+s*0.62f, 0,0,0,
                                    0.56f, 1.06f, 0.05f, deskWd, 1.0f, 12.0f, 0.10f);
                // Countertop ledge (marble/granite)
                drawCubeColored(shader, I, pdX-0.18f, intFloor+1.10f, pdZ, 0,0,0,
                                0.12f, 0.04f, 1.26f, marb, 1.0f, 16.0f, 0.22f);
                // Monitor on desk
                drawCubeColored(shader, I, pdX+0.14f, intFloor+0.96f, pdZ-0.15f, 0,0,0,
                                0.06f, 0.32f, 0.40f, monit, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.40f);
                drawCubeColored(shader, I, pdX+0.11f, intFloor+0.98f, pdZ-0.15f, 0,0,0,
                                0.03f, 0.24f, 0.34f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Monitor stand
                drawCubeColored(shader, I, pdX+0.14f, intFloor+0.80f, pdZ-0.15f, 0,0,0,
                                0.04f, 0.06f, 0.12f, monit, 1.0f, 4.0f, 0.06f);
                // Keyboard
                drawCubeColored(shader, I, pdX+0.08f, intFloor+0.80f, pdZ+0.10f, 0,0,0,
                                0.22f, 0.02f, 0.18f, darkS, 1.0f, 4.0f, 0.05f);
                // Boarding pass scanner
                drawCubeColored(shader, I, pdX-0.14f, intFloor+1.14f, pdZ+0.30f, 0,0,0,
                                0.10f, 0.08f, 0.14f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.40f);
                drawCubeColored(shader, I, pdX-0.14f, intFloor+1.20f, pdZ+0.30f, 0,0,0,
                                0.06f, 0.02f, 0.10f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Staff stool behind podium
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, pdX+0.30f, intFloor+0.30f, pdZ, 0,0,0, 0.06f, 0.54f, 0.06f);
                drawCubeColored(shader, I, pdX+0.30f, intFloor+0.60f, pdZ, 0,0,0,
                                0.30f, 0.05f, 0.30f, seatA, 1.0f, 8.0f, 0.06f);
                // 5-star base for stool
                for (int leg = 0; leg < 5; leg++) {
                    float a = leg * 72.0f;
                    float dx = 0.14f * sin(glm::radians(a));
                    float dz2 = 0.14f * cos(glm::radians(a));
                    drawCubeColored(shader, I, pdX+0.30f+dx, intFloor+0.04f, pdZ+dz2, 0,0,0,
                                    0.04f, 0.06f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                }
            }
        }

        // Ã¢â€â‚¬Ã¢â€â‚¬ Realistic gate seating Ã¢â‚¬â€ contoured individual seats Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
        {
            glm::vec3 potBrn = {0.55f, 0.35f, 0.20f};
            glm::vec3 plantG = {0.18f, 0.55f, 0.15f};
            glm::vec3 cushion = {0.15f, 0.30f, 0.60f};    // upholstered blue
            glm::vec3 seatShell = {0.22f, 0.24f, 0.28f};   // dark shell
            float rowXs[3] = {14.80f, 16.80f, 18.80f};
            float grpZ[6] = {-12.0f, -7.5f, -3.0f, 3.0f, 7.5f, 12.0f};
            float beamW = 3.60f, sSpc = 0.80f;
            for (int rr = 0; rr < 3; rr++) {
                float seatX = rowXs[rr];
                float bkDir = (rr < 2) ? 1.0f : -1.0f;
                for (int g = 0; g < 6; g++) {
                    float gz = grpZ[g];
                    // Ã¢â€â‚¬ Beam + legs (chrome T-bar structure) Ã¢â€â‚¬
                    drawCubeColored(shader, I, seatX, intFloor+0.38f, gz, 0,0,0,
                                    0.04f, 0.04f, beamW, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // 3 T-bar legs per group (left, center, right)
                    for (float lz : {gz-beamW*0.45f, gz, gz+beamW*0.45f}) {
                        setCylI(sfram, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, seatX, intFloor+0.19f, lz, 0,0,0, 0.05f, 0.38f, 0.05f);
                        // T-foot (flat stabilizer)
                        drawCubeColored(shader, I, seatX, intFloor+0.02f, lz, 0,0,0,
                                        0.18f, 0.03f, 0.10f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }
                    // Ã¢â€â‚¬ 4 individual seats per group Ã¢â€â‚¬
                    for (int s = 0; s < 4; s++) {
                        float sz = gz - 1.2f + s * sSpc;
                        // Seat shell (curved bucket shape)
                        drawCubeColored(shader, I, seatX, intFloor+0.42f, sz, 0,0,0,
                                        0.38f, 0.04f, 0.48f, seatShell, 1.0f, 8.0f, 0.07f);
                        // Seat cushion (slightly raised, softer color)
                        drawCubeColored(shader, I, seatX, intFloor+0.46f, sz, 0,0,0,
                                        0.32f, 0.04f, 0.42f, cushion, 1.0f, 6.0f, 0.05f);
                        // Backrest shell
                        drawCubeColored(shader, I, seatX+bkDir*0.16f, intFloor+0.72f, sz, 0,0,0,
                                        0.04f, 0.48f, 0.48f, seatShell, 1.0f, 8.0f, 0.07f);
                        // Backrest cushion
                        drawCubeColored(shader, I, seatX+bkDir*0.14f, intFloor+0.72f, sz, 0,0,0,
                                        0.03f, 0.38f, 0.40f, cushion, 1.0f, 6.0f, 0.05f);
                        // Armrests (chrome, between each seat)
                        for (int ar : {-1, 1})
                            drawCubeColored(shader, I, seatX, intFloor+0.52f, sz+(float)ar*0.26f, 0,0,0,
                                            0.26f, 0.03f, 0.03f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }
                    // Ã¢â€â‚¬ USB charging module (between seat groups) Ã¢â€â‚¬
                    float chgZ = gz + beamW * 0.5f + 0.10f;
                    drawCubeColored(shader, I, seatX, intFloor+0.50f, chgZ, 0,0,0,
                                    0.12f, 0.04f, 0.12f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, seatX, intFloor+0.40f, chgZ, 0,0,0,
                                    0.08f, 0.16f, 0.08f, darkS, 1.0f, 4.0f, 0.06f);
                    // USB port indicators (tiny green)
                    shader.setVec3("material.emissive", scrGn * 0.40f);
                    drawCubeColored(shader, I, seatX-0.05f, intFloor+0.44f, chgZ, 0,0,0,
                                    0.02f, 0.02f, 0.06f, scrGn, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                }
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Potted plants (realistic: tall cylinder pot + multi-layer foliage) Ã¢â€â‚¬Ã¢â€â‚¬
            float plantX[2] = {14.50f, 15.90f};
            float plantZ[4] = {-10.5f, -5.0f, 5.0f, 10.5f};
            for (int px = 0; px < 2; px++) for (int pz = 0; pz < 4; pz++) {
                float ppx = plantX[px], ppz = plantZ[pz];
                // Pot (tapered cylinder look: wider top, narrower base)
                setCylI(potBrn, 8.0f, 0.10f);
                drawCylinder(shader, I, ppx, intFloor+0.20f, ppz, 0,0,0, 0.22f, 0.36f, 0.22f);
                drawCubeColored(shader, I, ppx, intFloor+0.40f, ppz, 0,0,0,
                                0.50f, 0.04f, 0.50f, potBrn, 1.0f, 8.0f, 0.10f);
                // Soil
                drawCubeColored(shader, I, ppx, intFloor+0.42f, ppz, 0,0,0,
                                0.42f, 0.02f, 0.42f, glm::vec3(0.28f,0.20f,0.12f), 1.0f, 2.0f, 0.02f);
                // Multi-layer foliage
                drawHalfSphere(shader, I, ppx, intFloor+0.48f, ppz, 0,0,0,
                               0.40f, 0.32f, 0.40f, plantG);
                drawHalfSphere(shader, I, ppx+0.08f, intFloor+0.62f, ppz-0.06f, 0,0,0,
                               0.28f, 0.22f, 0.28f, plantG * 1.1f);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Trash/recycling bins (cylindrical with swing lid) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            glm::vec3 trashC = {0.35f, 0.36f, 0.38f};
            glm::vec3 recycleC = {0.12f, 0.50f, 0.22f};
            float trashZ[3] = {-9.0f, 0.0f, 9.0f};
            for (int t = 0; t < 3; t++) {
                float tz2 = trashZ[t];
                // Trash can
                setCylI(trashC, 8.0f, 0.12f);
                drawCylinder(shader, I, 14.20f, intFloor+0.28f, tz2, 0,0,0, 0.20f, 0.52f, 0.20f);
                drawHalfSphere(shader, I, 14.20f, intFloor+0.55f, tz2, 0,0,0,
                               0.22f, 0.08f, 0.22f, trashC * 0.8f);
                // Recycle bin next to it
                setCylI(recycleC, 8.0f, 0.12f);
                drawCylinder(shader, I, 14.20f, intFloor+0.28f, tz2+0.50f, 0,0,0, 0.20f, 0.52f, 0.20f);
                drawHalfSphere(shader, I, 14.20f, intFloor+0.55f, tz2+0.50f, 0,0,0,
                               0.22f, 0.08f, 0.22f, recycleC * 0.8f);
                // Labels on bins
                drawCubeColored(shader, I, 14.00f, intFloor+0.35f, tz2, 0,0,0,
                                0.02f, 0.12f, 0.14f, glm::vec3(0.90f), 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, 14.00f, intFloor+0.35f, tz2+0.50f, 0,0,0,
                                0.02f, 0.12f, 0.14f, recycleC*0.6f, 1.0f, 4.0f, 0.05f);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Wayfinding totem signs (tall rectangular with arrows) Ã¢â€â‚¬Ã¢â€â‚¬
            float signX2 = 15.20f;
            glm::vec3 signYel = {0.95f, 0.85f, 0.10f};
            for (float sz : {-5.0f, 5.0f}) {
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, signX2, intFloor+1.20f, sz, 0,0,0, 0.05f, 2.30f, 0.05f);
                // Multi-panel sign (3 colored bands for different directions)
                drawCubeColored(shader, I, signX2, intFloor+2.30f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, signYel, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, signX2, intFloor+2.06f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, accent, 1.0f, 4.0f, 0.05f);
                drawCubeColored(shader, I, signX2, intFloor+1.82f, sz, 0,0,0,
                                0.06f, 0.20f, 0.60f, scrBl, 1.0f, 4.0f, 0.05f);
                // Arrow tri-prism
                drawTriPrism(shader, I, signX2, intFloor+2.30f, sz,
                             0, 0, -90,
                             0.30f, 0.60f, 0.20f, signYel);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Small cafÃƒÂ© kiosk (in departure lounge) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 kioskWd = {0.52f, 0.38f, 0.24f};
                glm::vec3 menuBg  = {0.06f, 0.06f, 0.08f};
                float kX = 17.50f, kZ = -12.0f;
                // Counter body
                drawCubeColored(shader, I, kX, intFloor+0.50f, kZ, 0,0,0,
                                1.20f, 0.96f, 1.80f, kioskWd, 1.0f, 12.0f, 0.08f);
                // Countertop (marble)
                drawCubeColored(shader, I, kX, intFloor+1.00f, kZ, 0,0,0,
                                1.26f, 0.04f, 1.86f, marb, 1.0f, 16.0f, 0.22f);
                // Glass sneeze guard
                glDepthMask(GL_FALSE);
                drawCubeColored(shader, I, kX-0.30f, intFloor+1.22f, kZ, 0,0,0,
                                0.04f, 0.40f, 1.60f, glass, 0.50f, SH_GLASS, SP_GLASS);
                glDepthMask(GL_TRUE);
                // Menu board behind
                drawCubeColored(shader, I, kX+0.62f, intFloor+1.80f, kZ, 0,0,0,
                                0.06f, 0.90f, 1.40f, menuBg, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", glm::vec3(0.90f,0.85f,0.70f) * 0.40f);
                drawCubeColored(shader, I, kX+0.59f, intFloor+1.80f, kZ, 0,0,0,
                                0.03f, 0.78f, 1.30f, glm::vec3(0.90f,0.85f,0.70f), 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Coffee machine on counter
                drawCubeColored(shader, I, kX+0.20f, intFloor+1.18f, kZ-0.40f, 0,0,0,
                                0.28f, 0.32f, 0.24f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, kX+0.20f, intFloor+1.36f, kZ-0.40f, 0,0,0,
                                0.30f, 0.04f, 0.26f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Stools in front of kiosk (3)
                for (int st = -1; st <= 1; st++) {
                    float stZ = kZ + st * 0.70f;
                    setCylI(sfram, SH_STEEL, SP_STEEL);
                    drawCylinder(shader, I, kX-0.70f, intFloor+0.34f, stZ, 0,0,0, 0.05f, 0.62f, 0.05f);
                    drawCubeColored(shader, I, kX-0.70f, intFloor+0.68f, stZ, 0,0,0,
                                    0.28f, 0.04f, 0.28f, seatA, 1.0f, 8.0f, 0.06f);
                    // Footrest ring
                    drawCubeColored(shader, I, kX-0.70f, intFloor+0.24f, stZ, 0,0,0,
                                    0.22f, 0.03f, 0.22f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                }
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Phone charging station (tall pillar with outlets) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float chX = 14.00f;
                float chZ2[2] = {-1.5f, 1.5f};
                for (float cz3 : chZ2) {
                    // Central pillar
                    setCylI(darkS, 4.0f, 0.06f);
                    drawCylinder(shader, I, chX, intFloor+0.60f, cz3, 0,0,0, 0.14f, 1.14f, 0.14f);
                    // Small shelf ring
                    drawCubeColored(shader, I, chX, intFloor+0.90f, cz3, 0,0,0,
                                    0.40f, 0.04f, 0.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // USB/outlet panels on 4 sides
                    for (int side = 0; side < 4; side++) {
                        float a = side * 90.0f;
                        float dx = 0.16f * sin(glm::radians(a));
                        float dz = 0.16f * cos(glm::radians(a));
                        shader.setVec3("material.emissive", scrBl * 0.25f);
                        drawCubeColored(shader, I, chX+dx, intFloor+0.70f, cz3+dz, 0,0,0,
                                        0.08f, 0.10f, 0.08f, scrBl, 1.0f, 4.0f, 0.05f);
                        shader.setVec3("material.emissive", glm::vec3(0.0f));
                    }
                    // Top cap
                    drawHalfSphere(shader, I, chX, intFloor+1.18f, cz3, 0,0,0,
                                   0.16f, 0.08f, 0.16f, sfram);
                }
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Vending machines (along side wall) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 vendC = {0.18f, 0.20f, 0.24f};
                float vmX = 13.80f;
                float vmZ2[2] = {6.0f, 8.0f};
                for (int v = 0; v < 2; v++) {
                    float vz = vmZ2[v];
                    // Machine body
                    drawCubeColored(shader, I, vmX, intFloor+0.90f, vz, 0,0,0,
                                    0.56f, 1.74f, 0.80f, vendC, 1.0f, 4.0f, 0.06f);
                    // Glass front panel
                    glDepthMask(GL_FALSE);
                    drawCubeColored(shader, I, vmX-0.29f, intFloor+1.10f, vz, 0,0,0,
                                    0.04f, 1.10f, 0.70f, glass, 0.60f, SH_GLASS, SP_GLASS);
                    glDepthMask(GL_TRUE);
                    // Product shelves inside (visible through glass)
                    for (int sh = 0; sh < 4; sh++)
                        drawCubeColored(shader, I, vmX, intFloor+0.40f+sh*0.36f, vz, 0,0,0,
                                        0.48f, 0.03f, 0.72f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // Payment module
                    drawCubeColored(shader, I, vmX-0.29f, intFloor+0.60f, vz+0.25f, 0,0,0,
                                    0.06f, 0.20f, 0.14f, darkS, 1.0f, 4.0f, 0.06f);
                    shader.setVec3("material.emissive", scrGn * 0.35f);
                    drawCubeColored(shader, I, vmX-0.33f, intFloor+0.64f, vz+0.25f, 0,0,0,
                                    0.02f, 0.08f, 0.10f, scrGn, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                    // Pickup slot at bottom
                    drawCubeColored(shader, I, vmX-0.22f, intFloor+0.14f, vz, 0,0,0,
                                    0.10f, 0.24f, 0.50f, vendC*0.7f, 1.0f, 4.0f, 0.04f);
                }
            }
        }

        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        // ZONE 2 Ã¢â‚¬â€ CHECK-IN HALL (x: zoneSecX -> zoneLobX)
        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        {
            // Ã¢â€â‚¬Ã¢â€â‚¬ L-shaped check-in counter with detailed workstations Ã¢â€â‚¬Ã¢â€â‚¬
            glm::vec3 deskWd  = {0.48f, 0.35f, 0.22f};
            float ckX  = 27.00f;
            float ckZW = 20.0f;
            float ckZ0 = -2.0f;

            // Counter front panel (tall, passenger-facing)
            float frontH = 1.10f;
            drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH*0.5f, ckZ0, 0,0,0,
                            0.08f, frontH, ckZW, cntr, 1.0f, SH_WALL, SP_WALL);
            // Counter work surface (lower, agent side)
            float workH = 0.78f;
            drawCubeColored(shader, I, ckX+0.10f, intFloor+workH*0.5f, ckZ0, 0,0,0,
                            0.68f, workH, ckZW, cntr, 1.0f, SH_WALL, SP_WALL);
            // Granite countertop (front ledge, overhanging)
            drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.03f, ckZ0, 0,0,0,
                            0.16f, 0.04f, ckZW+0.10f, marb, 1.0f, 16.0f, 0.22f);
            // Work surface top
            drawCubeColored(shader, I, ckX+0.10f, intFloor+workH+0.02f, ckZ0, 0,0,0,
                            0.72f, 0.03f, ckZW+0.06f, marb, 1.0f, 16.0f, 0.22f);
            // Glass privacy screen (passenger side, above counter)
            glDepthMask(GL_FALSE);
            drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.30f, ckZ0, 0,0,0,
                            0.04f, 0.50f, ckZW, glsSec, 0.55f, SH_GLASS, SP_GLASS);
            glDepthMask(GL_TRUE);
            // Glass screen frame (chrome strip at top)
            drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.56f, ckZ0, 0,0,0,
                            0.05f, 0.03f, ckZW+0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
            // Base kickplate
            drawCubeColored(shader, I, ckX-0.28f, intFloor+0.05f, ckZ0, 0,0,0,
                            0.10f, 0.08f, ckZW, darkS, 1.0f, 4.0f, 0.06f);

            // Agent partitions + detailed workstations (8 positions)
            int nAg = 8;
            float agSpc = 2.50f;
            float agZ0 = ckZ0 - ckZW*0.5f + 1.25f;
            float deskTop = intFloor + workH + 0.02f;  // work surface top Y

            glm::vec3 monBez  = {0.06f, 0.06f, 0.08f};   // monitor bezel
            glm::vec3 monBack = {0.12f, 0.13f, 0.16f};    // monitor rear casing
            glm::vec3 kbBody  = {0.14f, 0.14f, 0.16f};    // keyboard body
            glm::vec3 kbKeys  = {0.22f, 0.22f, 0.24f};    // keycap tops
            glm::vec3 msBody  = {0.10f, 0.10f, 0.12f};    // mouse body
            glm::vec3 prnBody = {0.88f, 0.86f, 0.84f};    // printer casing (off-white)
            glm::vec3 prnSlot = {0.20f, 0.20f, 0.22f};    // printer slot dark
            glm::vec3 tagPrn  = {0.16f, 0.18f, 0.22f};    // tag printer (darker)
            glm::vec3 padCol  = {0.18f, 0.20f, 0.24f};    // mousepad
            glm::vec3 cblGrey = {0.30f, 0.30f, 0.32f};    // cable color
            glm::vec3 penCup  = {0.50f, 0.48f, 0.46f};    // pen holder
            glm::vec3 headrst = {0.12f, 0.16f, 0.22f};    // headrest color

            for (int a = 0; a < nAg; a++) {
                float az = agZ0 + a * agSpc;

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ Privacy partition (frosted glass in chrome frame) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float partZ = az - agSpc * 0.5f;
                // Bottom frame rail
                drawCubeColored(shader, I, ckX+0.06f, deskTop+0.02f, partZ, 0,0,0,
                                0.56f, 0.03f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Top frame rail
                drawCubeColored(shader, I, ckX+0.06f, deskTop+0.54f, partZ, 0,0,0,
                                0.56f, 0.03f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Frosted glass panel
                glDepthMask(GL_FALSE);
                drawCubeColored(shader, I, ckX+0.06f, deskTop+0.28f, partZ, 0,0,0,
                                0.54f, 0.48f, 0.03f, glsSec, 0.45f, SH_GLASS, SP_GLASS);
                glDepthMask(GL_TRUE);
                // Vertical frame posts at edges
                for (int pe : {-1, 1})
                    drawCubeColored(shader, I, ckX+0.06f+pe*0.27f, deskTop+0.28f, partZ, 0,0,0,
                                    0.03f, 0.54f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ MONITOR Ã¢â‚¬â€ multi-part with bezel, panel, stand arm Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float monX = ckX + 0.16f;   // monitor center X on desk
                float monZ = az;             // centered at agent position
                // Monitor arm Ã¢â‚¬â€ desk clamp
                drawCubeColored(shader, I, monX+0.04f, deskTop+0.02f, monZ, 0,0,0,
                                0.08f, 0.03f, 0.10f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Monitor arm Ã¢â‚¬â€ vertical post (shorter, so screen sits lower)
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, monX+0.04f, deskTop+0.08f, monZ, 0,0,0,
                             0.025f, 0.12f, 0.025f);
                // Monitor arm Ã¢â‚¬â€ horizontal extension toward agent
                drawCubeColored(shader, I, monX-0.02f, deskTop+0.14f, monZ, 0,0,0,
                                0.12f, 0.03f, 0.03f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Monitor arm Ã¢â‚¬â€ tilt joint (small sphere)
                drawHalfSphere(shader, I, monX-0.06f, deskTop+0.15f, monZ, 0,0,0,
                               0.025f, 0.025f, 0.025f, sfram);
                // Monitor rear casing (thick back shell)
                drawCubeColored(shader, I, monX-0.04f, deskTop+0.30f, monZ, 0,0,0,
                                0.04f, 0.28f, 0.42f, monBack, 1.0f, 8.0f, 0.10f);
                // Monitor bezel frame (thin border around screen)
                drawCubeColored(shader, I, monX-0.065f, deskTop+0.30f, monZ, 0,0,0,
                                0.02f, 0.30f, 0.44f, monBez, 1.0f, 4.0f, 0.06f);
                // Monitor screen (emissive LCD panel)
                shader.setVec3("material.emissive", scrBl * 0.40f);
                drawCubeColored(shader, I, monX-0.076f, deskTop+0.30f, monZ, 0,0,0,
                                0.008f, 0.26f, 0.38f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Monitor chin (thicker bezel at bottom)
                drawCubeColored(shader, I, monX-0.065f, deskTop+0.16f, monZ, 0,0,0,
                                0.02f, 0.02f, 0.44f, monBez, 1.0f, 4.0f, 0.06f);
                // Power LED on chin (tiny green dot)
                shader.setVec3("material.emissive", scrGn * 0.60f);
                drawCubeColored(shader, I, monX-0.078f, deskTop+0.165f, monZ+0.16f, 0,0,0,
                                0.004f, 0.008f, 0.008f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ KEYBOARD Ã¢â‚¬â€ single flat rectangular slab Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float kbX = ckX + 0.30f;   // between monitor and chair
                float kbZ = az;             // centered at agent position
                glm::vec3 kbCol = {0.18f, 0.18f, 0.20f};
                drawCubeColored(shader, I, kbX, deskTop+0.012f, kbZ, 0,0,0,
                                0.12f, 0.018f, 0.24f, kbCol, 1.0f, 4.0f, 0.05f);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ MOUSE Ã¢â‚¬â€ wireless, on mousepad Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float msX = kbX;
                float msZ = az + 0.26f;
                glm::vec3 msCol = {0.30f, 0.30f, 0.32f};
                // Mousepad
                drawCubeColored(shader, I, msX, deskTop+0.004f, msZ, 0,0,0,
                                0.20f, 0.004f, 0.20f, padCol, 1.0f, 2.0f, 0.03f);
                // Mouse body Ã¢â‚¬â€ directionally scaled half-sphere (long X, low Y, medium Z)
                drawHalfSphere(shader, I, msX, deskTop+0.006f, msZ, 0,0,0,
                               0.08f, 0.05f, 0.05f, msCol);
                // Left button Ã¢â‚¬â€ thin slab on front-left, pressed onto dome
                drawCubeColored(shader, I, msX-0.02f, deskTop+0.028f, msZ-0.014f, 0,0,0,
                                0.03f, 0.001f, 0.016f, msCol*1.10f, 1.0f, 16.0f, 0.18f);
                // Right button Ã¢â‚¬â€ thin slab on front-right
                drawCubeColored(shader, I, msX-0.02f, deskTop+0.028f, msZ+0.014f, 0,0,0,
                                0.03f, 0.001f, 0.016f, msCol*1.10f, 1.0f, 16.0f, 0.18f);
                // Scroll wheel Ã¢â‚¬â€ cylinder axis along Z (rotate 90Ã‚Â° around X)
                setCylI(glm::vec3(0.45f, 0.45f, 0.42f), 16.0f, 0.15f);
                drawCylinder(shader, I, msX-0.02f, deskTop+0.030f, msZ,
                             0, 0, glm::radians(90.0f),
                             0.008f, 0.004f, 0.008f);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ BOARDING PASS PRINTER Ã¢â‚¬â€ detailed with paper tray Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float bpX = ckX + 0.30f, bpZ = az - 0.38f;
                // Printer main body
                drawCubeColored(shader, I, bpX, deskTop+0.08f, bpZ, 0,0,0,
                                0.22f, 0.12f, 0.28f, prnBody, 1.0f, 8.0f, 0.08f);
                // Top cover (slightly different shade, with ridge line)
                drawCubeColored(shader, I, bpX, deskTop+0.145f, bpZ, 0,0,0,
                                0.22f, 0.01f, 0.28f, prnBody*0.95f, 1.0f, 8.0f, 0.08f);
                // Paper output slot (front, dark recess)
                drawCubeColored(shader, I, bpX-0.10f, deskTop+0.10f, bpZ, 0,0,0,
                                0.03f, 0.02f, 0.20f, prnSlot, 1.0f, 2.0f, 0.03f);
                // Paper tray (rear feed)
                drawCubeColored(shader, I, bpX+0.10f, deskTop+0.16f, bpZ, 0,0,0,
                                0.04f, 0.04f, 0.24f, prnBody*0.90f, 1.0f, 4.0f, 0.06f);
                // Paper stack in tray
                drawCubeColored(shader, I, bpX+0.10f, deskTop+0.17f, bpZ, 0,0,0,
                                0.03f, 0.02f, 0.22f, glm::vec3(0.96f), 1.0f, 2.0f, 0.02f);
                // Status LED panel (small lit strip)
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, bpX-0.08f, deskTop+0.14f, bpZ+0.08f, 0,0,0,
                                0.02f, 0.010f, 0.04f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Control buttons (2 small buttons on front)
                for (int btn : {-1, 1})
                    drawCubeColored(shader, I, bpX-0.10f, deskTop+0.12f, bpZ+btn*0.06f, 0,0,0,
                                    0.008f, 0.010f, 0.020f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Printer cable
                drawCubeColored(shader, I, bpX+0.12f, deskTop+0.04f, bpZ-0.10f, 0,0,0,
                                0.04f, 0.008f, 0.010f, cblGrey, 1.0f, 2.0f, 0.03f);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ LUGGAGE TAG PRINTER Ã¢â‚¬â€ smaller thermal printer Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float tpX = ckX + 0.30f, tpZ = az + 0.54f;
                // Printer body (compact)
                drawCubeColored(shader, I, tpX, deskTop+0.06f, tpZ, 0,0,0,
                                0.16f, 0.10f, 0.20f, tagPrn, 1.0f, 4.0f, 0.06f);
                // Top lid with hinge line
                drawCubeColored(shader, I, tpX, deskTop+0.115f, tpZ, 0,0,0,
                                0.16f, 0.01f, 0.20f, tagPrn*1.1f, 1.0f, 4.0f, 0.06f);
                // Tag output slot (side)
                drawCubeColored(shader, I, tpX-0.08f, deskTop+0.07f, tpZ, 0,0,0,
                                0.02f, 0.02f, 0.14f, prnSlot, 1.0f, 2.0f, 0.03f);
                // Status indicator light (amber)
                glm::vec3 ambLED = {0.95f, 0.70f, 0.10f};
                shader.setVec3("material.emissive", ambLED * 0.45f);
                drawCubeColored(shader, I, tpX-0.065f, deskTop+0.10f, tpZ+0.06f, 0,0,0,
                                0.006f, 0.006f, 0.006f, ambLED, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Roll of tag labels visible inside (cylinder)
                setCylI(glm::vec3(0.90f), 4.0f, 0.05f);
                drawCylinder(shader, I, tpX+0.02f, deskTop+0.06f, tpZ, 0,0,
                             glm::radians(90.0f), 0.03f, 0.12f, 0.03f);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ LUGGAGE SCALE Ã¢â‚¬â€ platform with bumper + digital display Ã¢â€â‚¬Ã¢â€â‚¬
                float scX = ckX - 0.60f, scZ = az;
                // Scale base frame (chrome, recessed in floor area)
                drawCubeColored(shader, I, scX, intFloor+0.02f, scZ, 0,0,0,
                                0.60f, 0.03f, 0.72f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Weighing platform (rubber top, slightly raised)
                drawCubeColored(shader, I, scX, intFloor+0.05f, scZ, 0,0,0,
                                0.54f, 0.03f, 0.66f, darkS, 1.0f, 4.0f, 0.05f);
                // Anti-slip diamond pattern (subtle raised strips)
                for (int dp = -2; dp <= 2; dp++)
                    drawCubeColored(shader, I, scX+dp*0.10f, intFloor+0.068f, scZ, 0,0,0,
                                    0.02f, 0.003f, 0.60f, sfram, 1.0f, 4.0f, 0.05f);
                // Side bumper rails (prevent luggage sliding off)
                for (int bs : {-1, 1})
                    drawCubeColored(shader, I, scX, intFloor+0.10f, scZ+bs*0.34f, 0,0,0,
                                    0.54f, 0.06f, 0.02f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Digital weight display (on pole)
                float dpX = scX - 0.22f, dpZ = scZ - 0.32f;
                // Display pole
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, dpX, intFloor+0.22f, dpZ, 0,0,0, 0.02f, 0.38f, 0.02f);
                // Display housing
                drawCubeColored(shader, I, dpX, intFloor+0.42f, dpZ, 0,0,0,
                                0.10f, 0.06f, 0.08f, darkS, 1.0f, 4.0f, 0.06f);
                // Display screen (green digits)
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, dpX-0.052f, intFloor+0.42f, dpZ, 0,0,0,
                                0.005f, 0.04f, 0.06f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ STAFF CHAIR Ã¢â‚¬â€ ergonomic office chair with headrest Ã¢â€â‚¬Ã¢â€â‚¬
                float chX = ckX + 0.72f, chZ = az;
                // 5-star base with casters
                for (int leg = 0; leg < 5; leg++) {
                    float ang = leg * 72.0f;
                    float dx = 0.18f * sin(glm::radians(ang));
                    float dz = 0.18f * cos(glm::radians(ang));
                    // Base arm
                    drawCubeColored(shader, I, chX+dx*0.5f, intFloor+0.03f, chZ+dz*0.5f, 0,ang,0,
                                    0.03f, 0.03f, 0.18f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // Caster wheel at end of each arm
                    setCylI(darkS, 4.0f, 0.06f);
                    drawCylinder(shader, I, chX+dx, intFloor+0.025f, chZ+dz, 0,0,
                                 glm::radians(90.0f), 0.02f, 0.02f, 0.02f);
                }
                // Gas lift cylinder
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, chX, intFloor+0.16f, chZ, 0,0,0, 0.03f, 0.26f, 0.03f);
                // Gas lift outer tube (wider, chrome)
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, chX, intFloor+0.25f, chZ, 0,0,0, 0.04f, 0.14f, 0.04f);
                // Seat plate (mechanism under seat)
                drawCubeColored(shader, I, chX, intFloor+0.35f, chZ, 0,0,0,
                                0.20f, 0.03f, 0.20f, darkS, 1.0f, 4.0f, 0.06f);
                // Seat cushion (contoured Ã¢â‚¬â€ main pad + front waterfall edge)
                drawCubeColored(shader, I, chX, intFloor+0.40f, chZ, 0,0,0,
                                0.36f, 0.06f, 0.38f, seatA, 1.0f, 8.0f, 0.06f);
                // Waterfall front edge (rounded, using half-sphere slice)
                drawHalfSphere(shader, I, chX-0.16f, intFloor+0.41f, chZ, 0,0,0,
                               0.04f, 0.025f, 0.18f, seatA);
                // Backrest frame (curved metal support)
                drawCubeColored(shader, I, chX+0.18f, intFloor+0.55f, chZ, 0,0,0,
                                0.03f, 0.26f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Backrest pad (upholstered, slightly curved)
                drawCubeColored(shader, I, chX+0.20f, intFloor+0.68f, chZ, 0,0,0,
                                0.04f, 0.36f, 0.34f, seatA, 1.0f, 8.0f, 0.06f);
                // Lumbar support bulge (half-sphere on backrest)
                drawHalfSphere(shader, I, chX+0.17f, intFloor+0.62f, chZ, 180,0,0,
                               0.03f, 0.06f, 0.14f, seatA);
                // Headrest (adjustable, on top of backrest)
                drawCubeColored(shader, I, chX+0.20f, intFloor+0.92f, chZ, 0,0,0,
                                0.04f, 0.10f, 0.22f, headrst, 1.0f, 8.0f, 0.06f);
                // Headrest cushion (front face)
                drawHalfSphere(shader, I, chX+0.17f, intFloor+0.92f, chZ, 180,0,0,
                               0.02f, 0.04f, 0.10f, headrst);
                // Headrest mounting posts
                for (int hp : {-1, 1})
                    drawCubeColored(shader, I, chX+0.20f, intFloor+0.86f, chZ+hp*0.08f, 0,0,0,
                                    0.02f, 0.04f, 0.02f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Armrests (T-shaped, height-adjustable)
                for (int s : {-1, 1}) {
                    float armZ = chZ + s * 0.20f;
                    // Arm support post (vertical)
                    drawCubeColored(shader, I, chX+0.08f, intFloor+0.50f, armZ, 0,0,0,
                                    0.03f, 0.20f, 0.03f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // Arm pad (soft-touch top)
                    drawCubeColored(shader, I, chX+0.04f, intFloor+0.61f, armZ, 0,0,0,
                                    0.14f, 0.025f, 0.05f, darkS, 1.0f, 4.0f, 0.06f);
                    // Rounded arm pad top
                    drawHalfSphere(shader, I, chX+0.04f, intFloor+0.624f, armZ, 0,0,0,
                                   0.07f, 0.008f, 0.025f, darkS);
                }

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ PEN CUP + DOCUMENT HOLDER on desk Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                float acX = ckX + 0.28f, acZ = az - 0.18f;
                // Pen cup (cylinder)
                setCylI(penCup, 8.0f, 0.10f);
                drawCylinder(shader, I, acX, deskTop+0.05f, acZ, 0,0,0, 0.03f, 0.08f, 0.03f);
                // Pens sticking out (2 thin colored cylinders)
                setCylI(glm::vec3(0.10f, 0.15f, 0.70f), 4.0f, 0.05f);
                drawCylinder(shader, I, acX-0.01f, deskTop+0.10f, acZ, 0,0,0, 0.005f, 0.06f, 0.005f);
                setCylI(glm::vec3(0.70f, 0.10f, 0.10f), 4.0f, 0.05f);
                drawCylinder(shader, I, acX+0.01f, deskTop+0.09f, acZ+0.01f, 0,0,0, 0.005f, 0.05f, 0.005f);
                // Document holder / clipboard (angled stand)
                float dhX = ckX + 0.36f, dhZ = az - 0.54f;
                drawCubeColored(shader, I, dhX, deskTop+0.06f, dhZ, 0,0,0,
                                0.14f, 0.10f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader, I, dhX, deskTop+0.12f, dhZ-0.01f, 0,0,0,
                                0.12f, 0.16f, 0.02f, glm::vec3(0.94f), 1.0f, 4.0f, 0.04f);

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ COUNTER NUMBER SIGN (above each position) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                // Sign housing with backlit number
                drawCubeColored(shader, I, ckX-0.28f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.04f, 0.18f, 0.24f, signBg, 1.0f, SH_WALL, SP_WALL);
                // Chrome frame around sign
                drawCubeColored(shader, I, ckX-0.29f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.02f, 0.20f, 0.26f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Lit number face
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, ckX-0.31f, intFloor+frontH+0.62f, az, 0,0,0,
                                0.008f, 0.12f, 0.18f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Small downlight under sign illuminating counter area
                drawHalfSphere(shader, I, ckX-0.28f, intFloor+frontH+0.52f, az, 180,0,0,
                               0.04f, 0.02f, 0.04f, glm::vec3(0.95f,0.92f,0.80f));

                // Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬ CABLE MANAGEMENT GROMMET on desk Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                // Circular hole cover where cables pass through desk surface
                setCylI(darkS, 4.0f, 0.06f);
                drawCylinder(shader, I, ckX+0.20f, deskTop+0.005f, az+0.40f, 0,0,0,
                             0.03f, 0.008f, 0.03f);
                // Grommet ring
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, ckX+0.20f, deskTop+0.008f, az+0.40f, 0,0,0,
                             0.035f, 0.004f, 0.035f);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Queue barrier stanchions (belt barriers leading to counters) Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 stanchC = {0.60f, 0.58f, 0.56f};
                glm::vec3 beltBlue = {0.10f, 0.25f, 0.55f};
                float qX = ckX - 1.80f;  // queue area in front of counters
                // 4 lanes of stanchions, each with 5 posts
                for (int lane = 0; lane < 4; lane++) {
                    float lz = -8.0f + lane * 4.5f;
                    for (int post = 0; post < 5; post++) {
                        float px = qX - post * 0.90f;
                        // Stanchion post
                        setCylI(stanchC, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, px, intFloor+0.42f, lz, 0,0,0, 0.05f, 0.80f, 0.05f);
                        // Base disc
                        drawCubeColored(shader, I, px, intFloor+0.03f, lz, 0,0,0,
                                        0.24f, 0.04f, 0.24f, stanchC, 1.0f, SH_STEEL, SP_STEEL);
                        // Top cap
                        drawHalfSphere(shader, I, px, intFloor+0.84f, lz, 0,0,0,
                                       0.06f, 0.04f, 0.06f, stanchC);
                        // Belt between posts
                        if (post < 4)
                            drawCubeColored(shader, I, px-0.45f, intFloor+0.72f, lz, 0,0,0,
                                            0.90f, 0.04f, 0.02f, beltBlue, 1.0f, 4.0f, 0.05f);
                    }
                }
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Overhead departure board (FIDS - Flight Info Display) Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float bdX = ckX - 0.70f;
                float bdY = yTop - 1.20f;
                // Suspension cables
                setCylI(sfram, SH_STEEL, SP_STEEL);
                for (float hz : {-8.0f, -4.0f, 0.0f, 4.0f, 8.0f}) {
                    drawCylinder(shader, I, bdX, yTop-0.55f, hz, 0,0,0, 0.03f, 1.10f, 0.03f);
                }
                // Board housing
                drawCubeColored(shader, I, bdX, bdY, ckZ0, 0,0,0,
                                0.12f, 0.80f, 18.0f, darkS, 1.0f, 4.0f, 0.06f);
                // Screen face
                shader.setVec3("material.emissive", scrBl * 0.55f);
                drawCubeColored(shader, I, bdX-0.07f, bdY, ckZ0, 0,0,0,
                                0.03f, 0.65f, 17.5f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // "DEPARTURES" title strip at top
                drawCubeColored(shader, I, bdX-0.07f, bdY+0.36f, ckZ0, 0,0,0,
                                0.04f, 0.06f, 17.5f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.60f);
                drawCubeColored(shader, I, bdX-0.09f, bdY+0.36f, ckZ0, 0,0,0,
                                0.02f, 0.04f, 4.0f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Self-service check-in kiosks (6, in a row) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float kx2 = zoneSecX + 1.40f;
                float kzA[6] = {-9.0f, -6.0f, -3.0f, 3.0f, 6.0f, 9.0f};
                for (int k = 0; k < 6; k++) {
                    float kz2 = kzA[k];
                    // Kiosk pedestal (cylindrical)
                    setCylI(sfram, SH_STEEL, SP_STEEL);
                    drawCylinder(shader, I, kx2, intFloor+0.28f, kz2, 0,0,0, 0.18f, 0.50f, 0.18f);
                    // Base plate
                    drawCubeColored(shader, I, kx2, intFloor+0.03f, kz2, 0,0,0,
                                    0.36f, 0.04f, 0.36f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // Kiosk body (angled screen housing)
                    drawCubeColored(shader, I, kx2, intFloor+1.20f, kz2, 0,0,0,
                                    0.24f, 1.34f, 0.30f, darkS, 1.0f, 4.0f, 0.06f);
                    // Touchscreen (angled)
                    shader.setVec3("material.emissive", scrBl * 0.45f);
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+1.30f, kz2, 0,0,0,
                                    0.04f, 0.50f, 0.24f, scrBl, 1.0f, 4.0f, 0.05f);
                    shader.setVec3("material.emissive", glm::vec3(0.0f));
                    // Card reader slot
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.90f, kz2, 0,0,0,
                                    0.06f, 0.08f, 0.14f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // Boarding pass printer slot
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.72f, kz2, 0,0,0,
                                    0.06f, 0.04f, 0.18f, darkS, 1.0f, 4.0f, 0.05f);
                    // Luggage tag output
                    drawCubeColored(shader, I, kx2-0.13f, intFloor+0.62f, kz2, 0,0,0,
                                    0.06f, 0.04f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                }
            }

            // (Washroom moved to Zone 3)
        }

        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        // ZONE 3 Ã¢â‚¬â€ ARRIVALS (x: zoneLobX -> bodyBX)
        // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
        {
            // Ã¢â€â‚¬Ã¢â€â‚¬ Circular information desk (hexagonal approximation) Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float infoX = zoneLobX + 0.80f;
                float infoH = 0.90f;
                glm::vec3 infoDsk = {0.70f, 0.68f, 0.65f};
                // Hexagonal counter segments (6 sides)
                float infoR = 0.80f;
                for (int seg = 0; seg < 6; seg++) {
                    float a1 = seg * 60.0f;
                    float dx = infoR * 0.86f * sin(glm::radians(a1));
                    float dz2 = infoR * 0.86f * cos(glm::radians(a1));
                    drawCubeColored(shader, I, infoX+dx, intFloor+infoH*0.5f, cz+dz2, 0,a1,0,
                                    0.08f, infoH, infoR*0.95f, infoDsk, 1.0f, SH_WALL, SP_WALL);
                }
                // Countertop disc
                drawCubeColored(shader, I, infoX, intFloor+infoH+0.03f, cz, 0,0,0,
                                infoR*2.0f, 0.05f, infoR*2.0f, marb, 1.0f, 16.0f, 0.22f);
                // Monitor + keyboard on desk
                drawCubeColored(shader, I, infoX+0.20f, intFloor+infoH+0.24f, cz, 0,0,0,
                                0.06f, 0.30f, 0.38f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.40f);
                drawCubeColored(shader, I, infoX+0.24f, intFloor+infoH+0.24f, cz, 0,0,0,
                                0.03f, 0.24f, 0.32f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                drawCubeColored(shader, I, infoX, intFloor+infoH+0.04f, cz+0.30f, 0,0,0,
                                0.22f, 0.02f, 0.14f, darkS, 1.0f, 4.0f, 0.05f);
                // Brochure rack beside desk
                drawCubeColored(shader, I, infoX-0.60f, intFloor+0.72f, cz+1.00f, 0,0,0,
                                0.30f, 1.40f, 0.20f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                for (int sh = 0; sh < 5; sh++)
                    drawCubeColored(shader, I, infoX-0.60f, intFloor+0.20f+sh*0.28f, cz+1.00f, 0,0,0,
                                    0.26f, 0.03f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Overhead "INFORMATION" sign
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, infoX, intFloor+2.20f, cz, 0,0,0, 0.04f, 2.60f, 0.04f);
                drawCubeColored(shader, I, infoX, intFloor+3.10f, cz, 0,0,0,
                                0.06f, 0.50f, 1.60f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.50f);
                drawCubeColored(shader, I, infoX-0.04f, intFloor+3.10f, cz, 0,0,0,
                                0.03f, 0.35f, 1.40f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Staff chair inside desk
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, infoX+0.10f, intFloor+0.26f, cz+0.10f, 0,0,0, 0.04f, 0.46f, 0.04f);
                drawCubeColored(shader, I, infoX+0.10f, intFloor+0.52f, cz+0.10f, 0,0,0,
                                0.30f, 0.05f, 0.30f, seatA, 1.0f, 8.0f, 0.06f);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Realistic baggage carousel (oval/racetrack shape) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float bgX = 36.00f;
                float bgH4 = 0.52f;
                float bgZC = 8.0f;
                float carL = 4.00f;  // straight section length
                float carW = 0.60f;  // belt width

                // Outer frame (racetrack: 2 straight sides + curved ends approximated by cubes)
                // Left straight section
                drawCubeColored(shader, I, bgX-carW*0.5f-0.10f, intFloor+bgH4*0.5f, bgZC, 0,0,0,
                                0.08f, bgH4, carL, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Right straight section
                drawCubeColored(shader, I, bgX+carW*0.5f+0.10f, intFloor+bgH4*0.5f, bgZC, 0,0,0,
                                0.08f, bgH4, carL, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // End curves (approximated with 4 angled cubes per end)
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
                // Belt surface (rubber conveyor)
                drawCubeColored(shader, I, bgX, intFloor+bgH4+0.02f, bgZC, 0,0,0,
                                carW, 0.03f, carL, beltC, 1.0f, 4.0f, 0.05f);
                // Belt end caps
                for (int end : {-1, 1}) {
                    float ez = bgZC + end * carL * 0.5f;
                    drawCubeColored(shader, I, bgX, intFloor+bgH4+0.02f, ez, 0,0,0,
                                    carW+0.20f, 0.03f, 0.30f, beltC, 1.0f, 4.0f, 0.05f);
                }
                // Inner bumper rail (chrome, slightly above belt)
                drawCubeColored(shader, I, bgX, intFloor+bgH4+0.10f, bgZC, 0,0,0,
                                carW-0.30f, 0.06f, carL-0.20f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // Baggage emergence chute (rubber flap curtain from wall)
                float chuteZ = bgZC + carL * 0.5f + 0.10f;
                drawCubeColored(shader, I, bgX, intFloor+bgH4*0.5f+0.10f, chuteZ, 0,0,0,
                                carW+0.20f, bgH4+0.20f, 0.20f, darkS, 1.0f, 4.0f, 0.06f);
                // Rubber flap strips
                for (int fl = -2; fl <= 2; fl++)
                    drawCubeColored(shader, I, bgX+fl*0.12f, intFloor+bgH4*0.5f+0.10f, chuteZ-0.12f, 0,0,0,
                                    0.02f, bgH4, 0.04f, beltC, 1.0f, 2.0f, 0.03f);
                // Carousel number sign
                drawCubeColored(shader, I, bgX, intFloor+2.60f, bgZC, 0,0,0,
                                0.06f, 0.50f, 2.60f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.50f);
                drawCubeColored(shader, I, bgX-0.04f, intFloor+2.60f, bgZC, 0,0,0,
                                0.03f, 0.35f, 2.30f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Sign suspension
                setCylI(sfram, SH_STEEL, SP_STEEL);
                drawCylinder(shader, I, bgX, intFloor+1.70f, bgZC, 0,0,0, 0.03f, 1.50f, 0.03f);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Luggage trolley bay Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 trolleyC = {0.52f, 0.54f, 0.58f};
                float tlX = 36.20f, tlZ = 3.0f;
                // Trolley rack (metal frame holding stacked trolleys)
                drawCubeColored(shader, I, tlX, intFloor+0.40f, tlZ, 0,0,0,
                                0.80f, 0.06f, 2.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // 4 nested trolleys
                for (int t = 0; t < 4; t++) {
                    float tz = tlZ - 0.90f + t * 0.55f;
                    // Trolley frame
                    drawCubeColored(shader, I, tlX, intFloor+0.30f, tz, 0,0,0,
                                    0.50f, 0.04f, 0.36f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    // Handle (vertical bar)
                    drawCubeColored(shader, I, tlX, intFloor+0.62f, tz-0.16f, 0,0,0,
                                    0.04f, 0.60f, 0.04f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    // Handle crossbar
                    drawCubeColored(shader, I, tlX, intFloor+0.92f, tz-0.16f, 0,0,0,
                                    0.36f, 0.04f, 0.04f, trolleyC, 1.0f, SH_STEEL, SP_STEEL);
                    // 4 tiny wheels
                    for (int wx : {-1, 1}) for (int wz : {-1, 1}) {
                        setCylI(darkS, 4.0f, 0.05f);
                        drawCylinder(shader, I, tlX+wx*0.18f, intFloor+0.06f, tz+wz*0.12f, 0,0,0,
                                     0.04f, 0.08f, 0.04f);
                    }
                }
                // "TROLLEYS" sign
                drawCubeColored(shader, I, tlX, intFloor+1.20f, tlZ, 0,0,0,
                                0.04f, 0.20f, 0.80f, signBg, 1.0f, SH_WALL, SP_WALL);
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Currency exchange booth Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 boothC = {0.75f, 0.72f, 0.68f};
                glm::vec3 goldTxt = {0.85f, 0.72f, 0.22f};
                float exX = 35.50f, exZ = -10.0f;
                // Booth enclosure (3 walls)
                drawCubeColored(shader, I, exX+0.40f, intFloor+1.30f, exZ, 0,0,0,
                                0.08f, 2.56f, 1.80f, boothC, 1.0f, SH_WALL, SP_WALL);
                for (int s : {-1, 1})
                    drawCubeColored(shader, I, exX, intFloor+1.30f, exZ+s*0.92f, 0,0,0,
                                    0.80f, 2.56f, 0.08f, boothC, 1.0f, SH_WALL, SP_WALL);
                // Counter
                drawCubeColored(shader, I, exX-0.10f, intFloor+0.50f, exZ, 0,0,0,
                                0.60f, 0.96f, 1.60f, cntr, 1.0f, SH_WALL, SP_WALL);
                drawCubeColored(shader, I, exX-0.10f, intFloor+1.00f, exZ, 0,0,0,
                                0.66f, 0.04f, 1.66f, marb, 1.0f, 16.0f, 0.22f);
                // Security glass above counter
                glDepthMask(GL_FALSE);
                drawCubeColored(shader, I, exX-0.10f, intFloor+1.50f, exZ, 0,0,0,
                                0.04f, 0.90f, 1.50f, glass, 0.60f, SH_GLASS, SP_GLASS);
                glDepthMask(GL_TRUE);
                // Transaction slot in glass
                drawCubeColored(shader, I, exX-0.10f, intFloor+1.10f, exZ, 0,0,0,
                                0.06f, 0.10f, 0.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                // "EXCHANGE" sign (lit)
                drawCubeColored(shader, I, exX, intFloor+2.70f, exZ, 0,0,0,
                                0.06f, 0.30f, 1.40f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", goldTxt * 0.55f);
                drawCubeColored(shader, I, exX-0.04f, intFloor+2.70f, exZ, 0,0,0,
                                0.03f, 0.20f, 1.20f, goldTxt, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // Rate display board
                drawCubeColored(shader, I, exX+0.44f, intFloor+2.00f, exZ, 0,0,0,
                                0.04f, 0.60f, 1.00f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.45f);
                drawCubeColored(shader, I, exX+0.47f, intFloor+2.00f, exZ, 0,0,0,
                                0.02f, 0.50f, 0.90f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Waiting benches (realistic, with armrests + contoured seats) Ã¢â€â‚¬Ã¢â€â‚¬
            {
                glm::vec3 benchShell = {0.22f, 0.24f, 0.28f};
                glm::vec3 benchCush  = {0.15f, 0.30f, 0.60f};
                float bchX = 36.00f;
                float bchZ4[3] = {-6.5f, -3.5f, -0.5f};
                for (int b = 0; b < 3; b++) {
                    float bz = bchZ4[b];
                    // Beam
                    drawCubeColored(shader, I, bchX, intFloor+0.36f, bz, 0,0,0,
                                    0.04f, 0.04f, 2.40f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    // 3 T-legs
                    for (float lz : {bz-0.90f, bz, bz+0.90f}) {
                        setCylI(sfram, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, bchX, intFloor+0.17f, lz, 0,0,0, 0.05f, 0.34f, 0.05f);
                        drawCubeColored(shader, I, bchX, intFloor+0.02f, lz, 0,0,0,
                                        0.16f, 0.03f, 0.08f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }
                    // 3 individual seats
                    for (int s = -1; s <= 1; s++) {
                        float sz = bz + (float)s * 0.75f;
                        // Shell
                        drawCubeColored(shader, I, bchX, intFloor+0.40f, sz, 0,0,0,
                                        0.36f, 0.04f, 0.48f, benchShell, 1.0f, 8.0f, 0.07f);
                        // Cushion
                        drawCubeColored(shader, I, bchX, intFloor+0.44f, sz, 0,0,0,
                                        0.30f, 0.03f, 0.40f, benchCush, 1.0f, 6.0f, 0.05f);
                        // Backrest
                        drawCubeColored(shader, I, bchX+0.15f, intFloor+0.68f, sz, 0,0,0,
                                        0.04f, 0.44f, 0.48f, benchShell, 1.0f, 8.0f, 0.07f);
                        drawCubeColored(shader, I, bchX+0.13f, intFloor+0.68f, sz, 0,0,0,
                                        0.03f, 0.36f, 0.40f, benchCush, 1.0f, 6.0f, 0.05f);
                        // Armrests
                        for (int ar : {-1, 1})
                            drawCubeColored(shader, I, bchX, intFloor+0.50f, sz+ar*0.26f, 0,0,0,
                                            0.24f, 0.03f, 0.03f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }
                }
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Display boards on back wall (ARRIVALS FIDS) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float dispX = bodyBX - 0.10f;
                float dispCY = GND + 2.40f;
                // Large arrivals board
                drawCubeColored(shader, I, dispX, dispCY, 7.0f, 0,0,0,
                                0.14f, 1.70f, 5.2f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrGn * 0.50f);
                drawCubeColored(shader, I, dispX-0.08f, dispCY, 7.0f, 0,0,0,
                                0.04f, 1.50f, 4.8f, scrGn, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
                // "ARRIVALS" title strip
                drawCubeColored(shader, I, dispX-0.08f, dispCY+0.82f, 7.0f, 0,0,0,
                                0.04f, 0.06f, 4.8f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.55f);
                drawCubeColored(shader, I, dispX-0.10f, dispCY+0.82f, 7.0f, 0,0,0,
                                0.02f, 0.04f, 2.0f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));

                // Advertising / welcome display
                drawCubeColored(shader, I, dispX, dispCY, -6.0f, 0,0,0,
                                0.14f, 1.70f, 6.2f, darkS, 1.0f, 4.0f, 0.06f);
                shader.setVec3("material.emissive", scrBl * 0.55f);
                drawCubeColored(shader, I, dispX-0.08f, dispCY, -6.0f, 0,0,0,
                                0.04f, 1.50f, 5.8f, scrBl, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ Meeting point marker (large pillar with clock) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            {
                float mpX = 35.50f, mpZ = 0.0f;
                setCylI(accent, 8.0f, 0.10f);
                drawCylinder(shader, I, mpX, intFloor+1.50f, mpZ, 0,0,0, 0.20f, 2.90f, 0.20f);
                // Clock face
                drawCubeColored(shader, I, mpX-0.22f, intFloor+2.70f, mpZ, 0,0,0,
                                0.04f, 0.40f, 0.40f, glm::vec3(0.95f), 1.0f, 16.0f, 0.30f);
                // Clock frame
                drawCubeColored(shader, I, mpX-0.23f, intFloor+2.70f, mpZ, 0,0,0,
                                0.03f, 0.44f, 0.44f, darkS, 1.0f, 4.0f, 0.06f);
                // Clock hands (minute + hour)
                drawCubeColored(shader, I, mpX-0.25f, intFloor+2.80f, mpZ, 0,0,0,
                                0.02f, 0.16f, 0.02f, darkS, 1.0f, 4.0f, 0.06f);
                drawCubeColored(shader, I, mpX-0.25f, intFloor+2.72f, mpZ+0.04f, 0,0,0,
                                0.02f, 0.02f, 0.10f, darkS, 1.0f, 4.0f, 0.06f);
                // "MEETING POINT" sign
                drawCubeColored(shader, I, mpX, intFloor+3.10f, mpZ, 0,0,0,
                                0.04f, 0.22f, 1.00f, signBg, 1.0f, SH_WALL, SP_WALL);
                shader.setVec3("material.emissive", signFg * 0.45f);
                drawCubeColored(shader, I, mpX-0.03f, intFloor+3.10f, mpZ, 0,0,0,
                                0.02f, 0.14f, 0.80f, signFg, 1.0f, 4.0f, 0.05f);
                shader.setVec3("material.emissive", glm::vec3(0.0f));
            }

            // Ã¢â€â‚¬Ã¢â€â‚¬ WASHROOM BLOCK (Zone 3, +Z side, split Men / Women) Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
            // Occupies full X width of Zone 3, Z: 10.50 Ã¢â€ â€™ 14.50
            // Layout per half: front wall with door Ã¢â€ â€™ open sink/mirror area Ã¢â€ â€™ stall partition Ã¢â€ â€™ stalls at back wall
            {
                float wrZ0 = 10.50f, wrZ1 = intZmax;  // Z boundaries
                float wrX0 = zoneLobX + 0.20f;         // 32.20
                float wrX1 = bodyBX - 0.20f;            // 40.04
                float wrXmid = (wrX0 + wrX1) * 0.5f;   // divider between men/women
                float wrH = bH - 0.60f;                 // wall height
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
                // Must use real basin texture; txPorce matches wc wall marble and looks "wrong" if load failed
                unsigned int txBasin  = (texBasin != 0u) ? texBasin : texMarble;
                unsigned int txChr    = (texWcChrome != 0u) ? texWcChrome : texFuselage;

                // Ã¢â€â‚¬Ã¢â€â‚¬ Shared outer walls Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                // Back wall (against exterior +Z wall)
                drawCubeTextured(shader, I, (wrX0+wrX1)*0.5f, wrCY, wrZ1-0.08f, 0,0,0,
                                 wrX1-wrX0, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrX1-wrX0) * 0.5f, wrH * 0.5f));
                // Left side wall (at wrX0)
                drawCubeTextured(shader, I, wrX0+0.07f, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));
                // Right side wall (at wrX1)
                drawCubeTextured(shader, I, wrX1-0.07f, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));
                // Centre dividing wall between men/women (full height)
                drawCubeTextured(shader, I, wrXmid, wrCY, (wrZ0+wrZ1)*0.5f, 0,0,0,
                                 0.14f, wrH, wrZ1-wrZ0, txWallWC, wcWallTint, 2, SH_WALL,
                                 glm::vec2((wrZ1-wrZ0) * 0.5f, wrH * 0.5f));

                // Ã¢â€â‚¬Ã¢â€â‚¬ Front wall with door openings Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                // Each half gets one door centered in its X range
                float halfW = (wrXmid - wrX0) - 0.14f;  // usable half width
                float menCX = (wrX0 + wrXmid) * 0.5f;    // men's center X
                float womCX = (wrXmid + wrX1) * 0.5f;    // women's center X

                for (int half = 0; half < 2; half++) {
                    float hCX = (half == 0) ? menCX : womCX;
                    float hX0 = (half == 0) ? wrX0 + 0.14f : wrXmid + 0.07f;
                    float hX1 = (half == 0) ? wrXmid - 0.07f : wrX1 - 0.14f;
                    float hW = hX1 - hX0;
                    glm::vec3 signCol = (half == 0) ? wcBlue : wcPink;

                    // Front wall Ã¢â‚¬â€ left panel (from hX0 to door left edge)
                    float doorL = hCX - doorW * 0.5f;
                    float doorR = hCX + doorW * 0.5f;
                    float lpW2 = doorL - hX0;
                    if (lpW2 > 0.05f)
                        drawCubeTextured(shader, I, hX0+lpW2*0.5f, wrCY, wrZ0+0.07f, 0,0,0,
                                         lpW2, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(lpW2 * 0.5f, wrH * 0.5f));
                    // Front wall Ã¢â‚¬â€ right panel
                    float rpW2 = hX1 - doorR;
                    if (rpW2 > 0.05f)
                        drawCubeTextured(shader, I, doorR+rpW2*0.5f, wrCY, wrZ0+0.07f, 0,0,0,
                                         rpW2, wrH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(rpW2 * 0.5f, wrH * 0.5f));
                    // Front wall Ã¢â‚¬â€ header above door
                    float hdH = wrH - doorH;
                    drawCubeTextured(shader, I, hCX, intFloor+doorH+hdH*0.5f, wrZ0+0.07f, 0,0,0,
                                     doorW, hdH, 0.14f, txWallWC, wcWallTint, 2, SH_WALL,
                                     glm::vec2(doorW * 0.5f, hdH * 0.5f));
                    // Door frame (chrome jambs + header)
                    for (int side : {-1, 1})
                        drawCubeColored(shader, I, hCX+side*doorW*0.5f, intFloor+doorH*0.5f, wrZ0+0.07f, 0,0,0,
                                        0.08f, doorH, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, hCX, intFloor+doorH+0.04f, wrZ0+0.07f, 0,0,0,
                                    doorW+0.10f, 0.07f, 0.16f, sfram, 1.0f, SH_STEEL, SP_STEEL);

                    // WC sign — men.jpg / women.jpg face the approach (corridor / -Z); rotY=180 flips cube +Z to -Z
                    {
                        unsigned int signFace = (half == 0) ? texWcSignMen : texWcSignWomen;
                        float sY = intFloor + doorH + 0.40f;
                        float sZ = wrZ0 - 0.06f;
                        // Steel frame behind the sign panel
                        drawCubeColored(shader, I, hCX, sY, sZ, 0,180,0,
                                        0.62f, 0.48f, 0.05f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                        if (signFace != 0u) {
                            // Textured sign panel: offset 0.03 in front of frame so it is not occluded
                            drawCubeTextured(shader, I, hCX, sY, sZ - 0.030f, 0,180,0,
                                             0.54f, 0.40f, 0.01f, signFace, signCol, 1, SH_WALL,
                                             glm::vec2(1.0f, 1.0f));
                        } else {
                            // Fallback: coloured panel (blue=men, pink=women) with emissive glow
                            shader.setVec3("material.emissive", signCol * 0.55f);
                            drawCubeColored(shader, I, hCX, sY, sZ - 0.030f, 0,180,0,
                                            0.54f, 0.40f, 0.01f, signCol, 1.0f, 4.0f, 0.05f);
                            shader.setVec3("material.emissive", glm::vec3(0.0f));
                        }
                    }

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Floor tiles Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
                    {
                        float fW = hW - 0.10f, fD = wrZ1 - wrZ0 - 0.20f;
                        drawCubeTextured(shader, I, hCX, intFloor + 0.01f, (wrZ0 + wrZ1) * 0.5f, 0,0,0,
                                         fW, 0.01f, fD, txFlWC, tilWC, 2, 32.0f,
                                         glm::vec2(fW * 0.35f, fD * 0.35f));
                    }

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Interior layout: sinks near front, stalls at back Ã¢â€â‚¬Ã¢â€â‚¬
                    // Stall partition wall (separates sink area from stall area)
                    // Stalls occupy back portion: Z from wrZ1-2.0 to wrZ1-0.14
                    float stallZstart = wrZ1 - 2.20f;  // stall partition Z
                    float stallDepth = wrZ1 - 0.14f - stallZstart;  // ~2.06

                    // Stall partition wall (with door gaps for each stall)
                    // 3 stalls per half, each ~hW/3 wide
                    int nStalls = 3;
                    float stallW2 = (hW - 0.20f) / (float)nStalls;

                    // Solid partition above doors — Z only on STALL side of plane (Z ≥ stallZstart).
                    // If centered on stallZstart with ±depth, sink-side half sat in front of the door from inside stall.
                    // {
                    //     const float bulkY0 = 2.28f;
                    //     float upH = wrH - bulkY0 + 0.22f;
                    //     const float bulkZHalf = 0.045f;
                    //     drawCubeTextured(shader, I, hCX, intFloor + bulkY0, stallZstart + bulkZHalf, 0,0,0,
                    //                      hW - 0.10f, upH, bulkZHalf * 2.0f, txWallWC, wcWallTint, 2, SH_WALL,
                    //                      glm::vec2((hW - 0.10f) * 0.5f, upH * 0.5f));
                    // }

                    // Stall partition segments between stall doors (full jamb height)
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
                    // Jambs + lintel on SINK side only (Z < stallZstart). On stall side they sat at +Z in front of the
                    // door when viewed from inside the cubicle (depth sort hid wood behind tile).
                    const float zFrame = stallZstart - 0.088f;
                    const float jambDepthZ = 0.086f;
                    // Door straddles partition slightly so wood is in front of bulkhead from inside and still visible from sink aisle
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

                        // Door frame jambs + lintel (sink corridor side only — same Z band)
                        drawCubeTextured(shader, I, stallL + jambTh * 0.5f, jambCY, zFrame, 0,0,0,
                                         jambTh, jambH, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(0.5f, jambH * 0.5f));
                        drawCubeTextured(shader, I, stallR - jambTh * 0.5f, jambCY, zFrame, 0,0,0,
                                         jambTh, jambH, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(0.5f, jambH * 0.5f));
                        drawCubeTextured(shader, I, stCX, (doorY1 + headY1) * 0.5f, zFrame, 0,0,0,
                                         stallW2, headY1 - doorY1, jambDepthZ, txWallWC, wcWallTint, 2, SH_WALL,
                                         glm::vec2(stallW2 * 0.5f, (headY1 - doorY1) * 0.5f));

                        // Stall door slab — door.jpg wood, ~2 m clear height
                        float doorHpan = doorY1 - doorY0 - 0.06f;
                        float doorYc = doorY0 + 0.03f + doorHpan * 0.5f;
                        drawCubeTextured(shader, I, stCX, doorYc, doorZCenter, 0,0,0,
                                         openW - 0.03f, doorHpan, doorThickZ, txDoorW,
                                         glm::vec3(0.62f, 0.52f, 0.40f), 2, 14.0f,
                                         glm::vec2(0.85f, doorHpan * 0.48f));
                        // Hardware on sink-facing side of door (more -Z than door center)
                        float zHard = doorZCenter - doorThickZ * 0.5f - 0.012f;
                        drawCubeTextured(shader, I, stCX + openW * 0.38f, doorYc + doorHpan * 0.02f, zHard,
                                         0,0,0, 0.055f, 0.028f, 0.018f, txChr, chrTint, 2, 96.0f,
                                         glm::vec2(0.4f, 0.4f));
                        drawCubeTextured(shader, I, stCX + openW * 0.44f, doorYc + doorHpan * 0.02f, zHard - 0.008f,
                                         0,0,0, 0.09f, 0.012f, 0.012f, txChr, chrTint, 2, 96.0f,
                                         glm::vec2(1.8f, 0.15f));
                        // Occupancy indicator
                        drawCubeColored(shader, I, stCX + openW * 0.38f, doorYc + doorHpan * 0.18f, zHard - 0.008f, 0,0,0,
                                        0.022f, 0.022f, 0.012f, glm::vec3(0.75f, 0.72f, 0.70f), 1.0f, 48.0f, 0.35f);

                        // Toilet: elongated vitreous china bowl
                        drawCylinderTextured(shader, I, stCX, intFloor + 0.16f, stallMidZ + 0.32f, 0,0,0,
                                             0.30f, 0.22f, 0.34f, txPorce, porcTint, 2, 56.0f,
                                             glm::vec2(1.5f, 0.85f));
                        drawCylinderTextured(shader, I, stCX, intFloor + 0.29f, stallMidZ + 0.32f, 0,0,0,
                                             0.34f, 0.14f, 0.40f, txPorce, porcTint, 2, 56.0f,
                                             glm::vec2(1.7f, 0.55f));
                        // Bowl opening (shadow / water plane)
                        drawCylinderTextured(shader, I, stCX, intFloor + 0.405f, stallMidZ + 0.32f, 0,0,0,
                                             0.22f, 0.025f, 0.20f, txPorce, glm::vec3(0.72f, 0.78f, 0.82f), 2, 24.0f,
                                             glm::vec2(1.0f, 0.45f));
                    }

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Sink area (between front door and stall partition) Ã¢â€â‚¬Ã¢â€â‚¬
                    // Sink counter along the divider wall (centre wall side)
                    float sinkWallX = (half == 0) ? wrXmid - 0.10f : wrXmid + 0.10f;
                    float sinkDir = (half == 0) ? -1.0f : 1.0f;  // which side of wall sinks face
                    float sinkZ2 = (wrZ0 + stallZstart) * 0.5f;  // centered in sink area
                    float sinkLen = stallZstart - wrZ0 - 0.60f;   // length along Z

                    // Counter body (against divider wall)
                    drawCubeTextured(shader, I, sinkWallX - sinkDir * 0.28f, intFloor + 0.44f, sinkZ2, 0,0,0,
                                     0.50f, 0.80f, sinkLen, texA, glm::vec3(1.0f), 2, SH_WALL,
                                     glm::vec2(0.55f, sinkLen * 0.4f));

                    const float sinkCX = sinkWallX - sinkDir * 0.28f;
                    // Marble slab (cube) under the basins — full countertop
                    const float slabY = intFloor + 0.86f;
                    drawCubeTextured(shader, I, sinkCX, slabY, sinkZ2, 0,0,0,
                                     0.54f, 0.04f, sinkLen + 0.06f, texMarble, marb, 2, 16.0f,
                                     glm::vec2((sinkLen + 0.06f) * 0.5f, 0.5f));

                    // Two open-top boxes side by side (along Z); top open. Floor = full basin.jpg once (flat quad).
                    // Walls = thin boxes (wt thick) so they read as 3D, not single planes; texScale.y small → mostly
                    // bottom band of basin.jpg stretched up the wall (tune second component to taste).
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
                        // Four walls (solid thickness wt) — same layout as before flat-quad experiment.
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
                        // Faucet post
                        setCylI(sfram, SH_STEEL, SP_STEEL);
                        drawCylinder(shader, I, sinkWallX-sinkDir*0.10f, intFloor+1.02f, skZ, 0,0,0,
                                     0.03f, 0.28f, 0.03f);
                        // Faucet spout
                        drawCubeColored(shader, I, sinkWallX-sinkDir*0.22f, intFloor+1.18f, skZ, 0,0,0,
                                        0.22f, 0.04f, 0.04f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                        // Soap dispenser (wall-mounted above counter)
                        drawCubeColored(shader, I, sinkWallX-sinkDir*0.02f, intFloor+1.06f, skZ+0.18f, 0,0,0,
                                        0.06f, 0.12f, 0.06f, glm::vec3(0.85f), 1.0f, 8.0f, 0.10f);
                    }

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Mirrors above sinks (on divider wall) Ã¢â€â‚¬Ã¢â€â‚¬
                    for (int sk : {-1, 1}) {
                        float skZ = sinkZ2 + sk * (sinkLen * 0.25f);
                        float mirX = sinkWallX - sinkDir * 0.02f;
                        drawCubeColored(shader, I, mirX, intFloor+1.40f, skZ, 0,0,0,
                                        0.03f, 0.50f, 0.40f, glass, 0.85f, 128.0f, 0.95f);
                        // Mirror chrome frame
                        drawCubeColored(shader, I, mirX, intFloor+1.40f, skZ, 0,0,0,
                                        0.02f, 0.54f, 0.44f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    }

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Hand dryer (wall-mounted, on outer side wall) Ã¢â€â‚¬Ã¢â€â‚¬
                    float dryerX = (half == 0) ? hX0 + 0.20f : hX1 - 0.20f;
                    drawCubeColored(shader, I, dryerX, intFloor+1.10f, sinkZ2, 0,0,0,
                                    0.12f, 0.20f, 0.18f, sfram, 1.0f, SH_STEEL, SP_STEEL);
                    drawCubeColored(shader, I, dryerX, intFloor+1.02f, sinkZ2, 0,0,0,
                                    0.04f, 0.04f, 0.12f, darkS, 1.0f, 4.0f, 0.06f);

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Paper towel dispenser (on outer wall, near dryer) Ã¢â€â‚¬Ã¢â€â‚¬
                    drawCubeColored(shader, I, dryerX, intFloor+1.10f, sinkZ2+0.40f, 0,0,0,
                                    0.10f, 0.24f, 0.20f, glm::vec3(0.85f), 1.0f, 8.0f, 0.08f);
                    drawCubeColored(shader, I, dryerX, intFloor+1.00f, sinkZ2+0.40f, 0,0,0,
                                    0.08f, 0.04f, 0.16f, darkS, 1.0f, 4.0f, 0.06f);

                    // Ã¢â€â‚¬Ã¢â€â‚¬ Trash bin near door Ã¢â€â‚¬Ã¢â€â‚¬
                    float binX = hCX + 0.80f;
                    setCylI(glm::vec3(0.35f,0.36f,0.38f), 8.0f, 0.12f);
                    drawCylinder(shader, I, binX, intFloor+0.28f, wrZ0+0.30f, 0,0,0,
                                 0.16f, 0.52f, 0.16f);
                    drawHalfSphere(shader, I, binX, intFloor+0.55f, wrZ0+0.30f, 0,0,0,
                                   0.18f, 0.06f, 0.18f, glm::vec3(0.30f,0.32f,0.34f));
                }
            }
        }

        // Ceiling pendants — restaurant Edison style: canopy flush to ceiling slab underside,
        // continuous cord + metal socket, visible filament, translucent textured glass globe.
        // Ceiling draw: center Y = GND+bH-0.10, half-height 0.09 → underside Y = GND+bH-0.19.
        {
            glm::vec3 plPos[NR_TERMINAL_INTERIOR_POINT_LIGHTS];
            airportFillTerminalInteriorPointLightPositions(plPos);
            // Slab underside = GND+bH-0.19; nudge canopy slightly up to close ceiling seam.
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
            glm::vec3 roseTint(0.97f, 0.95f, 0.91f);   // warm matte paint over plaster albedo
            glm::vec3 sockTint(0.82f, 0.78f, 0.70f);   // warm gunmetal / aged brass read on plate metal
            glm::vec3 cordTint(0.42f, 0.38f, 0.34f);   // dark textile over leather weave
            glm::vec3 hotCore(1.0f, 0.96f, 0.82f);
            unsigned int texRose   = (texPendantCanopy != 0u) ? texPendantCanopy : texCeil;
            unsigned int texCordTx = (texPendantCord   != 0u) ? texPendantCord   : texWall2;
            unsigned int texSockTx = (texPendantSocket != 0u) ? texPendantSocket : texFuselage;

            for (int li = 0; li < NR_TERMINAL_INTERIOR_POINT_LIGHTS; li++) {
                float px = plPos[li].x, pz = plPos[li].z;
                float pyBulb = plPos[li].y;

                float yCanopyCenter = yCeilUnderside + canopyEmbed - hCanopy * 0.5f;
                float yCanopyBottom = yCanopyCenter - hCanopy * 0.5f;
                // Socket bottom flush with globe top (createCylinderTex radius 0.5 → ×2 on XZ).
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

    // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
    // DEFERRED GLASS PASS
    // All facade glass is rendered HERE Ã¢â‚¬â€ after every opaque interior element Ã¢â‚¬â€
    // so alpha-blending goes ON TOP of furniture/counters, producing a visible
    // glass tint on objects seen through windows.
    // glDepthMask(GL_FALSE): glass does not clobber the depth buffer, so planes
    // (drawn after drawAirport in main.cpp) still pass the depth test from inside.
    // glPolygonOffset on reveals prevents z-fighting with adjacent pier faces.
    // Ã¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢ÂÃ¢â€¢Â
    // -- Front facade (airside fX): single centered door at z=0, width=1.8 --
    // Replaces the two separate isDoor window positions (-1.0, +1.0) with one door.
    {
        float fDoorW  = 1.80f;
        float doorH   = yH0 - yDoor;
        float doorCY  = (yDoor + yH0) * 0.5f;
        float jt      = 0.06f;
        float dXf     = fX - 0.03f;  // protrude slightly outside airside wall
        glm::vec3 ffrm = {0.13f, 0.13f, 0.16f};
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(4.0f, 8.0f);
        // Left jamb
        drawCubeColored(shader, I, dXf, doorCY, cz - fDoorW*0.5f - jt*0.5f, 0,0,0,
                        WT+0.06f, doorH+0.12f, jt+0.02f, ffrm, 1.0f, 16.0f, 0.35f);
        // Right jamb
        drawCubeColored(shader, I, dXf, doorCY, cz + fDoorW*0.5f + jt*0.5f, 0,0,0,
                        WT+0.06f, doorH+0.12f, jt+0.02f, ffrm, 1.0f, 16.0f, 0.35f);
        // Header
        drawCubeColored(shader, I, dXf, yH0 + jt*0.5f, cz, 0,0,0,
                        WT+0.06f, jt+0.02f, fDoorW + (jt+0.02f)*2.0f, ffrm, 1.0f, 16.0f, 0.35f);
        // Floor threshold
        drawCubeColored(shader, I, dXf, GND + 0.015f, cz, 0,0,0,
                        WT+0.06f, 0.04f, fDoorW + jt*2.0f, ffrm, 1.0f, 16.0f, 0.35f);
        glDisable(GL_POLYGON_OFFSET_FILL);
        // Glass door leaves
        float lW2f = fDoorW * 0.5f - 0.08f;
        glDepthMask(GL_FALSE);
        for (int lf : {-1, 1}) {
            float lfZ = cz + lf * (lW2f * 0.5f + 0.05f);
            drawCubeColored(shader, I, dXf, yDoor + doorH*0.5f, lfZ, 0,0,0,
                            0.05f, doorH - 0.07f, lW2f, glass, 0.68f, SH_GLASS, SP_GLASS);
        }
        glDepthMask(GL_TRUE);
    }

    glDepthMask(GL_FALSE);

    //Ã¢â€â‚¬Ã¢â€â‚¬ Front facade glass (12 cols Ãƒâ€” 3 rows, glass narrowed by 0.06 m to clear piers) Ã¢â€â‚¬Ã¢â€â‚¬
    for (int c = 0; c < NW; c++) {
        bool door = isDoor[c];
        for (int r = 0; r < 3; r++) {
            // Twin columns at z=±1: GF is the gate opening; floors 1–2 are normal curtain glazing.
            if (door && r == 0) continue;
            glassPane(fX, +1.0f, rowY[r], winZ[c], WIN_H, WIN_W - 0.06f);
        }
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Back facade glass (same 12 winZ[] columns Ã¢â‚¬â€ aligned with piers) Ã¢â€â‚¬Ã¢â€â‚¬
    {
        float bkDoorW = 1.80f;
        float bkDoorZ[1] = {0.0f};  // only middle door remains
        for (int c = 0; c < NW; c++) {
            float wz = winZ[c];
            bool doorCol = false;
            for (int d = 0; d < 1; d++)
                if (fabs(wz - bkDoorZ[d]) < bkDoorW * 0.5f + 0.2f) doorCol = true;
            for (int r = 0; r < 3; r++) {
                // Door bay (z ~ ±1): only GF is the actual door; upper floors are normal windows.
                if (doorCol && r == 0) continue;
                glassPane(bkX, -1.0f, rowY[r], wz, WIN_H, WIN_W - 0.06f);
            }
        }
    }

    // Ã¢â€â‚¬Ã¢â€â‚¬ Side facade glass (both sides, all 3 floors) Ã¢â€â‚¬Ã¢â€â‚¬
    // Opening width computed from actual pier geometry; margin 0.06 m keeps
    // the reveal strips clear of pier faces (z-fighting fix).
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
                // 6 cm margin from pier face Ã¢â€ â€™ reveal centre sits 4 cm clear of pier
                float openL = lPierCX + lHW + 0.06f;
                float openR = rPierCX - rHW - 0.06f;
                float gxx   = (openL + openR) * 0.5f;
                float gWW   = openR - openL;
                float rt    = 0.04f;
                // rfZ 7 cm inside wall face Ã¢â‚¬â€ no z-fight with exterior pier surface
                float rfZ   = faceZ2 + inZ2 * 0.07f;

                // Glass pane (depth mask already off)
                drawCubeColored(shader, I, gxx, cY2, faceZ2 + inZ2 * WT * 0.5f, 0,0,0,
                                gWW, h, WT * 0.70f, glass, 0.84f, SH_GLASS, SP_GLASS);

                // Frame reveals only Ã¢â‚¬â€ no sill (sill z-fights with spandrel face).
                glDepthMask(GL_TRUE);
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(4.0f, 8.0f);  // stronger offset Ã¢â€ â€™ less flicker on reveals
                drawCubeColored(shader, I, gxx,                   cY2+h*0.5f+rt*0.5f, rfZ, 0,0,0,
                                gWW+rt, rt, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx,                   cY2-h*0.5f-rt*0.5f, rfZ, 0,0,0,
                                gWW+rt, rt, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx-gWW*0.5f-rt*0.5f, cY2,                rfZ, 0,0,0,
                                rt, h, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                drawCubeColored(shader, I, gxx+gWW*0.5f+rt*0.5f, cY2,                rfZ, 0,0,0,
                                rt, h, 0.06f, gframe, 1.0f, SH_FRAME, SP_FRAME);
                glDisable(GL_POLYGON_OFFSET_FILL);
                glDepthMask(GL_FALSE);  // back to glass mode for next pane
            }
        }
    }

    glDepthMask(GL_TRUE);  // restore after entire glass pass
}

// ─── Control Tower v3 ────────────────────────────────────────────────────────
//  Narrow shaft (1.8 m) rises straight from the ground.
//  Glass +X face lets you see the lift cab moving inside.
//  Ground door (-X face, GND level) — press J to call lift, enter, press K to go up.
//  Wide observation cab (7 m) wraps around the shaft column — very spacious.
//  Cab exit door (-X shaft face inside the cab) — opens when lift arrives (K key).
// ─────────────────────────────────────────────────────────────────────────────
void drawControlTower(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    // Textured tower — same palette as terminal (wall / wall2 / floor / ceil / marble / door / metal / corrugated)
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

    const float shaftW  = 1.80f;            // narrow — lift only
    const float shaftH  = 12.00f;           // 12 m above GND
    const float flareY  = GND + shaftH;     // 11.5
    const float cabBot  = flareY + 0.70f;   // 12.2
    const float cabH    = 3.00f;            // spacious cab
    const float cabW    = 7.00f;            // wide cab
    const float cabTop2 = cabBot + cabH;    // 15.2
    const float deckY   = cabTop2 + 0.60f; // 15.8
    const float antBase = deckY  + 0.60f;  // 16.4

    // ── 0. FOUNDATION ─────────────────────────────────────────────────────────
    drawCubeTextured(shader, I, tx, GND + 0.15f, tz, 0, 0, 0,
                     3.0f, 0.30f, 3.0f, txCTFloor, floorTint, 2, SH_WALL,
                     glm::vec2(1.2f, 1.2f));

    // ── 1. LIFT SHAFT (1.8 m x 1.8 m, GND to flareY) ─────────────────────────
    // -X wall: terminal-style accent brick (wall.jpg); ±Z: white brick (wall_2)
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
    // +X face: GLASS — elevator cab visible from outside
    glDepthMask(GL_FALSE);
    drawCubeColored(shader,I, tx+shaftW*0.5f-WT*0.5f, sCY, tz, 0,0,0,
                    WT, shaftH, shaftW, glass,0.55f,SH_GLASS,SP_GLASS);
    glDepthMask(GL_TRUE);
    // Shaft column inside cab only ABOVE floor slab (floor ring has hole — see section 5)
    const float floorSlabT = 0.22f;
    const float cabFloorTop = cabBot + floorSlabT;
    const float ceilSlabT   = 0.22f;
    const float cabCeilBot  = cabTop2 - ceilSlabT;
    float shaftColH = cabCeilBot - cabFloorTop;
    if (shaftColH > 0.01f)
        drawCubeTextured(shader, I, tx, cabFloorTop + shaftColH * 0.5f, tz, 0, 0, 0,
                         shaftW, shaftColH, shaftW, txCTMarble, marbTower, 2, SH_STEEL,
                         glm::vec2(0.55f, shaftColH * 0.18f));

    // ── 2. GROUND DOOR (enter lift here — J key) ──────────────────────────────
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
        drawCubeColored(shader,I,dFX-0.02f,GND+1.20f,tz+0.58f,0,0,0,
                        0.04f,0.24f,0.20f, dark,1.0f,SH_DARK,SP_DARK);
    }

    // ── 3. LIFT CAB — full car inside shaft (not just sliding doors) ──────────
    {
        // Interior clear ≈ shaftW - 2*WT; car sits inside with small clearance
        const float lcH = 2.14f;
        const float lcW = shaftW - 2.0f*WT - 0.14f;  // ~1.14 m deep (X)
        const float lcD = shaftW - 2.0f*WT - 0.14f;  // ~1.14 m wide (Z)
        glm::vec3 carWall = {0.55f,0.56f,0.58f};
        glm::vec3 carTrim = {0.42f,0.44f,0.48f};
        float carCY = liftY + lcH * 0.5f;
        // Car shell (hollow look: main volume + darker ceiling strip)
        drawCubeTextured(shader, I, tx + 0.04f, carCY, tz, 0, 0, 0, lcW, lcH, lcD, txCTW2, carWall, 2, SH_WALL,
                         glm::vec2(lcW * 0.9f, lcH * 0.55f));
        drawCubeTextured(shader, I, tx + 0.04f, liftY + lcH - 0.05f, tz, 0, 0, 0, lcW - 0.08f, 0.08f, lcD - 0.08f,
                         txCTCeil, carTrim, 2, SH_DARK, glm::vec2((lcW - 0.08f) * 0.5f, 0.35f));
        drawCubeTextured(shader, I, tx + 0.04f, liftY + 0.05f, tz, 0, 0, 0, lcW - 0.06f, 0.08f, lcD - 0.06f,
                         txCTFloor, floorTint, 2, SH_WALL, glm::vec2((lcW - 0.06f) * 1.2f, (lcD - 0.06f) * 1.2f));
        // No horizontal grab bar or flat ceiling light strip — those read as “rods” in the shaft.
        // Control panel
        drawCubeColored(shader,I, tx+0.04f+lcW*0.5f-0.03f, liftY+1.08f, tz+lcD*0.22f, 0,0,0,
                        0.05f,0.42f,0.26f, dark,1.0f,SH_DARK,SP_DARK);
        // Landing doors on -X (shaft face) — slide with liftDoorOpen
        float dFaceX = tx - shaftW*0.5f;
        float dSlide = liftDoorOpen * 0.32f;
        float doorCY = liftY + lcH*0.5f;
        drawCubeTextured(shader, I, dFaceX, doorCY, tz - 0.15f - dSlide, 0, 0, 0, 0.06f, lcH - 0.12f, 0.32f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.5f, (lcH - 0.12f) * 0.5f));
        drawCubeTextured(shader, I, dFaceX, doorCY, tz + 0.15f + dSlide, 0, 0, 0, 0.06f, lcH - 0.12f, 0.32f,
                         txCTDoor, woodLift, 2, 14.0f, glm::vec2(0.5f, (lcH - 0.12f) * 0.5f));
    }

    // ── 4. FLARE — square RINGS with centre hole so lift shaft is never blocked ─
    // (Solid slabs here made the car look like it phased through concrete.)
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

    // ── 5. OBSERVATION CAB (7 m wide, 3 m tall, spacious) ────────────────────
    // Floor / ceiling: RING with square HOLE for lift shaft (realistic slab opening)
    const float holeHalf = (shaftW + 0.28f) * 0.5f;   // matches flare inner hole (shaft + sleeve)
    const float outHalf  = cabW * 0.5f + 0.10f;
    const float floorCY  = cabBot + floorSlabT * 0.5f;
    const float ceilCY   = cabTop2 - ceilSlabT * 0.5f;
    // North + south slabs (full X span); cube scale = axis lengths (unit cube 1×1×1)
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
    // East + west slabs (only between hole Z extents)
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
    // NO solid interior cube — it blocked all views to the outer glass from inside.
    // Inner wall lining + inner glass (below) restore realistic room + windows.

    // CAB landing: sliding doors only (no bulky frame — avoids “rod” look)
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

    // Wrap-around glass: 5 panes x 4 faces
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
                // Marble-clad piers (match terminal structural columns)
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
                if (f.xFace) drawCubeColored(shader,I,f.faceV+f.inDir*WT*0.5f,paneY,tz+off,0,0,0,WT*0.70f,paneH,paneW,glass,0.68f,SH_GLASS,SP_GLASS);
                else          drawCubeColored(shader,I,tx+off,paneY,f.faceV+f.inDir*WT*0.5f,0,0,0,paneW,paneH,WT*0.70f,glass,0.68f,SH_GLASS,SP_GLASS);
            }
            glDepthMask(GL_TRUE);
        }
    }

    // Inner glass + drywall reveals — without this, the old solid interior cube hid all windows from inside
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
        // Lower + upper spandrels (each face)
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
        // Vertical mullion lining between panes (inner face)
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
        // Inner glass (same grid, slightly inside room — visible from both sides)
        float gIn = 0.04f;
        float gxP = linXP - linD*0.5f - gIn*0.5f;
        float gxN = linXN + linD*0.5f + gIn*0.5f;
        float gzP = linZP - linD*0.5f - gIn*0.5f;
        float gzN = linZN + linD*0.5f + gIn*0.5f;
        glDepthMask(GL_FALSE);
        for (int p=0;p<NPANES;p++) {
            float off=glassStart+p*paneStep+paneW*0.5f;
            drawCubeColored(shader,I,gxP,paneY,tz+off,0,0,0,gIn,paneH,paneW,glass,0.72f,SH_GLASS,SP_GLASS);
            drawCubeColored(shader,I,gxN,paneY,tz+off,0,0,0,gIn,paneH,paneW,glass,0.72f,SH_GLASS,SP_GLASS);
            drawCubeColored(shader,I,tx+off,paneY,gzP,0,0,0,paneW,paneH,gIn,glass,0.72f,SH_GLASS,SP_GLASS);
            drawCubeColored(shader,I,tx+off,paneY,gzN,0,0,0,paneW,paneH,gIn,glass,0.72f,SH_GLASS,SP_GLASS);
        }
        glDepthMask(GL_TRUE);
    }

    // Sunshade visor + roof
    drawCubeTextured(shader, I, tx, cabTop2 - 0.12f, tz, 0, 0, 0,
                     cabW + 0.60f, 0.12f, cabW + 0.60f, txCTCorr, steel, 2, 24.0f, glm::vec2(2.2f, 2.2f));
    drawCubeTextured(shader, I, tx, cabTop2 + 0.22f, tz, 0, 0, 0,
                     cabW + 0.80f, 0.44f, cabW + 0.80f, txCTCeil, roof_c, 2, SH_WALL, glm::vec2((cabW + 0.80f) * 0.14f, 0.55f));

    // Balcony + railing
    // float balkY=cabBot+0.05f, balkW=cabW+1.20f;
    // drawCubeColored(shader,I,tx,balkY,tz,0,0,0, balkW,0.08f,balkW, dark,1.0f,SH_DARK,SP_DARK);
    // for (int r=0;r<24;r++) {
    //     float ang=r*(360.0f/24.0f);
    //     float rRad=balkW*0.5f-0.08f;
    //     float pX=tx+rRad*sinf(glm::radians(ang));
    //     float pZ=tz+rRad*cosf(glm::radians(ang));
    //     drawCubeColored(shader,I,pX,balkY+0.32f,pZ,0,0,0, 0.06f,0.64f,0.06f, steel,1.0f,SH_STEEL,SP_STEEL);
    // }
    // // Top rails must NOT cross the lift shaft — two full-span bars looked like intersecting rods through the car.
    // {
    //     const float railHalf = (balkW - 0.10f) * 0.5f;
    //     const float railClr  = holeHalf + 0.14f;
    //     float railY = balkY + 0.65f;
    //     const float rt = 0.06f;
    //     float xSeg = railHalf - railClr;
    //     if (xSeg > 0.08f) {
    //         float cxW = tx - railClr - xSeg * 0.5f;
    //         float cxE = tx + railClr + xSeg * 0.5f;
    //         drawCubeColored(shader,I,cxW,railY,tz,0,0,0, xSeg,rt,rt, steel,1.0f,SH_STEEL,SP_STEEL);
    //         drawCubeColored(shader,I,cxE,railY,tz,0,0,0, xSeg,rt,rt, steel,1.0f,SH_STEEL,SP_STEEL);
    //     }
    //     float zSeg = railHalf - railClr;
    //     if (zSeg > 0.08f) {
    //         float czN = tz + railClr + zSeg * 0.5f;
    //         float czS = tz - railClr - zSeg * 0.5f;
    //         drawCubeColored(shader,I,tx,railY,czN,0,0,0, rt,rt,zSeg, steel,1.0f,SH_STEEL,SP_STEEL);
    //         drawCubeColored(shader,I,tx,railY,czS,0,0,0, rt,rt,zSeg, steel,1.0f,SH_STEEL,SP_STEEL);
    //     }
    // }

    // ── 6. CAB INTERIOR — ATC workstations + operator chairs ─────────────────
    {
        float deskH=0.88f, deskD=0.52f;
        float deskL = cabBodyW - 0.55f;
        float cHW   = cabBodyW * 0.5f;
        glm::vec3 deskCol = {0.14f,0.15f,0.18f};
        glm::vec3 fabCol  = {0.22f,0.24f,0.28f};
        auto addDesk = [&](float cx, float cz, float sx, float sz) {
            drawCubeTextured(shader, I, cx, cabFloorTop + deskH * 0.5f, cz, 0, 0, 0, sx, deskH, sz, txCTW2, deskCol, 2, SH_DARK,
                             glm::vec2(sx * 0.35f, deskH * 0.4f));
            drawCubeTextured(shader, I, cx, cabFloorTop + deskH + 0.03f, cz, 0, 0, 0, sx + 0.02f, 0.06f, sz + 0.02f,
                             txCTMarble, marbTower, 2, SH_STEEL, glm::vec2((sx + 0.02f) * 0.45f, (sz + 0.02f) * 0.45f));
        };
        addDesk(tx+cHW-deskD*0.5f, tz,               deskD,  deskL);
        addDesk(tx-cHW+deskD*0.5f, tz,               deskD,  deskL);
        addDesk(tx,               tz+cHW-deskD*0.5f, deskL,  deskD);
        addDesk(tx,               tz-cHW+deskD*0.5f, deskL,  deskD);
        // Cable-management fascia under worktop
        auto addFascia = [&](float cx, float cz, float sx, float sz) {
            drawCubeTextured(shader, I, cx, cabFloorTop + 0.14f, cz, 0, 0, 0, sx, 0.22f, sz, txCTW1, fabCol, 2, SH_DARK,
                             glm::vec2(sx * 0.4f, 0.35f));
        };
        addFascia(tx+cHW-deskD*0.5f, tz,               deskD*0.85f, deskL*0.96f);
        addFascia(tx-cHW+deskD*0.5f, tz,               deskD*0.85f, deskL*0.96f);
        addFascia(tx,               tz+cHW-deskD*0.5f, deskL*0.96f, deskD*0.85f);
        addFascia(tx,               tz-cHW+deskD*0.5f, deskL*0.96f, deskD*0.85f);
        // Monitors — same construction as Zone 2 check-in (arm + post + bezel + emissive LCD)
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
            drawCubeColored(shader,P, 0.04f, deskTop+0.02f, 0.f, 0,0,0,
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
            shader.setVec3("material.emissive", scrBlC * 0.40f);
            drawCubeColored(shader,P, -0.076f, deskTop+0.30f, 0.f, 0,0,0,
                            0.008f, 0.26f, 0.38f, scrBlC, 1.0f, 4.0f, 0.05f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
            drawCubeColored(shader,P, -0.065f, deskTop+0.16f, 0.f, 0,0,0,
                            0.02f, 0.02f, 0.44f, monBezC, 1.0f, 4.0f, 0.06f);
            shader.setVec3("material.emissive", scrGnC * 0.60f);
            drawCubeColored(shader,P, -0.078f, deskTop+0.165f, 0.16f, 0,0,0,
                            0.004f, 0.008f, 0.008f, scrGnC, 1.0f, 4.0f, 0.05f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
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
        // Staff chairs — same as Zone 2 ergonomic chair (5-star base, gas lift, upholstery)
        glm::vec3 seatAC  = {0.18f, 0.35f, 0.68f};
        glm::vec3 headrstC= {0.12f, 0.16f, 0.22f};
        glm::vec3 darkSC  = {0.10f, 0.12f, 0.16f};
        auto drawStaffChairCab = [&](glm::mat4 P) {
            float F = cabFloorTop;
            for (int leg = 0; leg < 5; leg++) {
                float ang = leg * 72.0f;
                float dx = 0.18f * glm::sin(glm::radians(ang));
                float dz = 0.18f * glm::cos(glm::radians(ang));
                drawCubeColored(shader,P, dx*0.5f, F+0.03f, dz*0.5f, 0,ang,0,
                                0.03f, 0.03f, 0.18f, sframC, 1.0f, SH_STEEL, SP_STEEL);
                setCylCab(darkSC, 4.0f, 0.06f);
                drawCylinder(shader,P, dx, F+0.025f, dz, 0,0, glm::radians(90.0f),
                             0.02f, 0.02f, 0.02f);
            }
            setCylCab(sframC, SH_STEEL, SP_STEEL);
            drawCylinder(shader,P, 0, F+0.16f, 0, 0,0,0, 0.03f, 0.26f, 0.03f);
            setCylCab(sframC, SH_STEEL, SP_STEEL);
            drawCylinder(shader,P, 0, F+0.25f, 0, 0,0,0, 0.04f, 0.14f, 0.04f);
            drawCubeColored(shader,P, 0, F+0.35f, 0, 0,0,0,
                            0.20f, 0.03f, 0.20f, darkSC, 1.0f, 4.0f, 0.06f);
            drawCubeColored(shader,P, 0, F+0.40f, 0, 0,0,0,
                            0.36f, 0.06f, 0.38f, seatAC, 1.0f, 8.0f, 0.06f);
            drawHalfSphere(shader,P, -0.16f, F+0.41f, 0, 0,0,0, 0.04f, 0.025f, 0.18f, seatAC);
            drawCubeColored(shader,P, 0.18f, F+0.55f, 0, 0,0,0,
                            0.03f, 0.26f, 0.04f, sframC, 1.0f, SH_STEEL, SP_STEEL);
            drawCubeColored(shader,P, 0.20f, F+0.68f, 0, 0,0,0,
                            0.04f, 0.36f, 0.34f, seatAC, 1.0f, 8.0f, 0.06f);
            drawHalfSphere(shader,P, 0.17f, F+0.62f, 0, 180,0,0, 0.03f, 0.06f, 0.14f, seatAC);
            drawCubeColored(shader,P, 0.20f, F+0.92f, 0, 0,0,0,
                            0.04f, 0.10f, 0.22f, headrstC, 1.0f, 8.0f, 0.06f);
            drawHalfSphere(shader,P, 0.17f, F+0.92f, 0, 180,0,0, 0.02f, 0.04f, 0.10f, headrstC);
            for (int hp : {-1, 1})
                drawCubeColored(shader,P, 0.20f, F+0.86f, hp*0.08f, 0,0,0,
                                0.02f, 0.04f, 0.02f, sframC, 1.0f, SH_STEEL, SP_STEEL);
            for (int s : {-1, 1}) {
                float armZ = s * 0.20f;
                drawCubeColored(shader,P, 0.08f, F+0.50f, armZ, 0,0,0,
                                0.03f, 0.20f, 0.03f, sframC, 1.0f, SH_STEEL, SP_STEEL);
                drawCubeColored(shader,P, 0.04f, F+0.61f, armZ, 0,0,0,
                                0.14f, 0.025f, 0.05f, darkSC, 1.0f, 4.0f, 0.06f);
                drawHalfSphere(shader,P, 0.04f, F+0.624f, armZ, 0,0,0,
                               0.07f, 0.008f, 0.025f, darkSC);
            }
        };
        for (int m=-1;m<=1;m++) {
            float mo = m * 1.60f;
            glm::mat4 Cp = glm::translate(I, glm::vec3(tx + cHW - deskD - 0.72f, 0.f, tz+mo))
                         * glm::rotate(I, glm::radians(180.0f), glm::vec3(0,1,0));
            drawStaffChairCab(Cp);
            glm::mat4 Cn = glm::translate(I, glm::vec3(tx - cHW + deskD + 0.72f, 0.f, tz+mo));
            drawStaffChairCab(Cn);
            glm::mat4 Czp = glm::translate(I, glm::vec3(tx+mo, 0.f, tz + cHW - deskD - 0.72f))
                          * glm::rotate(I, glm::radians(90.0f), glm::vec3(0,1,0));
            drawStaffChairCab(Czp);
            glm::mat4 Czn = glm::translate(I, glm::vec3(tx+mo, 0.f, tz - cHW + deskD + 0.72f))
                          * glm::rotate(I, glm::radians(-90.0f), glm::vec3(0,1,0));
            drawStaffChairCab(Czn);
        }
        // Supervisor / coordination table (centre, away from lift column)
        // drawCubeColored(shader,I,tx+1.35f,cabFloorTop+0.40f,tz+0.85f,0,0,0,
        //                 1.20f,0.78f,0.70f, deskCol,1.0f,SH_DARK,SP_DARK);
        // drawCubeColored(shader,I,tx+1.35f,cabFloorTop+0.82f,tz+0.85f,0,0,0,
        //                 1.22f,0.06f,0.72f, conc,1.0f,SH_CONC,SP_CONC);
        // drawCubeColored(shader,I,tx+1.35f,cabFloorTop+0.55f,tz+0.85f,0,0,0,
        //                 0.70f,0.04f,0.50f, dark,1.0f,SH_DARK,SP_DARK);
        // Lift landing safety marking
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

    // ── 7. EQUIPMENT DECK + RADAR + WIND SOCK + BEACON ───────────────────────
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

// ── Fuel Storage Tanks — two textured cylinder tanks east of terminal ─────────
// Cylinder body: texCorrugatedTank (corrugated iron), texMode 2 (blended with off-white tint).
// Dome cap: same texture, texMode 1 (simple texture — raw corrugation shows clearly on curved top).
void drawFuelTanks(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 tankCol  = glm::vec3(0.90f, 0.90f, 0.92f);
    glm::vec3 steelCol = glm::vec3(0.50f, 0.53f, 0.58f);
    glm::vec3 pipeCol  = glm::vec3(0.38f, 0.40f, 0.44f);
    glm::vec3 ladderC  = glm::vec3(0.18f, 0.18f, 0.20f);

    // Fuel farm on west side of airport — well clear of runway and terminal
    const float tankData[2][2] = { {-16.0f, 12.0f}, {-16.0f, 21.0f} };
    const float tankR  = 1.50f;
    const float tankH  = 5.20f;
    const float baseY  = GND + 0.04f;
    const float tankCY = baseY + tankH * 0.5f;

    for (int t = 0; t < 2; t++) {
        float px = tankData[t][0];
        float pz = tankData[t][1];

        // Concrete footing slab
        drawCubeTextured(shader, I, px, GND + 0.02f, pz, 0, 0, 0,
                         (tankR + 0.55f) * 2.0f, 0.06f, (tankR + 0.55f) * 2.0f,
                         texCorrugatedTank, steelCol, 2, 16.0f, glm::vec2(1.5f, 1.5f));

        // Main cylinder body — corrugated metal, texMode 2 (blended with pale tint)
        // 6 repeats around circumference x 3 up height = clearly visible ridges
        drawCylinderTextured(shader, I,
                             px, tankCY, pz, 0, 0, 0,
                             tankR * 2.0f, tankH, tankR * 2.0f,
                             texCorrugatedTank, tankCol, 2, 32.0f,
                             glm::vec2(6.0f, 3.0f));

        // Dome top cap — same texture, texMode 1 (simple texture, no colour blend)
        // shows raw corrugated pattern on the curved sphere top
        drawSphereTextured(shader, I,
                           px, baseY + tankH + tankR * 0.28f-0.5f, pz, 0, 0, 0,
                           tankR * 2.0f, tankR * 0.56f, tankR * 2.0f,
                           texCorrugatedTank, tankCol, 1, 32.0f,
                           glm::vec2(4.0f, 0.6f));

        // Catwalk band cylinder
        drawCylinderTextured(shader, I,
                             px, baseY + tankH * 0.76f, pz, 0, 0, 0,
                             (tankR + 0.18f) * 2.0f, 0.10f, (tankR + 0.18f) * 2.0f,
                             texCorrugatedTank, steelCol, 2, 64.0f,
                             glm::vec2(3.0f, 0.2f));

        // Ladder strip
        drawCubeColored(shader, I, px + tankR - 0.04f, tankCY, pz,
                        0, 0, 0, 0.08f, tankH, 0.12f, ladderC, 1.0f, 8.0f, 0.05f);

        // Outlet pipes — L-shaped run on −Z side of tank (centreline X = px).
        // Previous pipeX = px - 0.4*tankR missed the cylindrical shell in X → visible gap.
        const float pipeRad = 0.12f;
        const float horizLen = 1.10f;
        const float shellInset = 0.04f;   // near end slightly inside tank (closes seam)
        float       surfZ = pz - tankR;   // −Z hemisphere: shell at this Z when x ≈ px
        float       pipeX = px;           // must match tank axis for this outlet
        float       pipeY = baseY + 0.55f;
        // Textured cylinder: local Y becomes world Z after rotX=90; centre Z so +Z half
        // ends at surfZ+shellInset (into tank) and −Z half at elbow.
        float hPipeZ = surfZ + shellInset - horizLen * 0.5f;
        float hEndZ  = hPipeZ - horizLen * 0.5f;   // = surfZ + shellInset - horizLen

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

        // Vertical drop: top flush with elbow (slight overlap), bottom buried past GND
        float vBot   = GND - 0.22f;
        float vTop   = pipeY + 0.03f;    // overlap elbow row slightly (no air gap)
        float vLen   = vTop - vBot;
        float vCentY = (vBot + vTop) * 0.5f;
        drawCylinderTextured(shader, I,
                             pipeX, vCentY, hEndZ,
                             0, 0, 0,
                             pipeRad, vLen, pipeRad,
                             texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 1.0f));
    }

    // Inter-tank connecting pipeline — runs along Z, centred on the tank X midline.
    //   X = tankData[0][0] = -16.0 (dead centre of both tanks in X) so the pipe
    //   appears as a central manifold running through the middle of the farm.
    //   rotX=90 orients the cylinder along Z.  Length spans centre-to-centre + 0.5
    //   overlap (0.25 each side) so it visually enters both tank shells.
    float midZ    = (tankData[0][1] + tankData[1][1]) * 0.5f;
    float pipeLen = (tankData[1][1] - tankData[0][1]) + 0.50f;
    drawCylinderTextured(shader, I,
                         tankData[0][0], baseY + 1.6f, midZ,
                         90, 0, 0,
                         0.16f, pipeLen, 0.16f,
                         texCorrugatedTank, pipeCol, 2, 32.0f, glm::vec2(0.5f, 1.0f));
}

// ── Traffic Cones — textured cones marking the apron / taxiway boundary ───────
// Cone body: texTrafficCone (orange rust), texMode 2 (blended with orange tint).
// Reflective band: same texture, texMode 1 (simple — white tint reads as bright band).
// Base plate: narrow textured cylinder.
void drawTrafficCones(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 orange   = glm::vec3(1.00f, 0.40f, 0.02f);
    glm::vec3 whiteRef = glm::vec3(0.95f, 0.95f, 0.95f);
    glm::vec3 darkBase = glm::vec3(0.15f, 0.15f, 0.16f);

    const float coneBaseR = 0.14f;
    const float coneH     = 0.52f;
    const float coneX     = 9.5f;
    const float coneY     = GND + 0.01f + coneH * 0.5f;  // centre so base sits on ground
    const float coneZs[]  = { -12.0f, -8.0f, -4.0f, 0.0f, 4.0f, 8.0f, 12.0f };

    for (int i = 0; i < 7; i++) {
        float pz = coneZs[i];

        // Cone body — orange rust texture blended with orange material (texMode 2)
        drawConeTextured(shader, I,
                         coneX, coneY, pz, 0, 0, 0,
                         coneBaseR * 2.0f, coneH, coneBaseR * 2.0f,
                         texTrafficCone, orange, 2, 8.0f,
                         glm::vec2(1.0f, 1.0f));

        // Reflective band — same texture, texMode 1, white material overrides blend
        const float bandR = coneBaseR * 0.44f;
        const float bandY = GND + 0.01f + coneH * 0.72f;
        drawCylinderTextured(shader, I,
                             coneX, bandY, pz, 0, 0, 0,
                             bandR * 2.0f, 0.05f, bandR * 2.0f,
                             texTrafficCone, whiteRef, 1, 64.0f,
                             glm::vec2(1.0f, 0.3f));

        // Base plate cylinder
        drawCylinderTextured(shader, I,
                             coneX, GND + 0.013f, pz, 0, 0, 0,
                             coneBaseR * 2.8f, 0.026f, coneBaseR * 2.8f,
                             texTrafficCone, darkBase, 2, 8.0f,
                             glm::vec2(1.0f, 0.2f));
    }
}

// ── Miniature real-airplane helper ───────────────────────────────────────────
// Draws the exact exterior geometry of the player aircraft at an arbitrary
// world pose and uniform scale.  No interior, no landing gear, no animations.
// basePose  — position + orientation (no scale baked in)
// s         — uniform scale factor  (e.g. 0.075 → 7.5 % of real size)
static void drawMiniaturePlane(Shader& shader, glm::mat4 basePose, float s)
{
    glm::vec3 white  = glm::vec3(0.97f, 0.97f, 0.97f);
    glm::vec3 orange = glm::vec3(0.98f, 0.40f, 0.08f);
    glm::vec3 glass  = glm::vec3(0.25f, 0.85f, 0.90f);

    glm::mat4 I = glm::mat4(1.0f);

    // Bake uniform scale into pose so every local coord/size is scaled by s.
    // Because the draw-helpers apply T*R*S after parentTrans, baking scale into
    // parentTrans means all local offsets and dimensions multiply by s for free.
    glm::mat4 pose = basePose * glm::scale(I, glm::vec3(s));
    glm::mat4 P    = I;

    float bodyR   = 1.20f;
    float bodyLen = 8.0f;
    float zFront  = bodyLen * 0.5f;
    float zBack   = -bodyLen * 0.5f;

    glm::mat4 fus = glm::rotate(P, glm::radians(90.0f), glm::vec3(1, 0, 0));
    // fuselageVisual mirrors the original: rotate+un-rotate so window offsets
    // are in the cylinder's own local frame (X = radius direction, Z = length)
    glm::mat4 fuselageVisual = glm::rotate(pose * fus, glm::radians(-90.0f), glm::vec3(1, 0, 0));

    // ── Fuselage body ─────────────────────────────────────────────────────────
    shader.use();
    shader.setBool("useObjectColor", false);
    shader.setFloat("alpha", 1.0f);
    shader.setVec3("material.emissive", glm::vec3(0.0f));
    shader.setVec3("material.ambient",  white * 0.3f);
    shader.setVec3("material.diffuse",  white);
    shader.setVec3("material.specular", glm::vec3(0.4f));
    shader.setFloat("material.shininess", 32.0f);
    drawCylinder(shader, pose * fus, 0, 0, 0, 0, 0, 0, bodyR - 0.02f, bodyLen, bodyR);

    // ── Nose half-sphere ──────────────────────────────────────────────────────
    shader.setVec3("material.ambient",  white * 0.3f);
    shader.setVec3("material.diffuse",  white);
    shader.setVec3("material.specular", glm::vec3(0.4f));
    shader.setFloat("material.shininess", 32.0f);
    shader.setFloat("alpha", 1.0f);
    drawHalfSphere(shader, pose, 0.0f, 0.0f, 3.99f, 90.0f, 0.0f, 0.0f,
                   bodyR - 0.02f, 2.0f, bodyR, white);

    // ── Cockpit glazing ───────────────────────────────────────────────────────
    drawCubeColored(shader, pose * P, 0.0f, bodyR * 0.45f, zFront - 1.0f, 0, 0, 0,
                    bodyR * 0.6f, bodyR * 0.1f, bodyR * 0.5f, glass, 1.0f, 32.0f, 0.4f);

    // ── Passenger windows (simplified: full-open, opaque for mini scale) ──────
    float winZ[5] = { zFront-3.6f, zFront-4.3f, zFront-5.0f, zFront-5.7f, zFront-6.4f };
    for (int i = 0; i < 5; i++) {
        drawCubeColored(shader, fuselageVisual, -0.58f, 0.0f, winZ[i], 0, 0, 0,
                        0.06f, 0.30f, 0.42f, glass, 1.0f, 32.0f, 0.4f);
        drawCubeColored(shader, fuselageVisual, +0.58f, 0.0f, winZ[i], 0, 0, 0,
                        0.06f, 0.30f, 0.42f, glass, 1.0f, 32.0f, 0.4f);
    }

    // ── Main wings ────────────────────────────────────────────────────────────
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

    // Wing-tip tri-prisms (orange)
    float tipLenX   = 1.1f;
    float wingEdgeX = (gap * 0.5f) + wingHalfLen;
    float tipX      = wingEdgeX + tipLenX * 0.48f;
    drawTriPrism(shader, pose * P, +tipX - 0.05f, wingY, wingZ, 0.0f,   0.0f,   0.0f, tipLenX, wingThkY, wingWidZ, orange);
    drawTriPrism(shader, pose * P, -tipX + 0.05f, wingY, wingZ, 180.0f, 180.0f, 0.0f, tipLenX, wingThkY, wingWidZ, orange);

    // ── Engine nacelles ───────────────────────────────────────────────────────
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

        // Static fan disc (no turbineRot animation)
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

    // ── Tail horizontal stabilizers ───────────────────────────────────────────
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

    // ── Vertical tail fin ─────────────────────────────────────────────────────
    float finHeight  = 1.25f;
    float finBaseY   = bodyR * 0.98f;
    float finCenterY = finBaseY + finHeight * 0.5f;
    drawTriPrism(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.75f,
                 90.0f, 180.0f, 90.0f, finHeight, 0.12f, 1.90f, white);
    drawCubeColored(shader, pose * P, 0.0f, finCenterY - 0.25f, zBack + 0.1f, 0, 0, 0,
                    0.15f, finHeight + 0.65f, 0.10f, orange, 1.0f, 32.0f, 0.4f);

    shader.setVec3("material.emissive", glm::vec3(0.0f));
}

// Rotate local +Y onto unit world direction `dir` (for upright cylinders → struts).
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

// ── Decorative Globe — NASA earth sphere on metal pedestal, terminal forecourt ─
// Globe sphere: texEarthGlobe, texMode 1 (simple texture — raw NASA colour, no tinting).
// Pedestal cylinder: texCorrugatedTank, texMode 2 (blended with steel colour).
// Location: airside forecourt at x=15.5, directly in front of terminal entrance.
void drawGlobeDecoration(Shader& shader)
{
    glm::mat4 I = glm::mat4(1.0f);

    glm::vec3 pedCol  = glm::vec3(0.48f, 0.50f, 0.54f);
    glm::vec3 ringCol = glm::vec3(0.62f, 0.64f, 0.68f);

    // Front (landside) gate layout (bkX = 40.5):
    //   canopy ends at ~46.1, flagpoles at 46, arch at 48.5, road at 50.5.
    // Place globe at x=50.0 — past the arch, in the forecourt / roundabout area.
    const float gx     = 50.0f;
    const float gz     = 0.0f;
    const float globeR = 1.20f;
    const float pedH   = 1.80f;
    const float pedR   = 0.16f;
    const float baseR  = 0.70f;

    // Y layout (all absolute world Y):
    //   Foot disc:  center = GND+0.07,  top = GND+0.14
    //   Pole:       bottom = GND+0.14,  top = GND+0.14+pedH  = GND+1.94
    //   Cap:        center = GND+1.94+0.06 = GND+2.00,  top = GND+2.06
    //   Globe:      bottom = cap top = GND+2.06  →  center = GND+2.06+globeR
    const float discTop  = GND + 0.14f;
    const float poleTop  = discTop + pedH;               // GND+1.94
    const float capCY    = poleTop + 0.06f;              // GND+2.00
    const float capTop   = capCY   + 0.06f;              // GND+2.06
    const float globeCY  = capTop  + globeR;             // globe centre flush on cap

    // Foot disc
    drawCylinderTextured(shader, I,
                         gx, GND + 0.07f, gz, 0, 0, 0,
                         baseR * 2.0f, 0.14f, baseR * 2.0f,
                         texCorrugatedTank, pedCol, 2, 32.0f, glm::vec2(1.5f, 0.3f));

    // Pedestal pole — bottom at discTop, centre at discTop+pedH*0.5
    drawCylinderTextured(shader, I,
                         gx, discTop + pedH * 0.5f, gz, 0, 0, 0,
                         pedR * 2.0f, pedH, pedR * 2.0f,
                         texCorrugatedTank, pedCol, 2, 64.0f, glm::vec2(0.5f, 2.0f));

    // Mounting cap — sits on pole top, centre at capCY
    drawCylinderTextured(shader, I,
                         gx, capCY, gz, 0, 0, 0,
                         0.36f, 0.12f, 0.36f,
                         texCorrugatedTank, ringCol, 2, 64.0f, glm::vec2(0.5f, 0.2f));

    // Globe spin + miniature plane share the same Y rotation (plane “glued” to globe).
    const float spinRad = static_cast<float>(glfwGetTime()) * -0.35f;
    glm::mat4   Ry      = glm::rotate(I, spinRad, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec3   C(gx, globeCY, gz);

    // Earth globe — texture / mesh rotate about world Y through centre C.
    {
        glm::mat4 globeM = glm::translate(I, C) * Ry;
        drawSphereTextured(shader, globeM,
                           0, 0, 0, 0, 0, 0,
                           globeR * 2.0f, globeR * 2.0f, globeR * 2.0f,
                           texEarthGlobe, glm::vec3(1.0f), 1, 32.0f,
                           glm::vec2(1.0f, 1.0f));
    }

    // ── Miniature plane: fixed spot on globe, rotates with Ry (no separate orbit) ─
    {
        const float s = 0.075f;
        // Fixed azimuth in the globe’s horizontal plane; Ry(spin) carries it with the sphere.
        const float slotPhi = 1.05f;
        glm::vec3   n0(cosf(slotPhi), 0.0f, sinf(slotPhi));
        glm::vec3   t0(-sinf(slotPhi), 0.0f, cosf(slotPhi));
        glm::vec3   n = glm::vec3(Ry * glm::vec4(n0, 0.0f));
        glm::vec3   t = glm::vec3(Ry * glm::vec4(t0, 0.0f));

        // Clearance above sphere.  attachDown = distance from fuselage origin toward globe (−n).
        // Previous value (0.095) ended the strut *past* the scaled belly toward the globe → visible gap.
        const float clearance  = 0.25f;
        const float attachDown = 0.034f;   // strut top just under wing/belly (slight overlap hides seam)
        float       orbitR     = globeR + clearance;
        glm::vec3   planePos   = C + orbitR * n;

        // Local axes: +Z = nose along tangent, +Y = outward normal (wings level vs. surface).
        glm::vec3 right = glm::normalize(glm::cross(t, n));
        glm::mat4 baseRot(1.0f);
        baseRot[0] = glm::vec4(right, 0.0f);
        baseRot[1] = glm::vec4(n, 0.0f);
        baseRot[2] = glm::vec4(t, 0.0f);
        baseRot[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

        glm::mat4 basePose = glm::translate(I, planePos) * baseRot;

        // Pylon: globe surface → underside of nacelle (attachDown matches ~0.52·s engine row + radius).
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

        // Coupler ball at strut top — overlaps belly slightly so no air gap reads.
        drawSphereTextured(shader, glm::translate(I, pylonTop), 0, 0, 0, 0, 0, 0,
                           strutR * 2.8f, strutR * 2.8f, strutR * 2.8f,
                           texCorrugatedTank, strutCol, 2, 48.0f, glm::vec2(0.4f, 0.4f));

        // Small foot pad on the globe — flat face in tangent plane, dome along +n.
        drawHalfSphere(shader,
                       glm::translate(I, surf + 0.018f * n) * matAlignLocalYToWorldDir(n),
                       0, 0, 0, 0, 0, 0,
                       0.085f, 0.085f, 0.085f, ringCol * 0.88f);

        drawMiniaturePlane(shader, basePose, s);
    }
}

// ── Master draw ──────────────────────────────────────────────────────────────
void drawAirport(Shader& shader)
{
    drawRunway(shader);
    drawTerminalBuilding(shader);
    drawControlTower(shader);
    drawFuelTanks(shader);
    drawTrafficCones(shader);
    drawGlobeDecoration(shader);
}



// Ã¢â€â‚¬Ã¢â€â‚¬ Master draw Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬Ã¢â€â‚¬
