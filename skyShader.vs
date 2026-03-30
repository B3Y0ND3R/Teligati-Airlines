#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;   // vertex UV from sphereTexVAO

out vec3 SkyDir;   // 3-D direction for horizon fade
out vec2 TexUV;    // pre-built vertex UV — no atan2 seam

uniform mat4 projection;
uniform mat4 view;

void main() {
    SkyDir      = aPos;
    TexUV       = aTexCoords;
    mat4 staticView = mat4(mat3(view));
    vec4 pos    = projection * staticView * vec4(aPos, 1.0);
    gl_Position = pos.xyww;
}
