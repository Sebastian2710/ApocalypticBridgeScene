#if defined (__APPLE__)
#define GLFW_INCLUDE_GLCOREARB
#define GL_SILENCE_DEPRECATION
#else
#define GLEW_STATIC
#include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"
#include "SkyBox.hpp" 

#include <iostream>
#include <vector>

// window
gps::Window myWindow;

// shadow
GLuint shadowMapFBO;
GLuint depthMapTexture;
const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;
gps::Shader depthMapShader;
glm::mat4 lightSpaceTrMatrix;

// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;

// poly view
GLint isPolygonalLoc;
GLint isPolygonal = 0;

// shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

// camera
gps::Camera myCamera(
    glm::vec3(1.0f, 3.0f, -3.0f),
    glm::vec3(0.0f, 0.0f, 10.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLfloat cameraSpeed = 0.1f;
GLboolean pressedKeys[1024];

// models
gps::Model3D myScene;
gps::Model3D myMouse;  
gps::Model3D myFire;
gps::Model3D myBarrel;
GLfloat angle;

// Skybox
gps::SkyBox mySkyBox;   
gps::Shader skyboxShader; 

// shaders
gps::Shader myBasicShader;

// animation
bool startAnimation = false;
float animStartTime = 0.0f;

// water
GLuint waterTexture;
GLuint waterVAO, waterVBO;
gps::Shader waterShader;

// initial camera
bool firstMouse = true;
float lastX = 512.0f;
float lastY = 384.0f;
float yaw = 90.0f;
float pitch = 0.0f;

GLenum glCheckError_(const char* file, int line)
{
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
        case GL_INVALID_ENUM: error = "INVALID_ENUM"; break;
        case GL_INVALID_VALUE: error = "INVALID_VALUE"; break;
        case GL_INVALID_OPERATION: error = "INVALID_OPERATION"; break;
        case GL_OUT_OF_MEMORY: error = "OUT_OF_MEMORY"; break;
        case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

void windowResizeCallback(GLFWwindow* window, int width, int height) {
    fprintf(stdout, "Window resized! New width: %d , and height: %d\n", width, height);
    glViewport(0, 0, width, height);
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }
    if (key == GLFW_KEY_T && action == GLFW_PRESS) {
        static bool wireframe = false;
        wireframe = !wireframe;

        if (wireframe) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        }
        else {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }
    }
    
    if (key == GLFW_KEY_P && action == GLFW_PRESS) {
        // Toggle the state
        isPolygonal = !isPolygonal;

        // Ensure we are in Fill mode (not Point mode) so the faces render
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }

    if (key == GLFW_KEY_M && action == GLFW_PRESS) {
        startAnimation = !startAnimation;
        if (startAnimation) {
            animStartTime = (float)glfwGetTime(); // Reset timer
        }
    }
    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        }
        else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // Reversed: y-coordinates range from bottom to top
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    // Constrain pitch to prevent screen flipping
    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    myCamera.rotate(pitch, yaw);
}

struct Collider {
    glm::vec3 position;
    float radius;
};
std::vector<Collider> colliders;

void initColliders() {
    // 1. The Teapot (Center of the world)
    colliders.push_back({ glm::vec3(0.0f, 0.0f, 0.0f), 0.75f });
}

bool checkCollision(glm::vec3 cameraPos) {
    // Give the camera a physical size (so you don't clip through walls)
    float cameraRadius = 0.5f;

    for (const auto& box : colliders) {
        // Calculate distance between Camera and this specific Collider
        float distance = glm::length(cameraPos - box.position);

        // If distance is less than the sum of radii, we hit it
        if (distance < (box.radius + cameraRadius)) {
            return true;
        }
    }
    return false;
}

void processMovement() {
    // Save current position in case we need to revert
    glm::vec3 oldPosition = myCamera.getPosition();
    bool collided = false;

    if (pressedKeys[GLFW_KEY_W]) {
        myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
        // Check collision immediately after moving
        if (checkCollision(myCamera.getPosition())) {
            myCamera.setPosition(oldPosition); // Undo move
        }
    }

    if (pressedKeys[GLFW_KEY_S]) {
        myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
        if (checkCollision(myCamera.getPosition())) {
            myCamera.setPosition(oldPosition);
        }
    }

    if (pressedKeys[GLFW_KEY_A]) {
        myCamera.move(gps::MOVE_LEFT, cameraSpeed);
        if (checkCollision(myCamera.getPosition())) {
            myCamera.setPosition(oldPosition);
        }
    }

    if (pressedKeys[GLFW_KEY_D]) {
        myCamera.move(gps::MOVE_RIGHT, cameraSpeed);
        if (checkCollision(myCamera.getPosition())) {
            myCamera.setPosition(oldPosition);
        }
    }

    // Rotation keys (Q and E) don't change position, so no collision check needed
    if (pressedKeys[GLFW_KEY_Q]) {

        yaw -= 1.0f; // Rotate Camera Left

        myCamera.rotate(pitch, yaw);

    }

    if (pressedKeys[GLFW_KEY_E]) {

        yaw += 1.0f; // Rotate Camera Right

        myCamera.rotate(pitch, yaw);

    }

    glm::vec3 currentPos = myCamera.getPosition();

    // The water is at y = -2.0f. 
    // We add +1.0f so your "eyes" stay above the water (simulating standing height)
    float waterSurface = -2.0f;
    float eyeHeight = 0.3f;

    if (currentPos.y < (waterSurface + eyeHeight)) {
        // Snap the camera back to the surface level
        currentPos.y = waterSurface + eyeHeight;
        myCamera.setPosition(currentPos);
    }
}

void initOpenGLWindow() {
    myWindow.Create(1024, 768, "OpenGL Project Core");
}

void setWindowCallbacks() {
    glfwSetWindowSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST); // enable depth-testing
    glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
    glEnable(GL_CULL_FACE); // cull face
    glCullFace(GL_BACK); // cull back face
    glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void initModels() {

    myScene.LoadModel("models/scene/scene.obj");       // Verified from your image
    myMouse.LoadModel("models/mouse/mouse.obj");          // Check filename!
    myFire.LoadModel("models/fire/fire.obj");
    myBarrel.LoadModel("models/barrellwithwood/fullbarrel.obj");
    // --- LOAD SKYBOX ---
    // Ensure you have a folder named 'skybox' with these 6 images inside!
    std::vector<const GLchar*> faces;
    faces.push_back("skybox/Right.png");
    faces.push_back("skybox/Left.png");
    faces.push_back("skybox/Top.png");
    faces.push_back("skybox/Bottom.png");
    faces.push_back("skybox/Back.png");
    faces.push_back("skybox/Front.png");

    mySkyBox.Load(faces); //
}

GLuint loadTexture(const char* fileName) {
    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // Set texture wrapping parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); // Repeat so it tiles
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, nrChannels;
    unsigned char* data = stbi_load(fileName, &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else {
        std::cout << "Failed to load texture: " << fileName << std::endl;
    }
    stbi_image_free(data);
    return textureID;
}

void initWater() {

    waterTexture = loadTexture("models/textures/water5.png");
    waterShader.loadShader("shaders/waterShader.vert", "shaders/waterShader.frag");

    float size = 50.0f; 
    float repeat = 20.0f; 

    float vertices[] = {
        -size, -2.0f, -size,   0.0f, 0.0f,
         size, -2.0f, -size,   repeat, 0.0f,
         size, -2.0f,  size,   repeat, repeat,

        -size, -2.0f, -size,   0.0f, 0.0f,
         size, -2.0f,  size,   repeat, repeat,
        -size, -2.0f,  size,   0.0f, repeat
    };

    glGenVertexArrays(1, &waterVAO);
    glGenBuffers(1, &waterVBO);

    glBindVertexArray(waterVAO);
    glBindBuffer(GL_ARRAY_BUFFER, waterVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

void initShaders() {
    myBasicShader.loadShader("shaders/basic.vert", "shaders/basic.frag");
    depthMapShader.loadShader("shaders/depthMap.vert", "shaders/depthMap.frag");
    skyboxShader.loadShader("shaders/skyboxShader.vert", "shaders/skyboxShader.frag"); //
}

void initUniforms() {
    myBasicShader.useShaderProgram();

    model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f));
    modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");

    view = myCamera.getViewMatrix();
    viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

    projection = glm::perspective(glm::radians(45.0f),
        (float)myWindow.getWindowDimensions().width / (float)myWindow.getWindowDimensions().height,
        0.1f, 1000.0f);
    projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
    lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

    lightColor = glm::vec3(0.3f, 0.3f, 0.5f);
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

    isPolygonalLoc = glGetUniformLocation(myBasicShader.shaderProgram, "isPolygonal");
    glUniform1i(isPolygonalLoc, isPolygonal);
    
    // street lamp spotlight
    glm::vec3 spotLightPos = glm::vec3(1.705f, 3.18f, -1.73f);
    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "spotLightPos"), 1, glm::value_ptr(spotLightPos));

    glm::vec3 spotLightDir = glm::vec3(0.0f, -1.0f, 0.0f);
    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "spotLightDir"), 1, glm::value_ptr(spotLightDir));

    glm::vec3 spotLightColor = glm::vec3(1.0f, 0.8f, 0.4f);
    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "spotLightColor"), 1, glm::value_ptr(spotLightColor));
}

void renderWater(gps::Shader shader) {
    shader.useShaderProgram();

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    glm::mat4 model = glm::mat4(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

    float time = glfwGetTime();
    glUniform1f(glGetUniformLocation(shader.shaderProgram, "time"), time);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, waterTexture);
    glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);

    glBindVertexArray(waterVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glEnable(GL_CULL_FACE);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0); 
}

glm::mat4 computeLightSpaceTrMatrix() {
    glm::vec3 lightPos = glm::vec3(1.705f, 3.18f, -1.73f);
    glm::vec3 lightTarget = glm::vec3(1.705f, 0.0f, -1.73f);
    glm::mat4 lightView = glm::lookAt(lightPos, lightTarget, glm::vec3(0.0f, 0.0f, -1.0f));
    glm::mat4 lightProjection = glm::perspective(glm::radians(130.0f), 1.0f, 0.1f, 50.0f);
    return lightProjection * lightView;
}

// Helper function to render all shadow-casting objects
void drawObjects(gps::Shader shader, bool depthPass) {
    shader.useShaderProgram();

    double currentTime = glfwGetTime();

    // populated bridge
    glm::mat4 modelBridge = glm::mat4(1.0f);
    modelBridge = glm::translate(modelBridge, glm::vec3(0.0f, -2.0f, 0.0f));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelBridge));
    if (!depthPass) {
        glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelBridge))));
    }
    glDisable(GL_CULL_FACE);
    myScene.Draw(shader);
    glEnable(GL_CULL_FACE);

    // barrel
    glm::mat4 modelBarrel = glm::mat4(1.0f);
    modelBarrel = glm::translate(modelBarrel, glm::vec3(-1.4f, 2.34f, 1.23f));
    modelBarrel = glm::scale(modelBarrel, glm::vec3(0.003f));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelBarrel));
    if (!depthPass) {
        glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelBarrel))));
    }
    myBarrel.Draw(shader);

    // mouse 1 - translate
    glm::mat4 modelMouse1 = glm::mat4(1.0f);
    float speed = 0.3f;
    float zPos = sin(currentTime * speed) * 10.0f;
    modelMouse1 = glm::translate(modelMouse1, glm::vec3(0.0f, 2.647f, zPos));
    if (cos(currentTime * speed) < 0) {
        modelMouse1 = glm::rotate(modelMouse1, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    }
    modelMouse1 = glm::scale(modelMouse1, glm::vec3(0.025f));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMouse1));
    if (!depthPass) {
        glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelMouse1))));
    }
    myMouse.Draw(shader);

    // mouse 2 - scale
    glm::mat4 modelMouse2 = glm::mat4(1.0f);
    modelMouse2 = glm::translate(modelMouse2, glm::vec3(-1.4f, 2.635f, -0.45f));
    modelMouse2 = glm::rotate(modelMouse2, glm::radians(135.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    float scaleVal = 0.03f + 0.02f * sin(currentTime * 2.0f);
    modelMouse2 = glm::scale(modelMouse2, glm::vec3(scaleVal));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMouse2));
    if (!depthPass) {
        glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelMouse2))));
    }
    myMouse.Draw(shader);

    // mouse 3 - rotate
    glm::mat4 modelMouse3 = glm::mat4(1.0f);
    glm::vec3 barrelPos = glm::vec3(0.73f, 2.34f, -1.2f);
    modelMouse3 = glm::translate(modelMouse3, barrelPos);
    modelMouse3 = glm::rotate(modelMouse3, (float)currentTime * 2.0f, glm::vec3(0.0f, 1.0f, 0.0f));
    modelMouse3 = glm::translate(modelMouse3, glm::vec3(0.2f, 0.0f, 0.0f));
    modelMouse3 = glm::rotate(modelMouse3, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    modelMouse3 = glm::scale(modelMouse3, glm::vec3(0.03f));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMouse3));
    if (!depthPass) {
        glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelMouse3))));
    }
    myMouse.Draw(shader);
}

void renderScene() {
    double currentTime = glfwGetTime();

    // shadow mapping
    depthMapShader.useShaderProgram();
    glm::mat4 lightSpaceMatrix = computeLightSpaceTrMatrix();
    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);

    glDisable(GL_CULL_FACE);
    drawObjects(depthMapShader, true);
    glEnable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);


    // light
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    myBasicShader.useShaderProgram();

    view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniform1i(isPolygonalLoc, isPolygonal);

    glUniformMatrix4fv(glGetUniformLocation(myBasicShader.shaderProgram, "lightSpaceTrMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "shadowMap"), 3);

    drawObjects(myBasicShader, false);

    // fire (pointlight)
    float fireScale = 1.0f + 0.3f * sin(currentTime * 10.0f);
    float flickerLight = 0.8f + 0.2f * sin(currentTime * 10.0f) + 0.1f * sin(currentTime * 23.0f);

    glm::vec3 targetPos = glm::vec3(-1.4f, 2.34f, 1.23f);
    glm::vec3 visualOffset = glm::vec3(0.0f, 0.25f, 0.55f);

    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "pointLightPos"), 1, glm::value_ptr(targetPos + glm::vec3(0.0f, 0.5f, 0.0f)));
    glm::vec3 fireColor = glm::vec3(1.0f, 0.4f, 0.0f) * flickerLight;
    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "pointLightColor"), 1, glm::value_ptr(fireColor));

    glm::mat4 modelFire = glm::mat4(1.0f);
    modelFire = glm::translate(modelFire, targetPos + visualOffset);
    modelFire = glm::scale(modelFire, glm::vec3(0.2f, 0.2f, 0.2f));
    modelFire = glm::scale(modelFire, glm::vec3(1.0f, fireScale, 1.0f));

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(modelFire));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(glm::mat3(glm::inverseTranspose(view * modelFire))));

    glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "isFire"), 1);
    myFire.Draw(myBasicShader);
    glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "isFire"), 0);

    mySkyBox.Draw(skyboxShader, view, projection);
    renderWater(waterShader);
}

void cleanup() {
    myWindow.Delete();
}

void initFBO() {
    glGenFramebuffers(1, &shadowMapFBO);

    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
        SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);

    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    glBindFramebuffer(GL_FRAMEBUFFER, 0); 
}

void updateCameraAnimation() {
    if (!startAnimation) return;

    double currentTime = glfwGetTime();
    float t = (float)(currentTime - animStartTime);

    // stage 1
    if (t < 5.0f) {
        float progress = t / 5.0f;

        glm::vec3 startPos = glm::vec3(0.0f, 3.5f, -12.0f);
        float startYaw = 75.0f;
        float startPitch = 0.0f;

        glm::vec3 endPos = glm::vec3(1.5f, 3.5f, -1.0f);
        float endYaw = 105.0f;
        float endPitch = -10.0f;

        glm::vec3 currentPos = glm::mix(startPos, endPos, progress);
        float currentYaw = glm::mix(startYaw, endYaw, progress);
        float currentPitch = glm::mix(startPitch, endPitch, progress);

        myCamera.setPosition(currentPos);
        myCamera.rotate(currentPitch, currentYaw);
    }
    // stage 2
    else if (t >= 5.0f && t < 9.0f) {
        float progress = (t - 5.0f) / 4.0f;

        glm::vec3 startPos = glm::vec3(1.5f, 3.5f, -1.0f);
        float startYaw = 105.0f;
        float startPitch = -10.0f;

        glm::vec3 endPos = glm::vec3(-1.3f, 3.1f, 1.7f);
        float endYaw = 135.0f;
        float endPitch = -20.0f;

        glm::vec3 currentPos = glm::mix(startPos, endPos, progress);
        float currentYaw = glm::mix(startYaw, endYaw, progress);
        float currentPitch = glm::mix(startPitch, endPitch, progress);

        myCamera.setPosition(currentPos);
        myCamera.rotate(currentPitch, currentYaw);
    }
    // stage 3
    else if (t >= 9.0f && t < 12.0f) {
        float progress = (t - 9.0f) / 3.0f;

        glm::vec3 pos = glm::vec3(-1.3f, 3.1f, 1.7f); 
        float startYaw = 135.0f;
        float startPitch = -20.0f;

        float endYaw = 300.0f;
        float endPitch = -5.0f;

        float currentYaw = glm::mix(startYaw, endYaw, progress);
        float currentPitch = glm::mix(startPitch, endPitch, progress);

        myCamera.setPosition(pos);
        myCamera.rotate(currentPitch, currentYaw);
    }
    else {
        startAnimation = false;
    }
}

int main(int argc, const char* argv[]) {

    try {
        initOpenGLWindow();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initModels();
    initColliders();
    initWater();
    initShaders();
    initFBO();
    initUniforms();
    setWindowCallbacks();

    glCheckError();

    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        if (startAnimation) {
            updateCameraAnimation(); 
        }
        else {
            processMovement();       
        }
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();

    return EXIT_SUCCESS;
}