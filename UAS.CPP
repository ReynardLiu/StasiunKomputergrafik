#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>

// =====================================================================
//  PROJECT CASE TEMA 7: STASIUN KERETA MINIATUR
//  [ANGGOTA 1] Camera & Projection Architect
//    - 3D Coordinate Systems & Depth Space (Model, View, Projection + GL_DEPTH_TEST)
//    - Viewing & Projection (glm::lookAt, Perspective / Orthographic toggle, FOV zoom)
//    - Sistem Kamera Virtual Interaktif (WASD + Q/E + Mouse Pitch/Yaw)
//
//  KONTROL:
//   W A S D  : gerak kamera      Q / E : turun / naik
//   Mouse    : lihat sekitar     Scroll: zoom (FOV / Ortho size)
//   P / O    : Perspective / Orthographic
//   ESC      : keluar
// =====================================================================

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// ---------------------------------------------------------------------
// [ANGGOTA 1] Kamera & Proyeksi
// ---------------------------------------------------------------------
glm::vec3 cameraPos   = glm::vec3(0.0f, 8.5f, 16.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);

bool  firstMouse = true;
float yaw   = -90.0f;
float pitch = -26.0f;
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;

float fov = 45.0f;
float orthoSize = 9.5f;

enum ProjectionMode { PERSPECTIVE, ORTHOGRAPHIC };
ProjectionMode currMode = PERSPECTIVE;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

void updateCameraFront() {
    glm::vec3 f;
    f.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    f.y = sin(glm::radians(pitch));
    f.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(f);
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xoffset = (xpos - lastX) * 0.1f;
    float yoffset = (lastY - ypos) * 0.1f;
    lastX = xpos;
    lastY = ypos;

    yaw += xoffset;
    pitch += yoffset;
    // clamping pitch supaya kamera tidak terbalik (hindari gimbal lock)
    pitch = glm::clamp(pitch, -89.0f, 89.0f);
    updateCameraFront();
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    fov = glm::clamp(fov - (float)yoffset * 2.0f, 20.0f, 80.0f);
    orthoSize = glm::clamp(orthoSize - (float)yoffset * 0.7f, 2.5f, 24.0f);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS) currMode = PERSPECTIVE;
    if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) currMode = ORTHOGRAPHIC;

    float speed = 7.5f * deltaTime;
    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cameraPos += speed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cameraPos -= speed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cameraPos -= speed * right;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cameraPos += speed * right;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) cameraPos.y += speed;
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) cameraPos.y -= speed;

    // clamping posisi kamera: tidak tembus tanah dan tidak keluar dari dunia
    cameraPos.x = glm::clamp(cameraPos.x, -30.0f, 30.0f);
    cameraPos.y = glm::clamp(cameraPos.y, 0.4f, 24.0f);
    cameraPos.z = glm::clamp(cameraPos.z, -30.0f, 30.0f);
}

// ---------------------------------------------------------------------
// Shader minimal untuk transformasi koordinat (Model, View, Projection)
// ---------------------------------------------------------------------
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main()
    {
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;

    uniform vec3 objectColor;

    void main()
    {
        FragColor = vec4(objectColor, 1.0);
    }
)";

// ---------------------------------------------------------------------
// Main: Inisialisasi, Transformasi Ruang 3D, Kamera & Proyeksi
// ---------------------------------------------------------------------
int main() {
    std::cout << "=====================================================\n";
    std::cout << "   STASIUN KERETA MINIATUR - ANGGOTA 1 (KAMERA/PROJ) \n";
    std::cout << "=====================================================\n";
    std::cout << "[W][A][S][D]  : Gerak kamera                         \n";
    std::cout << "[Q] / [E]     : Turun / Naik                         \n";
    std::cout << "[Mouse]       : Lihat sekitar                        \n";
    std::cout << "[Scroll]      : Zoom (FOV / Ortho)                   \n";
    std::cout << "[P] / [O]     : Perspective / Orthographic           \n";
    std::cout << "[ESC]         : Keluar                               \n";
    std::cout << "=====================================================\n\n";

    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Stasiun Kereta Miniatur - Anggota 1", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // Aktifkan Depth Test (Depth Space) agar objek yang lebih dekat menutupi yang jauh
    glEnable(GL_DEPTH_TEST);

    // ---- Compile & Link Shader ----
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, NULL);
    glCompileShader(vs);
    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, NULL);
    glCompileShader(fs);
    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vs);
    glAttachShader(shaderProgram, fs);
    glLinkProgram(shaderProgram);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint uModel      = glGetUniformLocation(shaderProgram, "model");
    GLint uView       = glGetUniformLocation(shaderProgram, "view");
    GLint uProjection = glGetUniformLocation(shaderProgram, "projection");
    GLint uColor      = glGetUniformLocation(shaderProgram, "objectColor");

    // ---- Kubus sederhana (36 vertex) sebagai placeholder objek 3D ----
    float cubeVertices[] = {
        -0.5f, -0.5f, -0.5f,   0.5f, -0.5f, -0.5f,   0.5f,  0.5f, -0.5f,
         0.5f,  0.5f, -0.5f,  -0.5f,  0.5f, -0.5f,  -0.5f, -0.5f, -0.5f,

        -0.5f, -0.5f,  0.5f,   0.5f, -0.5f,  0.5f,   0.5f,  0.5f,  0.5f,
         0.5f,  0.5f,  0.5f,  -0.5f,  0.5f,  0.5f,  -0.5f, -0.5f,  0.5f,

        -0.5f,  0.5f,  0.5f,  -0.5f,  0.5f, -0.5f,  -0.5f, -0.5f, -0.5f,
        -0.5f, -0.5f, -0.5f,  -0.5f, -0.5f,  0.5f,  -0.5f,  0.5f,  0.5f,

         0.5f,  0.5f,  0.5f,   0.5f,  0.5f, -0.5f,   0.5f, -0.5f, -0.5f,
         0.5f, -0.5f, -0.5f,   0.5f, -0.5f,  0.5f,   0.5f,  0.5f,  0.5f,

        -0.5f, -0.5f, -0.5f,   0.5f, -0.5f, -0.5f,   0.5f, -0.5f,  0.5f,
         0.5f, -0.5f,  0.5f,  -0.5f, -0.5f,  0.5f,  -0.5f, -0.5f, -0.5f,

        -0.5f,  0.5f, -0.5f,   0.5f,  0.5f, -0.5f,   0.5f,  0.5f,  0.5f,
         0.5f,  0.5f,  0.5f,  -0.5f,  0.5f,  0.5f,  -0.5f,  0.5f, -0.5f
    };

    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices), cubeVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Helper lambda untuk menggambar blok 3D dengan transformasi Model Matrix
    auto drawBox = [&](glm::vec3 pos, glm::vec3 scale, glm::vec3 color, float rotYDeg = 0.0f) {
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, pos);
        if (rotYDeg != 0.0f)
            model = glm::rotate(model, glm::radians(rotYDeg), glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::scale(model, scale);

        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(uColor, 1, glm::value_ptr(color));
        glDrawArrays(GL_TRIANGLES, 0, 36);
    };

    updateCameraFront();

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);

        glClearColor(0.08f, 0.12f, 0.18f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);

        // ---- Viewing & Projection ----
        int dw, dh;
        glfwGetFramebufferSize(window, &dw, &dh);
        if (dh == 0) dh = 1;
        float aspect = (float)dw / (float)dh;

        glm::mat4 projection;
        if (currMode == PERSPECTIVE) {
            projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 150.0f);
        } else {
            projection = glm::ortho(-orthoSize * aspect, orthoSize * aspect,
                                    -orthoSize, orthoSize, -60.0f, 150.0f);
        }
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);

        glUniformMatrix4fv(uProjection, 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(uView, 1, GL_FALSE, glm::value_ptr(view));

        // ---- Tata letak koordinat 3D sederhana (uji Depth & Proyeksi) ----
        glBindVertexArray(VAO);

        // Lahan / Tanah
        drawBox(glm::vec3(0.0f, -0.25f, 0.0f), glm::vec3(26.0f, 0.5f, 18.0f), glm::vec3(0.22f, 0.45f, 0.25f));
        // Peron & Bangunan Stasiun (placeholder)
        drawBox(glm::vec3(0.0f, 0.2f, -4.5f), glm::vec3(9.0f, 0.4f, 3.5f), glm::vec3(0.65f, 0.65f, 0.68f));
        drawBox(glm::vec3(0.0f, 1.4f, -5.0f), glm::vec3(5.5f, 2.0f, 2.2f), glm::vec3(0.85f, 0.78f, 0.65f));
        // Lokomotif & Gerbong (placeholder di koordinat dunia)
        drawBox(glm::vec3(-2.5f, 0.55f, 3.5f), glm::vec3(2.2f, 1.1f, 1.0f), glm::vec3(0.80f, 0.20f, 0.20f));
        drawBox(glm::vec3(-5.2f, 0.50f, 3.5f), glm::vec3(2.0f, 0.95f, 0.95f), glm::vec3(0.20f, 0.45f, 0.85f));
        drawBox(glm::vec3(-7.6f, 0.50f, 3.5f), glm::vec3(2.0f, 0.95f, 0.95f), glm::vec3(0.90f, 0.75f, 0.15f));

        glBindVertexArray(0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);

    glfwTerminate();
    return 0;
}
