#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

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
bool headlightOn = true;
bool showGroupInfo = false;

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

    // toggle headlight (H) dengan edge detection supaya tidak berkedip
    static bool hPrev = false;
    bool hNow = glfwGetKey(window, GLFW_KEY_H) == GLFW_PRESS;
    if (hNow && !hPrev) headlightOn = !headlightOn;
    hPrev = hNow;

    // toggle tampilan Nama & NIM kelompok (F)
    static bool fPrev = false;
    bool fNow = glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS;
    if (fNow && !fPrev) showGroupInfo = !showGroupInfo;
    fPrev = fNow;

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

    tLocoMetal     = loadTextureFile("aset 3d/texture/metal_plate_02_diff_4k.jpg");
    tLocoTrim      = loadTextureFile("aset 3d/texture/roof_tiles_14_diff_4k.jpg");
    tCarriagePaint = loadTextureFile("texture_kayu.jpg");
    tSteelRail     = loadTextureFile("aset 3d/texture/metal_plate_02_diff_4k.jpg");
}

// ---------------------------------------------------------------------
// [Kevin] Shader GLSL (Phong + spotlight headlight)
// ---------------------------------------------------------------------
const char* objvertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec2 aTexCoord;
    layout (location = 2) in vec3 aNormal;

    out vec3 FragPos;
    out vec3 Normal;
    out vec2 TexCoord;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;
    uniform vec2 uvScale;

    void main()
    {
       FragPos = vec3(model * vec4(aPos, 1.0));
       Normal = mat3(transpose(inverse(model))) * aNormal;
       TexCoord = aTexCoord * uvScale;
       gl_Position = projection * view * vec4(FragPos, 1.0);
    }
)";

const char* objfragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;
    in vec3 FragPos;
    in vec3 Normal;
    in vec2 TexCoord;

    uniform sampler2D texture1;
    uniform vec3 tint;
    uniform vec3 specCol;
    uniform float shininess;
    uniform bool unlit;
    uniform vec3 viewPos;

    uniform vec3 sunDir;
    uniform vec3 spotPos;
    uniform vec3 spotDir;
    uniform float spotInner;
    uniform float spotOuter;
    uniform float spotOn;

    void main()
    {
        if (unlit) {
            FragColor = vec4(tint, 1.0);
            return;
        }

        vec3 base = texture(texture1, TexCoord).rgb * tint;
        vec3 n = normalize(Normal);
        vec3 viewDir = normalize(viewPos - FragPos);

        // ambient + cahaya bulan (directional, redup kebiruan)
        vec3 ambient = 0.38 * vec3(0.60, 0.68, 1.0);
        float sd = max(dot(n, -normalize(sunDir)), 0.0);
        vec3 sun = 0.55 * sd * vec3(0.75, 0.82, 1.0);

        // headlight: spotlight + attenuation
        vec3 L = normalize(spotPos - FragPos);
        float theta = dot(L, -normalize(spotDir));
        float inten = clamp((theta - spotOuter) / (spotInner - spotOuter), 0.0, 1.0) * spotOn;
        float d = length(spotPos - FragPos);
        float att = 1.0 / (1.0 + 0.09 * d + 0.032 * d * d);
        float diff = max(dot(n, L), 0.0);
        vec3 H = normalize(L + viewDir);
        float spec = pow(max(dot(n, H), 0.0), max(shininess, 1.0));
        vec3 spotCol = vec3(1.0, 0.9, 0.65);

        vec3 result = (ambient + sun + spotCol * diff * inten * att * 2.5) * base
                    + spotCol * specCol * spec * inten * att * 0.9;
        FragColor = vec4(result, 1.0);
    }
)";

// ---------------------------------------------------------------------
// Helper menggambar
// ---------------------------------------------------------------------
GLuint gProg;
GLint uModel, uTint, uSpecCol, uShininess, uUv, uUnlit;
Mesh *gCube, *gCyl;

ObjModel gGroundObj, gTrackObj, gStationObj, gTreeObj;

void drawPart(const Mesh* m, const glm::mat4& model, GLuint tex,
              glm::vec3 tint = glm::vec3(1.0f), glm::vec2 uv = glm::vec2(1.0f),
              bool unlit = false, glm::vec3 spec = glm::vec3(0.5f), float ns = 32.0f) {
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(uTint, 1, glm::value_ptr(tint));
    glUniform3fv(uSpecCol, 1, glm::value_ptr(spec));
    glUniform1f(uShininess, ns);
    glUniform2fv(uUv, 1, glm::value_ptr(uv));
    glUniform1i(uUnlit, unlit ? 1 : 0);
    m->Draw();
}

void drawObjModel(const ObjModel& mdl, const glm::mat4& model) {
    glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(model));
    glUniform2f(uUv, 1.0f, 1.0f);
    glUniform1i(uUnlit, 0);
    for (const auto& sub : mdl.parts) {
        glBindTexture(GL_TEXTURE_2D, sub.material.tex);
        glUniform3fv(uTint, 1, glm::value_ptr(sub.material.kd));
        glUniform3fv(uSpecCol, 1, glm::value_ptr(sub.material.ks));
        glUniform1f(uShininess, sub.material.ns);
        sub.mesh->Draw();
    }
}

glm::mat4 part(const glm::mat4& base, glm::vec3 off, glm::vec3 size) {
    return glm::scale(glm::translate(base, off), size);
}

// ---------------------------------------------------------------------
// Lintasan elips rel_kereta_melingkar.obj:
//   x(t) = 18.0 * sin(t), z(t) = 14.0 * cos(t)
//   Top rel Y = 0.32, gauge rel baja = +/- 0.55
//   Parametrisasi arc-length agar kecepatan kereta konstan di seluruh oval
// ---------------------------------------------------------------------
const float EL_A        = 18.0f;
const float EL_B        = 14.0f;
const float TR_RAIL_TOP = 0.32f;
const float TR_GAUGE    = 0.55f;
const float TRAIN_SCALE = TR_GAUGE / 0.24f;                    // roda pas di gauge +/- 0.55
const float TRAIN_Y     = TR_RAIL_TOP - 0.12f * TRAIN_SCALE;   // dasar roda tepat di atas rel

const int TRACK_SAMPLES = 1024;
std::vector<float> trackArcLen;
float trackLen = 0.0f;

void buildTrack() {
    trackArcLen.resize(TRACK_SAMPLES + 1, 0.0f);
    glm::vec3 prev(0.0f, 0.0f, EL_B);
    for (int i = 1; i <= TRACK_SAMPLES; i++) {
        float t = 2.0f * PI * i / TRACK_SAMPLES;
        glm::vec3 p(EL_A * sin(t), 0.0f, EL_B * cos(t));
        trackArcLen[i] = trackArcLen[i - 1] + glm::length(p - prev);
        prev = p;
    }
    trackLen = trackArcLen.back();
}

void trackAt(float s, glm::vec3& pos, float& heading) {
    s = fmod(s, trackLen);
    if (s < 0.0f) s += trackLen;
    auto it = std::upper_bound(trackArcLen.begin(), trackArcLen.end(), s);
    int idx = (int)(it - trackArcLen.begin()) - 1;
    if (idx < 0) idx = 0;
    if (idx >= TRACK_SAMPLES) idx = TRACK_SAMPLES - 1;

    float s0 = trackArcLen[idx];
    float s1 = trackArcLen[idx + 1];
    float frac = (s1 > s0) ? (s - s0) / (s1 - s0) : 0.0f;
    float t = 2.0f * PI * (idx + frac) / TRACK_SAMPLES;

    pos = glm::vec3(EL_A * sin(t), 0.0f, EL_B * cos(t));
    glm::vec3 tang = glm::normalize(glm::vec3(EL_A * cos(t), 0.0f, -EL_B * sin(t)));
    heading = atan2(-tang.z, tang.x);   // rotateY(heading) memutar +X ke arah tangen
}

glm::mat4 trainMatrix(float s) {
    glm::vec3 p;
    float h;
    trackAt(s, p, h);
    glm::mat4 m = glm::translate(glm::mat4(1.0f), p + glm::vec3(0.0f, TRAIN_Y, 0.0f));
    m = glm::rotate(m, h, glm::vec3(0, 1, 0));
    return glm::scale(m, glm::vec3(TRAIN_SCALE));
}

// ---------------------------------------------------------------------
// Lingkungan & Stasiun dari .OBJ
// ---------------------------------------------------------------------
struct TreeInfo { float x, z, s; };
std::vector<TreeInfo> trees = {
    // 10 pohon sesuai tata letak scene_stasiun_melingkar.obj
    { -6.0f,  -3.0f, 1.00f},
    {  0.0f,  -5.0f, 1.08f},
    {  6.5f,  -2.5f, 0.95f},
    { -9.5f,   2.0f, 1.02f},
    {  9.5f,   2.5f, 0.96f},
    {-22.0f, -12.0f, 1.15f},
    { 22.0f, -11.0f, 1.12f},
    {-21.0f,  14.0f, 1.10f},
    { 21.5f,  13.5f, 1.08f},
    {  0.0f, -19.5f, 1.18f}
};

void drawEnvironment() {
    // Tanah 60x50 (tanah.obj) & rel melingkar (rel_kereta_melingkar.obj)
    drawObjModel(gGroundObj, glm::mat4(1.0f));
    drawObjModel(gTrackObj, glm::mat4(1.0f));
}

void drawStation() {
    // bangunan_stasiun.obj sudah mencakup peron, gedung, atap, kanopi, tiang, pintu, dan jendela
    drawObjModel(gStationObj, glm::mat4(1.0f));
}

void drawTree(const TreeInfo& t) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(t.x, 0.0f, t.z));
    m = glm::scale(m, glm::vec3(t.s));
    drawObjModel(gTreeObj, m);
}

// ---------------------------------------------------------------------
// [AARON] Model kereta (lokomotif + 3 gerbong)
// ---------------------------------------------------------------------
void drawWheel(const glm::mat4& base, float x, float z) {
    glm::mat4 m = glm::translate(base, glm::vec3(x, 0.12f, z));
    m = glm::rotate(m, PI / 2.0f, glm::vec3(1, 0, 0));
    m = glm::scale(m, glm::vec3(0.12f, 0.06f, 0.12f));
    drawPart(gCyl, m, tSteelRail, glm::vec3(0.60f, 0.62f, 0.65f), glm::vec2(1, 1), false,
             glm::vec3(0.95f), 96.0f);
}

void drawLoco(const glm::mat4& b0) {
    glm::mat4 base = glm::translate(b0, glm::vec3(0, 0.12f, 0));
    drawPart(gCube, part(base, glm::vec3(0, 0.13f, 0), glm::vec3(1.5f, 0.1f, 0.5f)),
             tLocoMetal, glm::vec3(0.85f), glm::vec2(2, 1), false, glm::vec3(0.8f), 64.0f);
    glm::mat4 boiler = glm::translate(base, glm::vec3(0.2f, 0.38f, 0));
    boiler = glm::rotate(boiler, PI / 2.0f, glm::vec3(0, 0, 1));
    boiler = glm::scale(boiler, glm::vec3(0.2f, 0.9f, 0.2f));
    drawPart(gCyl, boiler, tLocoMetal, glm::vec3(0.95f), glm::vec2(2, 1), false,
             glm::vec3(0.85f), 64.0f);
    drawPart(gCube, part(base, glm::vec3(-0.45f, 0.45f, 0), glm::vec3(0.45f, 0.5f, 0.5f)),
             tLocoTrim, glm::vec3(1.0f), glm::vec2(1, 1), false, glm::vec3(0.65f), 48.0f);
    drawPart(gCube, part(base, glm::vec3(-0.45f, 0.73f, 0), glm::vec3(0.52f, 0.06f, 0.58f)),
             tLocoMetal, glm::vec3(0.85f), glm::vec2(1, 1), false, glm::vec3(0.8f), 64.0f);
    drawPart(gCyl, part(base, glm::vec3(0.5f, 0.66f, 0), glm::vec3(0.07f, 0.22f, 0.07f)),
             tLocoMetal, glm::vec3(0.70f), glm::vec2(1, 1), false, glm::vec3(0.85f), 64.0f);
    drawPart(gCube, part(base, glm::vec3(0.68f, 0.38f, 0), glm::vec3(0.06f, 0.1f, 0.1f)),
             tWhite, headlightOn ? glm::vec3(1.0f, 0.95f, 0.6f) : glm::vec3(0.25f, 0.25f, 0.25f),
             glm::vec2(1.0f), true);
    for (int k = -1; k <= 1; k += 2) {
        drawWheel(base, -0.5f, 0.24f * k);
        drawWheel(base, -0.15f, 0.24f * k);
        drawWheel(base, 0.2f, 0.24f * k);
        drawWheel(base, 0.55f, 0.24f * k);
    }
}

void drawWagon(const glm::mat4& b0, glm::vec3 color) {
    glm::mat4 base = glm::translate(b0, glm::vec3(0, 0.12f, 0));
    drawPart(gCube, part(base, glm::vec3(0, 0.13f, 0), glm::vec3(1.05f, 0.1f, 0.48f)),
             tLocoMetal, glm::vec3(0.75f), glm::vec2(2, 1), false, glm::vec3(0.75f), 48.0f);
    drawPart(gCube, part(base, glm::vec3(0, 0.37f, 0), glm::vec3(0.95f, 0.38f, 0.46f)),
             tCarriagePaint, color, glm::vec2(2, 1), false, glm::vec3(0.35f), 24.0f);
    drawPart(gCube, part(base, glm::vec3(0, 0.58f, 0), glm::vec3(1.0f, 0.05f, 0.52f)),
             tLocoMetal, glm::vec3(0.85f), glm::vec2(2, 1), false, glm::vec3(0.7f), 48.0f);
    for (int i = -1; i <= 1; i++) {
        drawPart(gCube, part(base, glm::vec3(0.3f * i, 0.42f, 0), glm::vec3(0.14f, 0.12f, 0.47f)),
                 tWhite, glm::vec3(0.20f, 0.35f, 0.50f), glm::vec2(1, 1), false,
                 glm::vec3(0.9f), 96.0f);
    }
    for (int k = -1; k <= 1; k += 2) {
        drawWheel(base, -0.3f, 0.24f * k);
        drawWheel(base, 0.3f, 0.24f * k);
    }
}

// ---------------------------------------------------------------------
// [Kevin] Asap uap dari cerobong
// ---------------------------------------------------------------------
struct SteamPuff { glm::vec3 pos; float age; float life; };
std::vector<SteamPuff> puffs;
float puffTimer = 0.0f;

void updateSmoke(float dt, const glm::mat4& locoM, const glm::vec3& fwd) {
    for (SteamPuff& p : puffs) {
        p.age += dt;
        p.pos.y += 1.15f * dt;
        p.pos -= fwd * (0.45f * dt);
    }
    puffs.erase(std::remove_if(puffs.begin(), puffs.end(),
                               [](const SteamPuff& p) { return p.age >= p.life; }),
                puffs.end());

    puffTimer += dt;
    if (puffTimer >= 0.24f) {
        puffTimer = 0.0f;
        glm::vec3 chimney = glm::vec3(locoM * glm::vec4(0.5f, 0.92f, 0.0f, 1.0f));
        puffs.push_back({chimney, 0.0f, 1.75f});
    }
}

void drawSmoke() {
    for (const SteamPuff& p : puffs) {
        float t = p.age / p.life;
        float s = 0.65f + t * 1.45f;
        glm::mat4 m = glm::translate(glm::mat4(1.0f), p.pos);
        m = glm::rotate(m, p.age * 1.5f, glm::vec3(0.3f, 1.0f, 0.2f));
        m = glm::scale(m, glm::vec3(s));
        m = glm::scale(m, glm::vec3(0.26f, 0.24f, 0.26f));
        drawPart(gCube, m, tWhite, glm::vec3(0.94f, 0.95f, 0.97f));
    }
}

// ---------------------------------------------------------------------
// HUD Teks Kelompok 7 (muncul di pojok kiri atas saat tombol F ditekan)
// ---------------------------------------------------------------------
struct GroupHud {
    GLuint prog = 0, vao = 0, vbo = 0, tex = 0;
    int texW = 348, texH = 92;

    static void getGlyph5x7(char c, unsigned char out[7]) {
        auto set = [&](unsigned char r0, unsigned char r1, unsigned char r2,
                       unsigned char r3, unsigned char r4, unsigned char r5, unsigned char r6) {
            out[0]=r0; out[1]=r1; out[2]=r2; out[3]=r3; out[4]=r4; out[5]=r5; out[6]=r6;
        };
        switch (c) {
            case '0': set(0x0E,0x11,0x13,0x15,0x19,0x11,0x0E); break;
            case '1': set(0x04,0x0C,0x04,0x04,0x04,0x04,0x0E); break;
            case '2': set(0x0E,0x11,0x01,0x02,0x04,0x08,0x1F); break;
            case '3': set(0x1F,0x02,0x04,0x02,0x01,0x11,0x0E); break;
            case '4': set(0x02,0x06,0x0A,0x12,0x1F,0x02,0x02); break;
            case '5': set(0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E); break;
            case '6': set(0x06,0x08,0x10,0x1E,0x11,0x11,0x0E); break;
            case '7': set(0x1F,0x01,0x02,0x04,0x08,0x08,0x08); break;
            case '8': set(0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E); break;
            case '9': set(0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C); break;
            case '.': set(0x00,0x00,0x00,0x00,0x00,0x0C,0x0C); break;
            case 'A': set(0x0E,0x11,0x11,0x1F,0x11,0x11,0x11); break;
            case 'K': set(0x11,0x12,0x14,0x18,0x14,0x12,0x11); break;
            case 'L': set(0x10,0x10,0x10,0x10,0x10,0x10,0x1F); break;
            case 'R': set(0x1E,0x11,0x11,0x1E,0x14,0x12,0x11); break;
            case 'S': set(0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E); break;
            case 'a': set(0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F); break;
            case 'd': set(0x01,0x01,0x0D,0x13,0x11,0x11,0x0F); break;
            case 'e': set(0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E); break;
            case 'f': set(0x06,0x09,0x08,0x1C,0x08,0x08,0x08); break;
            case 'i': set(0x04,0x00,0x0C,0x04,0x04,0x04,0x0E); break;
            case 'k': set(0x10,0x10,0x12,0x14,0x18,0x14,0x12); break;
            case 'l': set(0x0C,0x04,0x04,0x04,0x04,0x04,0x0E); break;
            case 'm': set(0x00,0x00,0x1A,0x15,0x15,0x11,0x11); break;
            case 'n': set(0x00,0x00,0x16,0x19,0x11,0x11,0x11); break;
            case 'o': set(0x00,0x00,0x0E,0x11,0x11,0x11,0x0E); break;
            case 'p': set(0x00,0x00,0x1E,0x11,0x1E,0x10,0x10); break;
            case 'r': set(0x00,0x00,0x16,0x19,0x10,0x10,0x10); break;
            case 's': set(0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E); break;
            case 't': set(0x08,0x08,0x1C,0x08,0x08,0x09,0x06); break;
            case 'u': set(0x00,0x00,0x11,0x11,0x11,0x13,0x0D); break;
            case 'v': set(0x00,0x00,0x11,0x11,0x11,0x0A,0x04); break;
            case 'y': set(0x00,0x00,0x11,0x11,0x0F,0x01,0x0E); break;
            default:  set(0x00,0x00,0x00,0x00,0x00,0x00,0x00); break;
        }
    }

    void init() {
        const char* hudVS = R"(
            #version 330 core
            layout (location = 0) in vec2 aPos;
            layout (location = 1) in vec2 aTex;
            out vec2 vTex;
            uniform vec4 rectNDC;
            void main() {
                vec2 p = rectNDC.xy + aPos * rectNDC.zw;
                gl_Position = vec4(p, 0.0, 1.0);
                vTex = vec2(aTex.x, 1.0 - aTex.y);
            }
        )";
        const char* hudFS = R"(
            #version 330 core
            in vec2 vTex;
            out vec4 FragColor;
            uniform sampler2D hudTex;
            void main() {
                FragColor = texture(hudTex, vTex);
            }
        )";
        unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vs, 1, &hudVS, NULL);
        glCompileShader(vs);
        unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fs, 1, &hudFS, NULL);
        glCompileShader(fs);
        prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        glDeleteShader(vs);
        glDeleteShader(fs);

        float quad[] = {
            0.0f, 0.0f,  0.0f, 0.0f,
            1.0f, 0.0f,  1.0f, 0.0f,
            1.0f, 1.0f,  1.0f, 1.0f,
            0.0f, 0.0f,  0.0f, 0.0f,
            1.0f, 1.0f,  1.0f, 1.0f,
            0.0f, 1.0f,  0.0f, 1.0f
        };
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glBindVertexArray(0);

        std::vector<unsigned char> buf(texW * texH * 4, 0);
        for (int y = 0; y < texH; y++) {
            for (int x = 0; x < texW; x++) {
                int idx = (y * texW + x) * 4;
                bool border = (x == 0 || y == 0 || x == texW - 1 || y == texH - 1);
                buf[idx + 0] = border ? 120 : 12;
                buf[idx + 1] = border ? 155 : 18;
                buf[idx + 2] = border ? 210 : 30;
                buf[idx + 3] = border ? 235 : 210;
            }
        }

        const char* lines[4] = {
            "Kelompok 7",
            "1. Reynard Liu 412025022",
            "2. Aaron 412025021",
            "3. Kevin Stefanus 412025010"
        };
        const int scale = 2;
        for (int li = 0; li < 4; li++) {
            int ox = 12;
            int oy = 12 + li * 18;
            unsigned char r = (li == 0) ? 255 : 240;
            unsigned char g = (li == 0) ? 215 : 244;
            unsigned char b = (li == 0) ? 110 : 255;
            for (int ci = 0; lines[li][ci] != '\0'; ci++) {
                unsigned char rows[7];
                getGlyph5x7(lines[li][ci], rows);
                for (int ry = 0; ry < 7; ry++) {
                    for (int rx = 0; rx < 5; rx++) {
                        if (rows[ry] & (1 << (4 - rx))) {
                            for (int sy = 0; sy < scale; sy++) {
                                for (int sx = 0; sx < scale; sx++) {
                                    int px = ox + ci * 12 + rx * scale + sx;
                                    int py = oy + ry * scale + sy;
                                    if (px >= 0 && px < texW && py >= 0 && py < texH) {
                                        int idx = (py * texW + px) * 4;
                                        buf[idx + 0] = r;
                                        buf[idx + 1] = g;
                                        buf[idx + 2] = b;
                                        buf[idx + 3] = 255;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texW, texH, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
    }

    void draw(int scrW, int scrH) const {
        float xNDC = -1.0f + 2.0f * (12.0f / (float)scrW);
        float wNDC = 2.0f * ((float)texW / (float)scrW);
        float hNDC = 2.0f * ((float)texH / (float)scrH);
        float yNDC = 1.0f - 2.0f * (12.0f / (float)scrH) - hNDC;

        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(prog);
        glUniform4f(glGetUniformLocation(prog, "rectNDC"), xNDC, yNDC, wNDC, hNDC);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glUniform1i(glGetUniformLocation(prog, "hudTex"), 0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void cleanup() {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteTextures(1, &tex);
        glDeleteProgram(prog);
    }
};

// ---------------------------------------------------------------------
int main() {
    std::cout << "=====================================================\n";
    std::cout << "        STASIUN KERETA MINIATUR (ASET .OBJ)          \n";
    std::cout << "=====================================================\n";
    std::cout << "[W][A][S][D]  : Gerak kamera                         \n";
    std::cout << "[Q] / [E]     : Turun / Naik                         \n";
    std::cout << "[Mouse]       : Lihat sekitar                        \n";
    std::cout << "[Scroll]      : Zoom                                 \n";
    std::cout << "[P] / [O]     : Perspective / Orthographic           \n";
    std::cout << "[H]           : Headlight ON / OFF                   \n";
    std::cout << "[F]           : Tampilkan Nama & NIM Kelompok        \n";
    std::cout << "=====================================================\n\n";

    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Stasiun Kereta Miniatur (.OBJ)", NULL, NULL);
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

    glEnable(GL_DEPTH_TEST);

    // ---- shader ----
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &objvertexShaderSource, NULL);
    glCompileShader(vs);
    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &objfragmentShaderSource, NULL);
    glCompileShader(fs);
    gProg = glCreateProgram();
    glAttachShader(gProg, vs);
    glAttachShader(gProg, fs);
    glLinkProgram(gProg);
    glDeleteShader(vs);
    glDeleteShader(fs);

    uModel = glGetUniformLocation(gProg, "model");
    uTint = glGetUniformLocation(gProg, "tint");
    uSpecCol = glGetUniformLocation(gProg, "specCol");
    uShininess = glGetUniformLocation(gProg, "shininess");
    uUv = glGetUniformLocation(gProg, "uvScale");
    uUnlit = glGetUniformLocation(gProg, "unlit");

    // ---- aset ----
    gCube = makeCube();
    gCyl = makeCylinder(20);
    createTexturesFromAssets();

    auto makeMat = [](const std::string& texPath, glm::vec3 kd, glm::vec3 ks, float ns) {
        MaterialInfo m;
        m.kd = kd;
        m.ks = ks;
        m.ns = ns;
        if (!texPath.empty()) {
            m.tex = loadTextureFile(texPath);
            m.hasTexture = true;
        }
        return m;
    };

    std::map<std::string, MaterialInfo> sceneOverrides = {
        {"mat_ground",       makeMat("aset 3d/texture/brown_mud_leaves_01_diff_4k.jpg", {0.95f, 0.95f, 0.95f}, {0.05f, 0.05f, 0.05f}, 12.0f)},
        {"mat_rail_bed",     makeMat("aset 3d/texture/rail_tex.png",                     {1.0f, 1.0f, 1.0f},    {0.15f, 0.15f, 0.15f}, 16.0f)},
        {"mat_steel",        makeMat("aset 3d/texture/metal_plate_02_diff_4k.jpg",      {0.92f, 0.94f, 0.96f}, {0.85f, 0.85f, 0.88f}, 90.0f)},
        {"mat_wood",         makeMat("texture_kayu.jpg",                                  {0.92f, 0.88f, 0.84f}, {0.15f, 0.15f, 0.15f}, 16.0f)},
        {"mat_station_wall", makeMat("aset 3d/texture/station_wall.png",                 {1.0f, 1.0f, 1.0f},    {0.15f, 0.15f, 0.15f}, 16.0f)},
        {"mat_roof",         makeMat("aset 3d/texture/roof_tex.png",                     {1.0f, 1.0f, 1.0f},    {0.25f, 0.25f, 0.25f}, 24.0f)},
        {"mat_platform",     makeMat("aset 3d/texture/metal_plate_02_diff_4k.jpg",      {0.85f, 0.85f, 0.85f}, {0.15f, 0.15f, 0.15f}, 20.0f)},
        {"mat_window",       makeMat("",                                                  {0.25f, 0.45f, 0.65f}, {0.90f, 0.90f, 0.95f}, 120.0f)},
        {"mat_foliage",      makeMat("aset 3d/texture/brown_mud_leaves_01_diff_4k.jpg", {0.45f, 0.78f, 0.40f}, {0.08f, 0.08f, 0.08f}, 12.0f)}
    };
    std::map<std::string, MaterialInfo> treeOverrides = sceneOverrides;
    treeOverrides["mat_wood"] = makeMat("aset 3d/texture/bark_willow_02_diff_4k.jpg", {0.95f, 0.92f, 0.90f}, {0.10f, 0.10f, 0.10f}, 12.0f);

    bool okGround  = gGroundObj.load("aset 3d/tanah.obj", sceneOverrides);
    bool okTrack   = gTrackObj.load("aset 3d/rel_kereta_melingkar.obj", sceneOverrides);
    bool okStation = gStationObj.load("aset 3d/bangunan_stasiun.obj", sceneOverrides);
    bool okTree    = gTreeObj.load("aset 3d/pohon.obj", treeOverrides);

    if (!okGround || !okTrack || !okStation || !okTree) {
        std::cout << "Pastikan folder 'aset 3d/' dan 'texture_kayu.jpg' ada di working directory!\n";
    }
    std::cout << std::flush;

    buildTrack();

    GroupHud groupHud;
    groupHud.init();

    // ---- parameter animasi kereta ----
    float trainDist = 0.0f;
    const float trainSpeed = 3.2f;
    glm::vec3 wagonColor[3] = {
        glm::vec3(1.00f, 1.00f, 1.00f),
        glm::vec3(1.10f, 0.98f, 0.80f),
        glm::vec3(0.85f, 1.05f, 1.12f)
    };

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        if (deltaTime > 0.1f) deltaTime = 0.1f;

        processInput(window);

        // ---- update gerak otonom di atas rel_kereta_melingkar.obj ----
        trainDist += trainSpeed * deltaTime;
        if (trainDist > trackLen) trainDist -= trackLen;

        glClearColor(0.04f, 0.06f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(gProg);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(glGetUniformLocation(gProg, "texture1"), 0);

        // ---- kamera ----
        int dw, dh;
        glfwGetFramebufferSize(window, &dw, &dh);
        if (dh == 0) dh = 1;
        float aspect = (float)dw / (float)dh;

        glm::mat4 projection;
        if (currMode == PERSPECTIVE)
            projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 150.0f);
        else
            projection = glm::ortho(-orthoSize * aspect, orthoSize * aspect,
                                    -orthoSize, orthoSize, -60.0f, 150.0f);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);

        glUniformMatrix4fv(glGetUniformLocation(gProg, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(gProg, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform3f(glGetUniformLocation(gProg, "viewPos"), cameraPos.x, cameraPos.y, cameraPos.z);

        // ---- headlight mengikuti lokomotif ----
        glm::vec3 locoPos;
        float locoHead;
        trackAt(trainDist, locoPos, locoHead);
        glm::mat4 locoM = trainMatrix(trainDist);
        glm::vec3 fwd(cos(locoHead), 0.0f, -sin(locoHead));
        glm::vec3 spotPos = glm::vec3(locoM * glm::vec4(0.75f, 0.5f, 0.0f, 1.0f));
        glm::vec3 spotDir = glm::normalize(fwd + glm::vec3(0, -0.12f, 0));

        updateSmoke(deltaTime, locoM, fwd);

        glUniform3f(glGetUniformLocation(gProg, "sunDir"), -0.3f, -1.0f, -0.2f);
        glUniform3f(glGetUniformLocation(gProg, "spotPos"), spotPos.x, spotPos.y, spotPos.z);
        glUniform3f(glGetUniformLocation(gProg, "spotDir"), spotDir.x, spotDir.y, spotDir.z);
        glUniform1f(glGetUniformLocation(gProg, "spotInner"), cos(glm::radians(16.0f)));
        glUniform1f(glGetUniformLocation(gProg, "spotOuter"), cos(glm::radians(30.0f)));
        glUniform1f(glGetUniformLocation(gProg, "spotOn"), headlightOn ? 1.0f : 0.0f);

        // ---- gambar scene (.OBJ) ----
        drawEnvironment();
        drawStation();
        for (const TreeInfo& t : trees) drawTree(t);

        // ---- gambar kereta & asap ----
        drawLoco(locoM);
        for (int k = 0; k < 3; k++) {
            drawWagon(trainMatrix(trainDist - (1.4f + 1.15f * k) * TRAIN_SCALE), wagonColor[k]);
        }
        drawSmoke();

        if (showGroupInfo) {
            groupHud.draw(dw, dh);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    gCube->cleanup();
    gCyl->cleanup();
    gGroundObj.cleanup();
    gTrackObj.cleanup();
    gStationObj.cleanup();
    gTreeObj.cleanup();
    groupHud.cleanup();
    glDeleteProgram(gProg);

    glfwTerminate();
    return 0;
}