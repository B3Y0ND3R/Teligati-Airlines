#version 330 core
// ── Gouraud vertex shader ─────────────────────────────────────────────────────
// Lighting is computed PER VERTEX here and interpolated across the triangle.
// The fragment shader just outputs the interpolated result.
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 GouraudFull;   // lighting × material (used for texMode = 0)
out vec3 GouraudLight;  // pure light factor, no material colour (used for texMode 1/2)
out vec2 TexCoords;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform vec2 texScale;
uniform int  uvUseRemap;
uniform vec4 uvRect;
uniform vec3 viewPos;

struct Material {
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
    float shininess;
    vec3  emissive;
};
uniform Material material;

struct DirLight {
    vec3 direction;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};
uniform DirLight dirLight;

struct PointLight {
    vec3  position;
    float constant;
    float linear;
    float quadratic;
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
};
#define NR_POINT_LIGHTS 26
uniform PointLight pointLights[NR_POINT_LIGHTS];

struct SpotLight {
    vec3  position;
    vec3  direction;
    float cutOff;
    float constant;
    float linear;
    float quadratic;
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
};
uniform SpotLight spotLight;

uniform bool directLightOn;
uniform bool ambientOn;
uniform bool diffuseOn;
uniform bool specularOn;
uniform bool pointLightOn;
uniform bool spotLightOn;

void main()
{
    vec3 fragPos = vec3(model * vec4(aPos, 1.0));
    vec3 norm    = normalize(mat3(transpose(inverse(model))) * aNormal);
    vec3 viewDir = normalize(viewPos - fragPos);

    vec3 fullColor   = vec3(0.0);   // lighting × material colours
    vec3 lightFactor = vec3(0.0);   // pure light contribution (white material)

    // ── Directional light ────────────────────────────────────────────────────
    if (directLightOn) {
        vec3  lDir = normalize(-dirLight.direction);
        float diff = max(dot(norm, lDir), 0.0);
        vec3  rDir = reflect(-lDir, norm);
        float spec = pow(max(dot(viewDir, rDir), 0.0), material.shininess);

        vec3 amb = ambientOn  ? dirLight.ambient  * 1.0        : vec3(0.0);
        vec3 dif = diffuseOn  ? dirLight.diffuse  * diff       : vec3(0.0);
        vec3 spe = specularOn ? dirLight.specular * spec       : vec3(0.0);

        lightFactor += amb + dif;
        fullColor   += amb * material.ambient
                     + dif * material.diffuse
                     + spe * material.specular;
    }

    // ── Point lights ─────────────────────────────────────────────────────────
    if (pointLightOn) {
        for (int i = 0; i < NR_POINT_LIGHTS; i++) {
            vec3  pDir  = normalize(pointLights[i].position - fragPos);
            float pDiff = max(dot(norm, pDir), 0.0);
            vec3  pRef  = reflect(-pDir, norm);
            float pSpec = pow(max(dot(viewDir, pRef), 0.0), material.shininess);
            float dist  = length(pointLights[i].position - fragPos);
            float att   = 1.0 / (pointLights[i].constant
                               + pointLights[i].linear    * dist
                               + pointLights[i].quadratic * dist * dist);

            vec3 pa = ambientOn  ? pointLights[i].ambient  * att           : vec3(0.0);
            vec3 pd = diffuseOn  ? pointLights[i].diffuse  * pDiff * att   : vec3(0.0);
            vec3 ps = specularOn ? pointLights[i].specular * pSpec * att   : vec3(0.0);

            lightFactor += pa + pd;
            fullColor   += pa * material.ambient
                         + pd * material.diffuse
                         + ps * material.specular;
        }
    }

    // ── Spot light ───────────────────────────────────────────────────────────
    if (spotLightOn) {
        vec3  sDir  = normalize(spotLight.position - fragPos);
        float theta = dot(sDir, normalize(-spotLight.direction));
        float dist  = length(spotLight.position - fragPos);
        float att   = 1.0 / (spotLight.constant
                           + spotLight.linear    * dist
                           + spotLight.quadratic * dist * dist);

        vec3 sa = ambientOn ? spotLight.ambient * att : vec3(0.0);
        lightFactor += sa;
        fullColor   += sa * material.ambient;

        if (theta > spotLight.cutOff) {
            float intensity = clamp(theta, 0.0, 1.0);
            float sDiff = max(abs(dot(norm, sDir)), 0.0);
            vec3  sRef  = reflect(-sDir, norm);
            float sSpec = pow(max(dot(viewDir, sRef), 0.0), material.shininess);

            vec3 sd = diffuseOn  ? spotLight.diffuse  * sDiff * att * intensity : vec3(0.0);
            vec3 ss = specularOn ? spotLight.specular * sSpec * att * intensity : vec3(0.0);

            lightFactor += sd;
            fullColor   += sd * material.diffuse + ss * material.specular;
        }
    }

    GouraudFull  = fullColor + material.emissive;
    GouraudLight = lightFactor;

    vec2 tc = aTexCoords;
    if (uvUseRemap != 0)
        tc = uvRect.xy + aTexCoords * (uvRect.zw - uvRect.xy);
    else if (texScale.x < 0.0)
        tc = aTexCoords;
    else
        tc = aTexCoords * texScale;
    TexCoords = tc;

    gl_Position = projection * view * vec4(fragPos, 1.0);
}
