#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <memory>
#include <map>
#include <cstddef>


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
const float PI = 3.14159265358979f;

// ---------------------------------------------------------------------
// [Rey] Kamera & Proyeksi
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
    std::cout << "   STASIUN KERETA MINIATUR - REY (KAMERA/PROJ) \n";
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

// ---------------------------------------------------------------------
// [AARON] Mesh, Loader OBJ + MTL, Tekstur
// ---------------------------------------------------------------------
struct Vertex {
    glm::vec3 Position;
    glm::vec2 TexCoords;
    glm::vec3 Normal;
};

class Mesh {
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    unsigned int VAO = 0;

    Mesh(const std::vector<Vertex>& v, const std::vector<unsigned int>& i)
        : vertices(v), indices(i) {
        setupMesh();
    }

    void Draw() const {
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void cleanup() {
        if (VAO) glDeleteVertexArrays(1, &VAO);
        if (VBO) glDeleteBuffers(1, &VBO);
        if (EBO) glDeleteBuffers(1, &EBO);
        VAO = VBO = EBO = 0;
    }

private:
    unsigned int VBO = 0, EBO = 0;
    void setupMesh() {
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex),
                     vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int),
                     indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, TexCoords));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              (void*)offsetof(Vertex, Normal));

        glBindVertexArray(0);
    }
};

GLuint tWhite = 0, tLocoMetal = 0, tLocoTrim = 0, tCarriagePaint = 0, tSteelRail = 0;
std::map<std::string, GLuint> gTexCache;

GLuint loadTextureFile(const std::string& path) {
    auto it = gTexCache.find(path);
    if (it != gTexCache.end()) return it->second;

    stbi_set_flip_vertically_on_load(true);
    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 0);
    if (!data) {
        std::cout << "Gagal memuat tekstur: " << path << "\n";
        return tWhite;
    }

    GLenum fmt = GL_RGB;
    if (n == 1) fmt = GL_RED;
    else if (n == 3) fmt = GL_RGB;
    else if (n == 4) fmt = GL_RGBA;

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data);
    gTexCache[path] = tex;
    return tex;
}

struct MaterialInfo {
    glm::vec3 kd = glm::vec3(1.0f);
    glm::vec3 ks = glm::vec3(0.2f);
    float ns = 32.0f;
    GLuint tex = 0;
    bool hasTexture = false;
};

static std::string dirOf(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? "" : path.substr(0, pos + 1);
}

static int resolveObjIndex(const std::string& token, int total) {
    if (token.empty()) return -1;
    int idx = std::stoi(token);
    if (idx > 0) return idx - 1;
    if (idx < 0) return total + idx;
    return -1;
}

void parseMtlFile(const std::string& mtlPath, std::map<std::string, MaterialInfo>& outMtls) {
    std::ifstream file(mtlPath);
    if (!file.is_open()) {
        std::cout << "Peringatan: gagal membuka MTL: " << mtlPath << "\n";
        return;
    }
    std::string baseDir = dirOf(mtlPath);
    std::string currName;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string prefix;
        if (!(iss >> prefix) || prefix[0] == '#') continue;
        if (prefix == "newmtl") {
            iss >> currName;
            outMtls[currName] = MaterialInfo{};
        } else if (!currName.empty()) {
            MaterialInfo& m = outMtls[currName];
            if (prefix == "Kd") {
                iss >> m.kd.r >> m.kd.g >> m.kd.b;
            } else if (prefix == "Ks") {
                iss >> m.ks.r >> m.ks.g >> m.ks.b;
            } else if (prefix == "Ns") {
                iss >> m.ns;
            } else if (prefix == "map_Kd") {
                std::string texRel;
                std::getline(iss >> std::ws, texRel);
                if (!texRel.empty() && texRel.back() == '\r') texRel.pop_back();
                m.tex = loadTextureFile(baseDir + texRel);
                m.hasTexture = true;
            }
        }
    }
}

struct ObjSubMesh {
    std::unique_ptr<Mesh> mesh;
    MaterialInfo material;
};

class ObjModel {
public:
    std::vector<ObjSubMesh> parts;

    bool load(const std::string& objPath,
              const std::map<std::string, MaterialInfo>& overrides = {}) {
        std::ifstream file(objPath);
        if (!file.is_open()) {
            std::cout << "Error membuka OBJ: " << objPath << "\n";
            return false;
        }

        std::string baseDir = dirOf(objPath);
        std::vector<glm::vec3> positions;
        std::vector<glm::vec2> texcoords;
        std::vector<glm::vec3> normals;
        std::map<std::string, MaterialInfo> mtlMap;

        struct Bucket {
            std::vector<Vertex> verts;
            std::vector<unsigned int> inds;
        };
        std::vector<std::string> matOrder;
        std::map<std::string, Bucket> buckets;

        auto ensureBucket = [&](const std::string& name) -> Bucket& {
            if (buckets.find(name) == buckets.end()) {
                matOrder.push_back(name);
            }
            return buckets[name];
        };

        std::string activeMtl = "__default__";
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream iss(line);
            std::string prefix;
            if (!(iss >> prefix) || prefix[0] == '#') continue;

            if (prefix == "mtllib") {
                std::string mtlRel;
                std::getline(iss >> std::ws, mtlRel);
                if (!mtlRel.empty() && mtlRel.back() == '\r') mtlRel.pop_back();
                parseMtlFile(baseDir + mtlRel, mtlMap);
            } else if (prefix == "usemtl") {
                iss >> activeMtl;
            } else if (prefix == "v") {
                glm::vec3 p;
                iss >> p.x >> p.y >> p.z;
                positions.push_back(p);
            } else if (prefix == "vt") {
                glm::vec2 t;
                iss >> t.x >> t.y;
                texcoords.push_back(t);
            } else if (prefix == "vn") {
                glm::vec3 n;
                iss >> n.x >> n.y >> n.z;
                normals.push_back(n);
            } else if (prefix == "f") {
                Bucket& b = ensureBucket(activeMtl);
                std::vector<unsigned int> faceIdx;
                std::string tok;
                while (iss >> tok) {
                    std::string sV, sT, sN;
                    size_t p1 = tok.find('/');
                    if (p1 == std::string::npos) {
                        sV = tok;
                    } else {
                        sV = tok.substr(0, p1);
                        size_t p2 = tok.find('/', p1 + 1);
                        if (p2 == std::string::npos) {
                            sT = tok.substr(p1 + 1);
                        } else {
                            sT = tok.substr(p1 + 1, p2 - p1 - 1);
                            sN = tok.substr(p2 + 1);
                        }
                    }

                    int vi = resolveObjIndex(sV, (int)positions.size());
                    int ti = resolveObjIndex(sT, (int)texcoords.size());
                    int ni = resolveObjIndex(sN, (int)normals.size());
                    if (vi < 0 || vi >= (int)positions.size()) continue;

                    Vertex vx{};
                    vx.Position = positions[vi];
                    vx.TexCoords = (ti >= 0 && ti < (int)texcoords.size())
                                       ? texcoords[ti]
                                       : glm::vec2(0.0f);
                    vx.Normal = (ni >= 0 && ni < (int)normals.size())
                                    ? normals[ni]
                                    : glm::vec3(0.0f, 1.0f, 0.0f);
                    b.verts.push_back(vx);
                    faceIdx.push_back((unsigned int)(b.verts.size() - 1));
                }
                for (size_t i = 1; i + 1 < faceIdx.size(); i++) {
                    b.inds.push_back(faceIdx[0]);
                    b.inds.push_back(faceIdx[i]);
                    b.inds.push_back(faceIdx[i + 1]);
                }
            }
        }

        parts.clear();
        for (const std::string& name : matOrder) {
            const Bucket& b = buckets[name];
            if (b.verts.empty() || b.inds.empty()) continue;
            ObjSubMesh sub;
            sub.mesh.reset(new Mesh(b.verts, b.inds));
            auto mit = mtlMap.find(name);
            if (mit != mtlMap.end()) {
                sub.material = mit->second;
            }
            auto oit = overrides.find(name);
            if (oit != overrides.end()) {
                sub.material = oit->second;
            }
            if (!sub.material.hasTexture || sub.material.tex == 0) {
                sub.material.tex = tWhite;
            }
            parts.push_back(std::move(sub));
        }

        std::cout << "Loaded OBJ: " << objPath << " (" << parts.size() << " material parts)\n";
        return !parts.empty();
    }

    void cleanup() {
        for (auto& p : parts) {
            if (p.mesh) p.mesh->cleanup();
        }
        parts.clear();
    }
};

// ---- Primitif untuk model kereta & asap ----
void addV(std::vector<Vertex>& v, glm::vec3 p, glm::vec2 t, glm::vec3 n) {
    Vertex x;
    x.Position = p;
    x.TexCoords = t;
    x.Normal = n;
    v.push_back(x);
}

Mesh* makeCube() {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    glm::vec3 faces[6][3] = {
        {{1, 0, 0},  {0, 1, 0}, {0, 0, 1}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0},  {0, 0, 1}, {1, 0, 0}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1},  {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
    };
    for (int f = 0; f < 6; f++) {
        glm::vec3 n = faces[f][0], u = faces[f][1], w = faces[f][2];
        unsigned int b = (unsigned int)v.size();
        addV(v, n * 0.5f + (-u - w) * 0.5f, glm::vec2(0, 0), n);
        addV(v, n * 0.5f + (u - w) * 0.5f,  glm::vec2(1, 0), n);
        addV(v, n * 0.5f + (u + w) * 0.5f,  glm::vec2(1, 1), n);
        addV(v, n * 0.5f + (-u + w) * 0.5f, glm::vec2(0, 1), n);
        unsigned int t[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) idx.push_back(b + t[k]);
    }
    return new Mesh(v, idx);
}

Mesh* makeCylinder(int n) {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    for (int i = 0; i <= n; i++) {
        float a = 2.0f * PI * i / n;
        glm::vec3 nrm(cos(a), 0, sin(a));
        addV(v, glm::vec3(cos(a), -0.5f, sin(a)), glm::vec2((float)i / n, 0), nrm);
        addV(v, glm::vec3(cos(a), 0.5f, sin(a)), glm::vec2((float)i / n, 1), nrm);
    }
    for (int i = 0; i < n; i++) {
        unsigned int b = i * 2;
        idx.push_back(b); idx.push_back(b + 2); idx.push_back(b + 1);
        idx.push_back(b + 1); idx.push_back(b + 2); idx.push_back(b + 3);
    }
    for (int cap = 0; cap < 2; cap++) {
        float y = cap == 0 ? -0.5f : 0.5f;
        glm::vec3 nrm(0, cap == 0 ? -1.0f : 1.0f, 0);
        unsigned int c = (unsigned int)v.size();
        addV(v, glm::vec3(0, y, 0), glm::vec2(0.5f, 0.5f), nrm);
        for (int i = 0; i <= n; i++) {
            float a = 2.0f * PI * i / n;
            addV(v, glm::vec3(cos(a), y, sin(a)),
                 glm::vec2(0.5f + 0.5f * cos(a), 0.5f + 0.5f * sin(a)), nrm);
        }
        for (int i = 0; i < n; i++) {
            idx.push_back(c); idx.push_back(c + 1 + i); idx.push_back(c + 2 + i);
        }
    }
    return new Mesh(v, idx);
}

void createTexturesFromAssets() {
    unsigned char whitePx[4] = {255, 255, 255, 255};
    glGenTextures(1, &tWhite);
    glBindTexture(GL_TEXTURE_2D, tWhite);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whitePx);

    tLocoMetal     = loadTextureFile("textures/loco_metal.png");
    tLocoTrim      = loadTextureFile("textures/loco_trim.png");
    tCarriagePaint = loadTextureFile("textures/carriage_paint.png");
    tSteelRail     = loadTextureFile("textures/steel_rail.png");
}