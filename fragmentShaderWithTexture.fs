#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in float waterAlphaMod;

uniform vec3 viewPos;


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
#define NR_POINT_LIGHTS 41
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


uniform bool useObjectColor;
uniform vec3 objectColor;
uniform float alpha;

uniform int  isWater;
uniform int  isWaterStream;
uniform int  isWaterfall;
uniform int  isWaterSurface;
uniform float time;

uniform vec3 fountainCenter;
uniform float basinRadius;
vec3 resolveColor()
{
    if (texMode == 1)
        return vec3(texture(texUnit, TexCoords));                   
    else if (texMode == 2)
        return vec3(texture(texUnit, TexCoords)) * material.diffuse;
    else
        return material.diffuse;                                    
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
    if (isWaterSurface == 1) {
        if (distance(FragPos.xz, fountainCenter.xz) > basinRadius) {
            discard;
        }
    }

    if (useObjectColor)
    {
        FragColor = vec4(objectColor, alpha);
        return;
    }


    if (texMode == 3)
    {
        FragColor = vec4(vec3(texture(texUnit, TexCoords)), alpha);
        return;
    }

    if (texMode == 4)
    {
        FragColor = vec4(vec3(texture(texUnit, TexCoords)) * material.diffuse, alpha);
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

    float finalAlpha = alpha * waterAlphaMod;

    // Water-specific Fresnel + shimmer enhancement
    if (isWater == 1 || isWaterStream == 1) {
        float fresnel = pow(1.0 - max(dot(viewDir, norm), 0.0), 3.0);
        vec3 reflTint = vec3(0.7, 0.85, 1.0);
        result = mix(result, reflTint * 0.8, fresnel * 0.4);

        vec3 lightDir = normalize(-dirLight.direction);
        vec3 halfDir  = normalize(lightDir + viewDir);
        float shimmer = pow(max(dot(norm, halfDir), 0.0), 256.0);
        shimmer *= (0.85 + 0.15 * sin(time * 12.0 + FragPos.x * 8.0 + FragPos.z * 6.0));
        result += vec3(1.0) * shimmer * 0.6;

        finalAlpha = mix(finalAlpha, min(finalAlpha + 0.15, 1.0), fresnel);
    }

    FragColor = vec4(result, finalAlpha);
}