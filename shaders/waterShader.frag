#version 410 core

in vec2 fTexCoords;
in vec4 fPosEye; 
out vec4 fColor;

uniform sampler2D diffuseTexture;
uniform float time;

float fogDensity = 0.0f; 
vec4 fogColor = vec4(0.02f, 0.02f, 0.05f, 1.0f); 

void main() 
{
    vec2 movingCoords = fTexCoords;
    movingCoords.x += time * 0.03;
    movingCoords.y += time * 0.01;
    vec4 waterColor = texture(diffuseTexture, movingCoords);

    float fragmentDistance = length(fPosEye.xyz);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
    fogFactor = clamp(fogFactor, 0.0f, 1.0f);

    fColor = mix(fogColor, waterColor, fogFactor);
    fColor.a = 0.9f; 
}