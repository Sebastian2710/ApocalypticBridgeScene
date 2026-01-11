#version 410 core

layout (location = 0) in vec3 vertexPosition;
out vec3 textureCoordinates;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model; // We will now use this!

void main()
{
    vec4 tempPos = projection * view * vec4(vertexPosition, 1.0);
    gl_Position = tempPos.xyww;
    
    // OLD: textureCoordinates = vertexPosition;
    // NEW: Apply the model rotation to the texture lookup
    textureCoordinates = vec3(model * vec4(vertexPosition, 1.0)); 
}