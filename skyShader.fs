#version 330 core
out vec4 FragColor;

in vec3 SkyDir;   // 3-D direction (for horizon fade)
in vec2 TexUV;    // pre-computed vertex UV — seam-free

uniform float time;
uniform vec3  windDir;
uniform float windSpeed;
uniform sampler2D skyTex;

void main() {
    vec3 dir = normalize(SkyDir);

    // Wind-driven scrolling: horizontal wind shifts U, tiny vertical component shifts V
    float drift    = time * windSpeed * 0.008;
    vec2  windOff  = vec2(windDir.x, -windDir.z) * drift;
    vec2  uv       = vec2(TexUV.x + windOff.x,
                          TexUV.y + windOff.y * 0.10);

    vec3 skyColor = vec3(texture(skyTex, uv));

    // Fade the underside of the dome to a horizon haze so the ground edge looks clean
    vec3  hazeColor = vec3(0.78, 0.86, 0.93);
    float horizFade = smoothstep(-0.08, 0.06, dir.y);

    FragColor = vec4(mix(hazeColor, skyColor, horizFade), 1.0);
}
