#version 410 core

in vec3 textureCoordinates;
out vec4 fColor;

uniform samplerCube skybox;

// Use your Dark Night Color
vec4 fogColor = vec4(0.02f, 0.02f, 0.05f, 1.0f); 

void main()
{
    // 1. TEXTURE LOOKUP (Unchanged, keeps the moon where you put it)
    vec4 skyColor = texture(skybox, textureCoordinates);

    // 2. ROTATION CORRECTION
    // We rotate the coordinates to find the "True World Y" (Up).
    // Angle must match your C++ rotation (30 degrees).
    float angle = radians(-30.0f); 
    float c = cos(angle);
    float s = sin(angle);

    // Rotated Y formula: y' = y*cos + z*sin (for X-axis rotation)
    // This makes the fog 'ignore' the skybox tilt.
    vec3 rotatedCoords = vec3(textureCoordinates.x,
                              textureCoordinates.y * c + textureCoordinates.z * s,
                              -textureCoordinates.y * s + textureCoordinates.z * c);
    
    // Get the height from the corrected coordinates
    float height = normalize(rotatedCoords).y;

    // 3. FOG CALCULATION (Taller & Smoother)
    // We use a lower density value here.
    // 20.0 = Short/Sharp
    // 4.0  = Tall/Smooth
    float fogDensity = 1.0f; 
    
    float fogFactor = 1.0f - exp(-height * fogDensity);
    
    // Clamp to ensure valid range
    fogFactor = clamp(fogFactor, 0.0f, 1.0f);

    // 4. MIX
    fColor = mix(fogColor, skyColor, fogFactor);
}