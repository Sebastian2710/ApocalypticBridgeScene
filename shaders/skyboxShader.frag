#version 410 core

in vec3 textureCoordinates;
out vec4 fColor;

uniform samplerCube skybox;

vec4 fogColor = vec4(0.02f, 0.02f, 0.05f, 1.0f); 

void main()
{
    vec4 skyColor = texture(skybox, textureCoordinates);
    float angle = radians(-30.0f); 
    float c = cos(angle);
    float s = sin(angle);
    vec3 rotatedCoords = vec3(textureCoordinates.x,
                              textureCoordinates.y * c + textureCoordinates.z * s,
                              -textureCoordinates.y * s + textureCoordinates.z * c);
    float height = normalize(rotatedCoords).y;
    float fogDensity = 1.0f; 
    float fogFactor = 1.0f - exp(-height * fogDensity);
    
    fogFactor = clamp(fogFactor, 0.0f, 1.0f);
    fColor = mix(fogColor, skyColor, fogFactor);
}