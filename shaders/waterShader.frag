// waterShader.frag
#version 410 core

in vec2 fTexCoords;
in vec4 fPosEye; // <--- MAKE SURE YOU ADD THIS INPUT (Pass it from Vertex Shader!)
out vec4 fColor;

uniform sampler2D diffuseTexture;
uniform float time;

// Match the logic from basic.frag
float fogDensity = 0.05f; 
vec4 fogColor = vec4(0.02f, 0.02f, 0.05f, 1.0f); 

void main() 
{
    // 1. Water Animation
    vec2 movingCoords = fTexCoords;
    movingCoords.x += time * 0.03;
    movingCoords.y += time * 0.01;
    vec4 waterColor = texture(diffuseTexture, movingCoords);
    
    // 2. Exponential Fog (Same as Teapot)
    // This makes the far-away water turn black/dark blue
    float fragmentDistance = length(fPosEye.xyz);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
    fogFactor = clamp(fogFactor, 0.0f, 1.0f);

    // 3. Mix
    fColor = mix(fogColor, waterColor, fogFactor);
    
    // Optional: Keep transparency
    fColor.a = 0.9f; 
}