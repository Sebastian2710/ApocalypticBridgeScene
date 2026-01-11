#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec2 vTexCoords;

out vec2 fTexCoords;
out vec4 fPosEye; // <--- NEW: Output for Fog Calculation

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() 
{
    // 1. Calculate the Position in Eye Space
    fPosEye = view * model * vec4(vPosition, 1.0f);

    // 2. Set final position
    gl_Position = projection * fPosEye;

    // 3. Pass texture coords
    fTexCoords = vTexCoords;
}