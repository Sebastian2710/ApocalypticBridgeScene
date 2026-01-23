#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec2 vTexCoords;

out vec2 fTexCoords;
out vec4 fPosEye; 

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() 
{
    fPosEye = view * model * vec4(vPosition, 1.0f);
    gl_Position = projection * fPosEye;
    fTexCoords = vTexCoords;
}