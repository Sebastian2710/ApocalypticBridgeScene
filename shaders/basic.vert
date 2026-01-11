#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;
layout(location=2) in vec2 vTexCoords;

out vec3 fPosition;
out vec3 fNormal;
out vec2 fTexCoords;
out vec4 fPosEye;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() 
{
    // 1. Calculate Eye Space Position first (View * Model * LocalPos)
    fPosEye = view * model * vec4(vPosition, 1.0f);
    
    // 2. Pass it to gl_Position (Projection * EyePos)
    gl_Position = projection * fPosEye; 

    fPosition = vPosition;
    fNormal = vNormal;
    fTexCoords = vTexCoords;
}