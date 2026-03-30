#version 330 core
// ── Gouraud fragment shader ───────────────────────────────────────────────────
// Lighting was already computed per-vertex and interpolated to here.
// This shader just outputs the result, optionally combined with a texture.
out vec4 FragColor;

in vec3 GouraudFull;    // full per-vertex lighting (material colours included)
in vec3 GouraudLight;   // pure light factor (for texture modulation)
in vec2 TexCoords;

uniform int        texMode;     // 0=plain colour, 1=simple texture, 2=blended tex+colour
uniform sampler2D  texUnit;
uniform float      alpha;
uniform bool       useObjectColor;
uniform vec3       objectColor;

struct Material {
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
    float shininess;
    vec3  emissive;
};
uniform Material material;

void main()
{
    // Backward-compat path: axes, bounding boxes, etc.
    if (useObjectColor) {
        FragColor = vec4(objectColor, alpha);
        return;
    }

    // texMode 3 = emissive / unlit: texture shown at FULL brightness, no lighting
    if (texMode == 3) {
        FragColor = vec4(vec3(texture(texUnit, TexCoords)), alpha);
        return;
    }

    if (texMode == 1) {
        // Simple texture — lit by per-vertex light factor, no surface colour
        vec3 texColor = vec3(texture(texUnit, TexCoords));
        FragColor = vec4(GouraudLight * texColor, alpha);
    }
    else if (texMode == 2) {
        // Blended texture + surface colour — same as Phong but lighting is per-vertex
        vec3 texColor = vec3(texture(texUnit, TexCoords)) * material.diffuse;
        FragColor = vec4(GouraudLight * texColor, alpha);
    }
    else {
        // Plain material colour — full Gouraud result
        FragColor = vec4(GouraudFull, alpha);
    }
}
