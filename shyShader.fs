#version 330 core
out vec4 FragColor;
in vec3 TexCoords;

uniform float time;
uniform vec3 windDir;
uniform float windSpeed;

float hash(float n) { return fract(sin(n) * 43758.5453123); }

float noise(vec3 x) {
    vec3 p = floor(x);
    vec3 f = fract(x);
    f = f*f*(3.0-2.0*f);
    float n = p.x + p.y*57.0 + 113.0*p.z;
    return mix(mix(mix(hash(n+0.0), hash(n+1.0),f.x),
                   mix(hash(n+57.0), hash(n+58.0),f.x),f.y),
               mix(mix(hash(n+113.0),hash(n+114.0),f.x),
                   mix(hash(n+170.0),hash(n+171.0),f.x),f.y),f.z);
}

float fbm(vec3 p) {
    float f = 0.0;
    f += 0.5000*noise(p); p = p*2.02;
    f += 0.2500*noise(p); p = p*2.03;
    f += 0.1250*noise(p); p = p*2.01;
    f += 0.0625*noise(p);
    return f;
}

void main() {
    vec3 dir = normalize(TexCoords);
    
    // Gradient from deep sky blue to horizon white
    vec3 skyColor = vec3(0.2, 0.5, 0.8);
    vec3 horizonColor = vec3(0.7, 0.8, 0.9);
    vec3 finalSky = mix(horizonColor, skyColor, max(dir.y, 0.0));

    // Clouds drift based on the global wind system
    vec3 windOffset = windDir * time * windSpeed * 0.05;
    float cloudDensity = fbm(dir * 3.0 + windOffset);
    
    // Mask clouds so they don't appear beneath the ground plane
    float cloudMask = smoothstep(-0.1, 0.2, dir.y);
    float clouds = smoothstep(0.4, 0.8, cloudDensity) * cloudMask;

    vec3 cloudColor = vec3(1.0, 1.0, 1.0);
    vec3 finalColor = mix(finalSky, cloudColor, clouds * 0.8);

    FragColor = vec4(finalColor, 1.0);
}