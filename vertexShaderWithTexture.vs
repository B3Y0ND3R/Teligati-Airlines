#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out float waterAlphaMod; // pass alpha-modulation signal to fragment shader

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

uniform vec2 texScale;
uniform vec2 texOffset;

uniform int  uvUseRemap;
uniform vec4 uvRect;

uniform int   isWaterSurface;
uniform int   isWaterfall;
uniform int   isWaterStream;
uniform float time;

uniform vec3  fountainCenter;
uniform float basinRadius;

uniform vec3 impactPoints[8];
uniform int numImpacts;

// ── Water surface height ──────────────────────────────────────────────────────
float getWaterHeight(vec2 worldXZ, float t) {
    vec2 d = worldXZ - fountainCenter.xz;
    float r = length(d);
    if (r > basinRadius) return 0.0;
    float fade = 1.0 - smoothstep(basinRadius * 0.85, basinRadius, r);

    float h = 0.005 * sin(r * 8.0  - t * 4.0)
            + 0.004 * sin(r * 14.0 - t * 6.5 + 1.0)
            + 0.003 * sin((d.x + d.y) * 6.0 + t * 3.0);

    for (int i = 0; i < numImpacts; ++i) {
        float di = distance(worldXZ, impactPoints[i].xz);
        if (di < 1.0) {
            float lf = max(0.0, 1.0 - di);
            h += 0.012 * sin(di * 25.0 - t * 15.0) * lf * lf;
        }
    }
    return h * fade;
}

void main()
{
    vec3 pos  = aPos;
    vec3 norm = mat3(transpose(inverse(model))) * aNormal;
    waterAlphaMod = 1.0;

    if (isWaterSurface == 1) {
        // ── Displaced water surface with impact ripples ──────────────────────
        vec4 wp = model * vec4(aPos, 1.0);
        float e  = 0.02;
        float h0 = getWaterHeight(wp.xz, time);
        float hX = getWaterHeight(wp.xz + vec2(e, 0.0), time);
        float hZ = getWaterHeight(wp.xz + vec2(0.0, e), time);
        pos.y += h0;
        vec3 dX = vec3(e, hX - h0, 0.0);
        vec3 dZ = vec3(0.0, hZ - h0, e);
        norm = normalize(cross(dZ, dX));

    } else if (isWaterStream == 1) {
        // ── Rayleigh–Plateau instability + lateral S-wave for streams ────────
        // aPos: cylinder r=0.5, height ±0.5 in LOCAL space (Y = stream axis)
        float yN    = aPos.y;                           // −0.5 … +0.5 along flow
        float angle = atan(aPos.z, aPos.x);
        vec3  outDir = normalize(vec3(aPos.x, 0.0, aPos.z));

        // Primary: periodic pressure bulges (Rayleigh–Plateau)
        float bulge = 0.28 * sin(yN * 22.0 - time * 16.0 + angle * 1.5);

        // Secondary: slower angular variation (thicker on one side than other)
        float swell = 0.12 * sin(yN * 7.0  - time * 5.0 + angle * 3.0);

        // Lateral S-curve: stream snakes left-right gently
        float snakeX = 0.09 * sin(yN * 5.0 - time * 4.0);
        float snakeZ = 0.09 * cos(yN * 6.0 - time * 3.5 + 1.0);

        pos += outDir * (bulge + swell);
        pos.x += snakeX;
        pos.z += snakeZ;

        // Normal perturbation so bulges catch specular light naturally
        norm = normalize(norm + outDir * (bulge + swell) * 6.0);

        // Alpha: thin sections between bulges are more transparent
        waterAlphaMod = 0.55 + 0.45 * (0.5 + 0.5 * sin(yN * 22.0 - time * 16.0));

    } else if (isWaterfall == 1) {
        // ── Cascading waterfall: rivulet breakup, flare, and jagged edges ─────
        float yN    = 0.5 - aPos.y;    // 0 at top → 1 at bottom
        float angle = atan(aPos.z, aPos.x);
        vec3  outDir = normalize(vec3(aPos.x, 0.0, aPos.z));

        // Fixed-angle rivulet shape: some sections bow out (streams), some in (gaps)
        float riv1 = 0.020 * sin(angle * 11.0);
        float riv2 = 0.015 * sin(angle *  6.0 + yN * 2.0);
        float riv3 = 0.010 * sin(angle * 17.0 + yN * 3.5);

        // Vertical pressure wave travels downward 
        float vRipple = 0.008 * sin(yN * 20.0 - time * 13.0);

        // Parabolic outward flare as water arches away from the rim
        float flare = 0.06 * sqrt(yN);

        // Anchor top edge: displacement must be 0 at yN == 0 so it perfectly connects to the rim!
        float anchorMask = smoothstep(0.00, 0.05, yN);

        // Organic irregularity along the round surface
        float surfaceNoise = 0.006 * sin(angle * 22.0 + yN * 8.0 - time * 5.0);
        
        pos += outDir * (riv1 + riv2 + riv3 + vRipple + flare + surfaceNoise) * anchorMask;

        // BOTTOM EDGE breakup
        float botJag = sin(angle * 15.0)       * 0.035
                     + sin(angle * 29.0 + 0.7) * 0.020
                     + sin(angle * 43.0 + 2.1) * 0.010;
        float botMask = max(0.0, 1.0 - (1.0 - yN) * 9.0); // Only affects bottom 11%
        pos.y += botJag * botMask;

        // Slight overall vertical structural wobble (also anchored at top)
        pos.y -= yN * 0.015 * sin(time * 3.0 + angle * 2.0) * anchorMask;

        norm = normalize(norm + outDir * (riv1 + riv2) * 5.0 * anchorMask);

        // Alpha: Static angular rivulets × downward pulses.
        float rivAlpha  = 0.5 + 0.5 * sin(angle * 11.0 + yN * 1.5);
        float flowAlpha = 0.65 + 0.35 * sin(yN * 12.0 - time * 10.0);
        waterAlphaMod = mix(0.35, 1.0, rivAlpha) * (0.8 + 0.2 * flowAlpha);
    }

    FragPos = vec3(model * vec4(pos, 1.0));
    Normal  = norm;

    vec2 tc = aTexCoords;
    if (uvUseRemap != 0)
        tc = uvRect.xy + aTexCoords * (uvRect.zw - uvRect.xy);
    else if (texScale.x < 0.0)
        tc = aTexCoords;
    else
        tc = aTexCoords * texScale + texOffset;
    TexCoords     = tc;
    gl_Position   = projection * view * vec4(FragPos, 1.0);
}