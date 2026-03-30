#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform vec3 viewPos;

// texMode: 0 = no texture (plain color), 1 = simple texture, 2 = blended texture+color
uniform int  texMode;
uniform sampler2D texUnit;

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

// useObjectColor / objectColor kept for backward compat (unused in tex path)
uniform bool useObjectColor;
uniform vec3 objectColor;
uniform float alpha;

// Resolve the base colour/texture for this fragment
vec3 resolveColor()
{
    if (texMode == 1)
        return vec3(texture(texUnit, TexCoords));                    // pure texture
    else if (texMode == 2)
        return vec3(texture(texUnit, TexCoords)) * material.diffuse; // blended
    else
        return material.diffuse;                                      // plain colour
}

vec3 resolveAmbient()
{
    if (texMode == 1)
        return vec3(texture(texUnit, TexCoords));
    else if (texMode == 2)
        return vec3(texture(texUnit, TexCoords)) * material.ambient;
    else
        return material.ambient;
}

// Light calculation helpers 
vec3 CalcDirLight(vec3 normal, vec3 viewDir)
{
    vec3 lightDir   = normalize(-dirLight.direction);
    float diff      = max(dot(normal, lightDir), 0.0);
    vec3  reflectDir= reflect(-lightDir, normal);
    float spec      = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    vec3 amb  = dirLight.ambient  * resolveAmbient();
    vec3 dif  = dirLight.diffuse  * diff * resolveColor();
    vec3 spe  = dirLight.specular * spec * material.specular;

    if (!ambientOn)  amb = vec3(0.0);
    if (!diffuseOn)  dif = vec3(0.0);
    if (!specularOn) spe = vec3(0.0);

    return amb + dif + spe;
}

vec3 CalcPointLight(PointLight light, vec3 normal, vec3 viewDir)
{
    vec3  lightDir   = normalize(light.position - FragPos);
    float diff       = max(dot(normal, lightDir), 0.0);
    vec3  reflectDir = reflect(-lightDir, normal);
    float spec       = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

    float dist       = length(light.position - FragPos);
    float attenuation= 1.0 / (light.constant + light.linear * dist + light.quadratic * dist * dist);

    vec3 amb  = light.ambient  * resolveAmbient()  * attenuation;
    vec3 dif  = light.diffuse  * diff * resolveColor() * attenuation;
    vec3 spe  = light.specular * spec * material.specular * attenuation;

    if (!ambientOn)  amb = vec3(0.0);
    if (!diffuseOn)  dif = vec3(0.0);
    if (!specularOn) spe = vec3(0.0);

    return amb + dif + spe;
}

vec3 CalcSpotLight(vec3 normal, vec3 viewDir)
{
    vec3  lightDir   = normalize(spotLight.position - FragPos);
    float theta      = dot(lightDir, normalize(-spotLight.direction));
    float dist       = length(spotLight.position - FragPos);
    float attenuation= 1.0 / (spotLight.constant + spotLight.linear * dist + spotLight.quadratic * dist * dist);

    vec3 amb = spotLight.ambient * resolveAmbient() * attenuation;
    if (!ambientOn) amb = vec3(0.0);

    if (theta > spotLight.cutOff)
    {
        float intensity  = clamp(theta, 0.0, 1.0);
        float diff       = max(abs(dot(normal, lightDir)), 0.0);
        vec3  reflectDir = reflect(-lightDir, normal);
        float spec       = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);

        vec3 dif = spotLight.diffuse  * diff * resolveColor()      * attenuation * intensity;
        vec3 spe = spotLight.specular * spec * material.specular   * attenuation * intensity;

        if (!diffuseOn)  dif = vec3(0.0);
        if (!specularOn) spe = vec3(0.0);

        return amb + dif + spe;
    }
    return amb;
}

void main()
{
    // Backward-compat: if useObjectColor, bypass all lighting (axes etc.)
    if (useObjectColor)
    {
        FragColor = vec4(objectColor, alpha);
        return;
    }

    // texMode 3 = emissive / unlit: texture shown at FULL brightness, no lighting
    if (texMode == 3)
    {
        FragColor = vec4(vec3(texture(texUnit, TexCoords)), alpha);
        return;
    }

    vec3 norm    = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 result = vec3(0.0);

    if (directLightOn)  result += CalcDirLight(norm, viewDir);
    if (pointLightOn)   for (int i = 0; i < NR_POINT_LIGHTS; i++)
                            result += CalcPointLight(pointLights[i], norm, viewDir);
    if (spotLightOn)    result += CalcSpotLight(norm, viewDir);

    result += material.emissive;

    FragColor = vec4(result, alpha);
}