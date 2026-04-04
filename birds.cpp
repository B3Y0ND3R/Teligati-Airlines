#include "birds.h"
#include "airplane.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <cmath>

namespace {

#include "bird_body_profile.inc"

static unsigned int s_bodyVAO = 0;
static unsigned int s_bodyVBO = 0;
static unsigned int s_wingVAO = 0;
static unsigned int s_wingVBO = 0;
static GLsizei      s_bodyVertCount = 0;

static constexpr int   kNumBirds   = 8;
static constexpr float kFlapHz     = 2.0f;
static constexpr float kWingFlapDegMax   = 25.0f;
static constexpr float kWingOuterKinkDeg = 17.0f;
static constexpr float kSkyYMin    = 14.0f;
static constexpr float kSkyYMax    = 40.0f;
static constexpr float kRadiusMin  = 6.0f;
static constexpr float kRadiusMax  = 44.0f;

static constexpr float kMeshScale      = 1.65f;
static constexpr float kBodyLenZ       = 0.82f;
static constexpr float kBodyMaxRadius  = 0.132f;
static constexpr float kDorsoFlatten   = 0.70f;
static constexpr int   kBodyLatheDiv   = 18;

static float s_phase[kNumBirds];
static float s_speed[kNumBirds];
static float s_rBase[kNumBirds];

static void pushVert(std::vector<float>& buf, glm::vec3 const& p, glm::vec3 const& n, float u = 0.5f, float v = 0.5f)
{
    glm::vec3 nn = glm::length(n) > 1e-6f ? glm::normalize(n) : glm::vec3(0.0f, 1.0f, 0.0f);
    buf.push_back(p.x);
    buf.push_back(p.y);
    buf.push_back(p.z);
    buf.push_back(nn.x);
    buf.push_back(nn.y);
    buf.push_back(nn.z);
    buf.push_back(u);
    buf.push_back(v);
}

static void pushTriUV(std::vector<float>& buf, glm::vec3 const& a, glm::vec3 const& b, glm::vec3 const& c,
                      glm::vec2 const& ua, glm::vec2 const& ub, glm::vec2 const& uc)
{
    glm::vec3 n = glm::cross(b - a, c - a);
    pushVert(buf, a, n, ua.x, ua.y);
    pushVert(buf, b, n, ub.x, ub.y);
    pushVert(buf, c, n, uc.x, uc.y);
}

static void pushQuadUV(std::vector<float>& buf, glm::vec3 const& a, glm::vec3 const& b,
                       glm::vec3 const& c, glm::vec3 const& d,
                       glm::vec2 const& ua, glm::vec2 const& ub, glm::vec2 const& uc, glm::vec2 const& ud)
{
    pushTriUV(buf, a, b, c, ua, ub, uc);
    pushTriUV(buf, a, c, d, ua, uc, ud);
}

// User silhouette lathed: WCS (x,y) with rotation around +Y -> r=|x|, height y maps to bird +Z (nose at max y).
static void profileRingVertex(float r, float zBody, float theta, glm::vec3& out)
{
    float c = cosf(theta);
    float s = sinf(theta);
    out     = glm::vec3(r * c, kDorsoFlatten * r * s, zBody);
}

static void appendProfileBody(std::vector<float>& buf)
{
    float pyMin = kBirdProfileY[0];
    float pyMax = kBirdProfileY[0];
    float maxAbsX = 1e-6f;
    for (int i = 0; i < kBirdProfileCount; ++i) {
        if (kBirdProfileY[i] < pyMin)
            pyMin = kBirdProfileY[i];
        if (kBirdProfileY[i] > pyMax)
            pyMax = kBirdProfileY[i];
        float ax = fabsf(kBirdProfileX[i]);
        if (ax > maxAbsX)
            maxAbsX = ax;
    }
    const float spanY = pyMax - pyMin;
    if (spanY < 1e-5f || maxAbsX < 1e-5f)
        return;

    const float rScale = kBodyMaxRadius / maxAbsX;
    const int   K      = kBodyLatheDiv;

    std::vector<float> zRing((size_t)kBirdProfileCount);
    std::vector<float> rRing((size_t)kBirdProfileCount);
    for (int i = 0; i < kBirdProfileCount; ++i) {
        zRing[(size_t)i] = kBodyLenZ * 0.5f - kBodyLenZ * (pyMax - kBirdProfileY[i]) / spanY;
        rRing[(size_t)i] = fabsf(kBirdProfileX[i]) * rScale;
    }

    auto ringPt = [&](int ri, int ki, glm::vec3& o) {
        float th = 6.2831853f * (float)ki / (float)K;
        profileRingVertex(rRing[(size_t)ri], zRing[(size_t)ri], th, o);
    };

    for (int i = 0; i < kBirdProfileCount - 1; ++i) {
        float rMin = glm::min(rRing[(size_t)i], rRing[(size_t)(i + 1)]);
        if (rMin < 1e-5f && glm::max(rRing[(size_t)i], rRing[(size_t)(i + 1)]) < 1e-4f)
            continue;
        float v0 = (float)i / (float)(kBirdProfileCount - 1);
        float v1 = (float)(i + 1) / (float)(kBirdProfileCount - 1);
        for (int k = 0; k < K; ++k) {
            int kp = (k + 1) % K;
            glm::vec3 p00, p10, p11, p01;
            ringPt(i, k, p00);
            ringPt(i, kp, p10);
            ringPt(i + 1, kp, p11);
            ringPt(i + 1, k, p01);
            float u0 = 0.05f + 0.40f * ((float)k / (float)K);
            float u1 = 0.05f + 0.40f * ((float)kp / (float)K);
            float v0 = 0.55f + 0.40f * ((float)i / (float)(kBirdProfileCount - 1));
            float v1 = 0.55f + 0.40f * ((float)(i + 1) / (float)(kBirdProfileCount - 1));
            pushQuadUV(buf, p00, p10, p11, p01,
                       glm::vec2(u0, v0), glm::vec2(u1, v0), glm::vec2(u1, v1), glm::vec2(u0, v1));
        }
    }

    auto capRing = [&](int ri, bool isNose) {
        float r0 = rRing[(size_t)ri];
        if (r0 < 1e-6f)
            return;
        float zC = zRing[(size_t)ri] + (isNose ? 0.045f : -0.045f);
        glm::vec3 c(0.0f, 0.0f, zC);
        float     vCap = isNose ? 0.02f : 0.98f;
        glm::vec2 uc(0.5f, isNose ? 0.0f : 1.0f);
        int quadIdx = isNose ? 2 : 0; // Beak for nose, Body for tail
        for (int k = 0; k < K; ++k) {
            int kp = (k + 1) % K;
            glm::vec3 a, b;
            ringPt(ri, k, a);
            ringPt(ri, kp, b);
            float     u0 = (float)k / (float)K;
            float     u1 = (float)kp / (float)K;
            // Nose/Beak atlas: (0.5, 0.0) -> (1.0, 0.5)
            // Head/Eye atlas: (0.0, 0.0) -> (0.5, 0.5)
            glm::vec2 ua = isNose ? glm::vec2(0.55f + 0.4f * u0, 0.05f + 0.4f * vCap) 
                                 : glm::vec2(0.05f + 0.4f * u0, 0.05f + 0.4f * vCap);
            glm::vec2 ub = isNose ? glm::vec2(0.55f + 0.4f * u1, 0.05f + 0.4f * vCap)
                                 : glm::vec2(0.05f + 0.4f * u1, 0.05f + 0.4f * vCap);
            glm::vec2 uc_sub = isNose ? glm::vec2(0.75f, 0.25f) : glm::vec2(0.25f, 0.25f);
            if (isNose)
                pushTriUV(buf, a, b, c, ua, ub, uc_sub);
            else
                pushTriUV(buf, b, a, c, ub, ua, uc_sub);
        }
    };

    capRing(0, true);
    capRing(kBirdProfileCount - 1, false);
}

static void wingChordLift(glm::vec3 const& le, glm::vec3 const& te, glm::vec3 const& spanDir, float thick,
                          glm::vec3& outTop, glm::vec3& outBot)
{
    glm::vec3 mid = 0.5f * (le + te);
    glm::vec3 bn  = glm::normalize(glm::cross(te - le, spanDir));
    outTop        = mid + bn * (thick * 0.5f);
    outBot        = mid - bn * (thick * 0.5f);
}

static void appendWingSegment(std::vector<float>& buf,
                              glm::vec3 const& le0, glm::vec3 const& te0,
                              glm::vec3 const& le1, glm::vec3 const& te1,
                              glm::vec3 const& spanDir, float thick, float uA, float uB)
{
    glm::vec3 t0, b0, t1, b1;
    wingChordLift(le0, te0, spanDir, thick, t0, b0);
    wingChordLift(le1, te1, spanDir, thick, t1, b1);

    // Properly build a 3D wing segment (prism shape with 4 outer quads)
    // Wing atlas: (0.5, 0.5) -> (1.0, 1.0)
    float uStart = 0.52f + 0.45f * uA;
    float uEnd   = 0.52f + 0.45f * uB;
    // Top front
    pushQuadUV(buf, le0, le1, t1, t0,
               glm::vec2(uStart, 0.76f), glm::vec2(uEnd, 0.76f), glm::vec2(uEnd, 0.55f), glm::vec2(uStart, 0.55f));
    // Top back
    pushQuadUV(buf, t0, t1, te1, te0,
               glm::vec2(uStart, 0.55f), glm::vec2(uEnd, 0.55f), glm::vec2(uEnd, 0.74f), glm::vec2(uStart, 0.74f));
    // Bottom front
    pushQuadUV(buf, le1, le0, b0, b1,
               glm::vec2(uEnd, 0.76f), glm::vec2(uStart, 0.76f), glm::vec2(uStart, 0.95f), glm::vec2(uEnd, 0.95f));
    // Bottom back
    pushQuadUV(buf, b1, b0, te0, te1,
               glm::vec2(uEnd, 0.95f), glm::vec2(uStart, 0.95f), glm::vec2(uStart, 0.74f), glm::vec2(uEnd, 0.74f));
}

// Single span from r0 -> r1 (body +Z); span lies in XY, hinge motion is rotation about +Z.
static void appendWingChordStrip(std::vector<float>& buf, glm::vec3 const& r0, glm::vec3 const& r1,
                                 float chord0, float chord1, float thick, float uA, float uB)
{
    glm::vec3 span = r1 - r0;
    float     sl   = glm::length(span);
    if (sl < 1e-5f)
        return;
    span /= sl;
    glm::vec3 side = glm::vec3(0.0f, 0.0f, 1.0f); // Use flight axis (Z) for wing width/chord
    glm::vec3 le0 = r0 + side * (chord0 * 0.45f);
    glm::vec3 te0 = r0 - side * (chord0 * 0.55f);
    glm::vec3 le1 = r1 + side * (chord1 * 0.45f);
    glm::vec3 te1 = r1 - side * (chord1 * 0.55f);
    appendWingSegment(buf, le0, te0, le1, te1, span, thick, uA, uB);
}

// sign = -1 left wing (+1 right). Inner bone rotates about local +Z from approx -deg..+deg; outer bone is inner + kink.
static void appendWingSideTwoPart(std::vector<float>& buf, int sign, glm::vec3 const& shoulder, float innerDeg)
{
    const float L1    = 0.26f;
    const float L2    = 0.30f;
    const float thick = 0.045f;
    float       ir    = glm::radians(innerDeg);
    glm::vec3   innerDir;
    glm::vec3   outerDir;
    // Same signed innerDeg: both wings move with the same body-Y component (flap together). Mirror is L/R in X.
    if (sign < 0) {
        innerDir = glm::normalize(glm::vec3(-cosf(ir), -sinf(ir), 0.0f));
        outerDir = glm::normalize(
            glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(kWingOuterKinkDeg), glm::vec3(0.0f, 0.0f, 1.0f)))
            * innerDir);
    } else {
        innerDir = glm::normalize(glm::vec3(cosf(ir), -sinf(ir), 0.0f));
        outerDir = glm::normalize(
            glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(-kWingOuterKinkDeg), glm::vec3(0.0f, 0.0f, 1.0f)))
            * innerDir);
    }
    glm::vec3 mid = shoulder + innerDir * L1;
    glm::vec3 tip = mid + outerDir * L2;

    appendWingChordStrip(buf, shoulder, mid, 0.355f, 0.288f, thick, 0.04f, 0.47f);
    appendWingChordStrip(buf, mid, tip, 0.288f, 0.205f, thick, 0.45f, 0.98f);
}

static void appendWingPair(std::vector<float>& buf, float innerDeg)
{
    const float zS = 0.12f;
    appendWingSideTwoPart(buf, -1, glm::vec3(-0.065f, 0.018f, zS), innerDeg);
    appendWingSideTwoPart(buf, +1, glm::vec3(0.065f, 0.018f, zS), innerDeg);
}

static void appendShoulderFeathers(std::vector<float>& buf, float innerDeg)
{
    const float zS = 0.12f;
    float       ir = glm::radians(innerDeg);
    for (int side = -1; side <= 1; side += 2) {
        float     sx = 0.058f * (float)side;
        glm::vec3 base(sx, 0.02f, zS);
        for (int k = 0; k < 3; ++k) {
            float     off = (float)k * 0.04f * (float)side;
            float     sxv = (float)side;
            glm::vec3 dir(sxv * cosf(ir) * 0.95f, -sinf(ir) * 0.95f, -0.14f);
            dir = glm::normalize(dir) * (0.085f + 0.012f * (float)k);
            glm::vec3 tip = base + glm::vec3(off * 0.3f, 0.0f, 0.0f) + dir;
            glm::vec3 a   = base + glm::vec3(0.0f, 0.015f, 0.01f);
            glm::vec3 b   = base - glm::vec3(0.0f, 0.012f, -0.008f);
            pushTriUV(buf, a, b, tip, glm::vec2(0.55f, 0.45f), glm::vec2(0.45f, 0.45f), glm::vec2(0.5f, 0.55f));
        }
    }
}

static void applyMeshScale(std::vector<float>& buf)
{
    if (kMeshScale == 1.0f)
        return;
    for (size_t i = 0; i + 7 < buf.size(); i += 8) {
        buf[i + 0] *= kMeshScale;
        buf[i + 1] *= kMeshScale;
        buf[i + 2] *= kMeshScale;
    }
}

// Wings only (body is static on GPU); inner section hinge about +Z sweeps ~[-kWingFlapDegMax, +kWingFlapDegMax].
static void buildWingMesh(std::vector<float>& buf, float innerDeg, size_t& outWingVerts)
{
    buf.clear();
    appendWingPair(buf, innerDeg);
    appendShoulderFeathers(buf, innerDeg);
    applyMeshScale(buf);
    outWingVerts = buf.size() / 8;
}

static glm::vec3 birdPosition(float u, int i, glm::vec3 const& center, glm::vec3 const& wind)
{
    float ph   = s_phase[i];
    float r0   = s_rBase[i];
    float ang  = u * 1.12f + ph * 2.17f;
    float r    = r0 + 7.0f * sinf(u * 0.31f + ph * 1.4f);
    r          = glm::clamp(r, kRadiusMin, kRadiusMax);
    float y    = center.y + 19.0f + 6.0f * sinf(u * 0.48f + ph) + 2.2f * sinf(u * 1.05f + ph * 0.7f);
    y          = glm::clamp(y, kSkyYMin, kSkyYMax);
    glm::vec3 p(center.x + cosf(ang) * r + wind.x,
                  y + wind.y,
                  center.z + sinf(ang) * r * 0.92f + wind.z);
    glm::vec2 xz(p.x - center.x, p.z - center.z);
    float     rl = glm::length(xz);
    if (rl > kRadiusMax)
        xz *= kRadiusMax / rl;
    if (rl < kRadiusMin && rl > 1e-4f)
        xz *= kRadiusMin / rl;
    p.x = center.x + xz.x;
    p.z = center.z + xz.y;
    p.y = glm::clamp(p.y, kSkyYMin, kSkyYMax);
    return p;
}

} // namespace

static void setupBirdVertexFormat()
{
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
}

void initBirds()
{
    if (s_bodyVAO != 0u)
        return;
    for (int i = 0; i < kNumBirds; ++i) {
        s_phase[i]  = i * 1.37f + 0.41f * sinf((float)i * 2.1f);
        s_speed[i]  = 0.85f + 0.08f * (i % 5);
        s_rBase[i]  = 12.0f + 2.4f * (float)(i % 7);
    }

    std::vector<float> bodyMesh;
    bodyMesh.reserve(120000);
    appendProfileBody(bodyMesh);
    applyMeshScale(bodyMesh);
    s_bodyVertCount = (GLsizei)(bodyMesh.size() / 8);

    glGenVertexArrays(1, &s_bodyVAO);
    glGenBuffers(1, &s_bodyVBO);
    glBindVertexArray(s_bodyVAO);
    glBindBuffer(GL_ARRAY_BUFFER, s_bodyVBO);
    glBufferData(GL_ARRAY_BUFFER, bodyMesh.size() * sizeof(float), bodyMesh.data(), GL_STATIC_DRAW);
    setupBirdVertexFormat();
    glBindVertexArray(0);

    glGenVertexArrays(1, &s_wingVAO);
    glGenBuffers(1, &s_wingVBO);
    glBindVertexArray(s_wingVAO);
    glBindBuffer(GL_ARRAY_BUFFER, s_wingVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 24000, nullptr, GL_DYNAMIC_DRAW);
    setupBirdVertexFormat();
    glBindVertexArray(0);
}

void drawBirds(Shader& shader, glm::mat4 const& projection, glm::mat4 const& view,
               glm::vec3 const& sceneCenter, unsigned int featherTexture)
{
    if (s_bodyVAO == 0u)
        initBirds();

    const float t = windTimer;
    glm::vec3   wn = globalWindDir;
    if (glm::length(wn) < 1e-4f)
        wn = glm::vec3(1.0f, 0.0f, 0.0f);
    else
        wn = glm::normalize(wn);
    glm::vec3 wind = wn * (globalWindSpeed * 0.022f * sinf(t * 0.35f));

    const bool useFeatherTex = (featherTexture != 0u);

    shader.use();
    shader.setMat4("projection", projection);
    shader.setMat4("view", view);
    shader.setInt("uvUseRemap", 0);
    shader.setVec2("texScale", useFeatherTex ? glm::vec2(3.6f, 2.4f) : glm::vec2(1.0f));
    shader.setInt("texMode", useFeatherTex ? 2 : 0);
    shader.setBool("useObjectColor", false);
    shader.setFloat("alpha", 1.0f);

    if (useFeatherTex) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, featherTexture);
        shader.setInt("texUnit", 0);
    }

    std::vector<float> wingMesh;
    wingMesh.reserve(8000);

    // texMode 2 multiplies albedo by material.diffuse — ~0.1 grey kills the feather map; keep near white.
    glm::vec3 bodyCol(0.10f, 0.10f, 0.12f);
    glm::vec3 wingCol(0.11f, 0.10f, 0.10f);
    glm::vec3 bodyAmb(0.10f, 0.10f, 0.12f);
    glm::vec3 wingAmb(0.11f, 0.10f, 0.10f);
    if (useFeatherTex) {
        bodyCol  = glm::vec3(0.92f, 0.90f, 0.88f);
        wingCol  = glm::vec3(0.90f, 0.88f, 0.86f);
        bodyAmb  = glm::vec3(0.55f, 0.53f, 0.52f);
        wingAmb  = glm::vec3(0.50f, 0.48f, 0.47f);
    }

    for (int i = 0; i < kNumBirds; ++i) {
        float   u       = t * 0.11f * s_speed[i] + s_phase[i];
        float   du      = 0.06f;
        glm::vec3 p0    = birdPosition(u, i, sceneCenter, wind);
        glm::vec3 p1    = birdPosition(u + du, i, sceneCenter, wind);
        glm::vec3 fwd   = p1 - p0;
        float     fLen  = glm::length(fwd);
        if (fLen < 1e-4f)
            fwd = glm::vec3(1.0f, 0.0f, 0.0f);
        else
            fwd /= fLen;

        glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        if (fabsf(glm::dot(fwd, worldUp)) > 0.96f)
            worldUp = glm::vec3(0.0f, 0.0f, 1.0f);
        glm::vec3 right = glm::normalize(glm::cross(worldUp, fwd));
        glm::vec3 up    = glm::cross(fwd, right);

        float wingPhase = 6.2831853f * kFlapHz * t + s_phase[i] * 2.6f + (float)i * 0.55f;
        float innerDeg  = kWingFlapDegMax * sinf(wingPhase);
        float roll        = glm::radians(8.0f * sinf(6.2831853f * kFlapHz * t * 0.45f + s_phase[i]));

        glm::mat4 Rori(1.0f);
        Rori[0] = glm::vec4(right, 0.0f);
        Rori[1] = glm::vec4(up, 0.0f);
        Rori[2] = glm::vec4(fwd, 0.0f);
        Rori[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

        glm::mat4 Rroll = glm::rotate(glm::mat4(1.0f), roll, glm::vec3(0.0f, 0.0f, 1.0f));
        glm::mat4 model = glm::translate(glm::mat4(1.0f), p0) * Rori * Rroll;

        shader.setMat4("model", model);

        if (s_bodyVertCount > 0) {
            shader.setVec3("material.ambient", useFeatherTex ? bodyAmb : bodyCol * 0.40f);
            shader.setVec3("material.diffuse", bodyCol);
            shader.setVec3("material.specular", useFeatherTex ? glm::vec3(0.12f) : glm::vec3(0.22f));
            shader.setFloat("material.shininess", useFeatherTex ? 22.0f : 36.0f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
            glBindVertexArray(s_bodyVAO);
            glDrawArrays(GL_TRIANGLES, 0, s_bodyVertCount);
        }

        size_t nWing = 0;
        buildWingMesh(wingMesh, innerDeg, nWing);
        if (nWing > 0) {
            shader.setVec3("material.ambient", useFeatherTex ? wingAmb : wingCol * 0.50f);
            shader.setVec3("material.diffuse", wingCol);
            shader.setVec3("material.specular", useFeatherTex ? glm::vec3(0.08f) : glm::vec3(0.10f));
            shader.setFloat("material.shininess", useFeatherTex ? 16.0f : 18.0f);
            shader.setVec3("material.emissive", glm::vec3(0.0f));
            glBindVertexArray(s_wingVAO);
            glBindBuffer(GL_ARRAY_BUFFER, s_wingVBO);
            glBufferSubData(GL_ARRAY_BUFFER, 0, wingMesh.size() * sizeof(float), wingMesh.data());
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)nWing);
        }
    }

    if (useFeatherTex)
        glBindTexture(GL_TEXTURE_2D, 0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
