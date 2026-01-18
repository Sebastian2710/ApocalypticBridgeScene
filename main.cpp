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
#include "SkyBox.hpp" //

#include <iostream>
#include <vector>

// window
gps::Window myWindow;

// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;

// shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

// camera
gps::Camera myCamera(
    glm::vec3(0.0f, 0.0f, 3.0f),
    glm::vec3(0.0f, 0.0f, -10.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLfloat cameraSpeed = 0.1f;

GLboolean pressedKeys[1024];

// models
gps::Model3D teapot; // Keep or remove if you don't want the teapot anymore
gps::Model3D myBridge;
gps::Model3D myCar;
gps::Model3D myCopCar;
gps::Model3D myLightPole;
gps::Model3D myBarrel; // The "Trashcan"
gps::Model3D myMouse;  // The "Rat"
GLfloat angle;

// Skybox
gps::SkyBox mySkyBox;     // Create the SkyBox object
gps::Shader skyboxShader; // Create a shader for the SkyBox

// shaders
gps::Shader myBasicShader;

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

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        }
        else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

bool firstMouse = true;
float lastX = 512.0f; // Center of screen (1024/2)
float lastY = 384.0f; // Center of screen (768/2)
float yaw = -90.0f;   // Face -Z
float pitch = 0.0f;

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
    teapot.LoadModel("models/teapot/teapot20segUT.obj");

    myBridge.LoadModel("models/bridge/Bridge.obj");       // Verified from your image
    myCar.LoadModel("models/car/car.obj");                // Check filename!
    myCar.LoadModel("models/copcar/copcar.obj");
    //myLightPole.LoadModel("models/lightpole/lightpole.obj"); // Check filename!
    myBarrel.LoadModel("models/barrellwithwood/fullbarrel.obj"); // Check filename!
    myMouse.LoadModel("models/mouse/mouse.obj");          // Check filename!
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

GLuint waterTexture;
GLuint waterVAO, waterVBO;
gps::Shader waterShader;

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
    // 1. Load Texture
    waterTexture = loadTexture("textures/water5.png");

    // 2. Load Shader
    waterShader.loadShader("shaders/waterShader.vert", "shaders/waterShader.frag");

    // 3. Create Geometry (A huge flat square)
    // Format: x, y, z, u, v
    float size = 50.0f; // Water size
    float repeat = 20.0f; // How many times the texture repeats

    float vertices[] = {
        // Position            // Texture Coords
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

    // Attribute 0: Position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Attribute 1: Texture Coords
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

void initShaders() {
    myBasicShader.loadShader("shaders/basic.vert", "shaders/basic.frag");

    // Load the Skybox Shader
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

    lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
}

void renderTeapot(gps::Shader shader) {
    shader.useShaderProgram();

    // Update model matrix with rotation
    model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0, 1, 0));
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    // Update normal matrix
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    teapot.Draw(shader);
}

void renderWater(gps::Shader shader) {
    shader.useShaderProgram();

    // 1. ALLOW DEPTH (So teapot is visible)
    glEnable(GL_DEPTH_TEST);

    // 2. DISABLE CULLING (So water is visible from both sides)
    glDisable(GL_CULL_FACE);

    // Send Matrices
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    glm::mat4 model = glm::mat4(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));

    // Send Time
    float time = glfwGetTime();
    glUniform1f(glGetUniformLocation(shader.shaderProgram, "time"), time);

    // Bind Texture (Use the real water texture now)
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, waterTexture);
    glUniform1i(glGetUniformLocation(shader.shaderProgram, "diffuseTexture"), 0);

    // Draw
    glBindVertexArray(waterVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    // Restore Face Culling for other objects (like the teapot)
    glEnable(GL_CULL_FACE);
}

void renderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Update View Matrix
    view = myCamera.getViewMatrix();

    // Activate Shader
    myBasicShader.useShaderProgram();

    // Update View Matrix Uniform
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // --- 1. RENDER BRIDGE (Static) ---
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, -2.0f, 0.0f)); // Lower to water level
    model = glm::scale(model, glm::vec3(1.0f, 1.0f, 1.0f));      // Adjust scale if needed

    // Send Uniforms
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myBridge.Draw(myBasicShader);

    // --- 2. RENDER LIGHT POLE (Static on Bridge) ---
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(5.0f, -2.0f, 0.0f)); // Move to side of bridge
    // model = glm::scale(model, glm::vec3(0.5f, 0.5f, 0.5f));   // Scale if huge

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myLightPole.Draw(myBasicShader);

    // --- 3. RENDER CAR (Static or Animated later) ---
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.0f, -1.9f, 0.0f)); // Other side

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myCar.Draw(myBasicShader);
    // 3.2 copcar
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.0f, -1.9f, 0.0f)); // Other side

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myCopCar.Draw(myBasicShader);
    // --- 4. RENDER RAT (The Requirement Killer!) ---
    // Exemplifies: Translation, Rotation, Scaling
    float time = glfwGetTime();

    model = glm::mat4(1.0f);

    // A. TRANSLATION: Move in a circle around the center (Radius = 3.0)
    float angle = time * 2.0f; // Speed
    model = glm::translate(model, glm::vec3(3.0f * cos(angle), -1.9f, 3.0f * sin(angle)));

    // B. ROTATION: Rotate to face the direction of movement
    // The negative angle makes it face tangent to the circle
    model = glm::rotate(model, -angle, glm::vec3(0.0f, 1.0f, 0.0f));

    // C. SCALING: "Breathing" effect (Pulse size)
    float scaleVal = 0.2f + 0.05f * sin(time * 10.0f); // Base size 0.2, oscillates
    model = glm::scale(model, glm::vec3(scaleVal, scaleVal, scaleVal));

    // Send uniforms
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myMouse.Draw(myBasicShader);

    // --- 5. RENDER BARREL/FIRE ---
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, -2.0f, 5.0f));
    // OPTIONAL: Simple "Flicker" Scale for the barrel to simulate fire chaos
    // float flicker = 1.0f + 0.01f * sin(time * 30.0f);
    // model = glm::scale(model, glm::vec3(1.0f, flicker, 1.0f));

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    myBarrel.Draw(myBasicShader);

    // --- Draw SkyBox and Water Last ---
    mySkyBox.Draw(skyboxShader, view, projection);
    renderWater(waterShader);
}

void cleanup() {
    myWindow.Delete();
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
    initUniforms();
    setWindowCallbacks();

    glCheckError();
    // application loop
    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();

    return EXIT_SUCCESS;
}