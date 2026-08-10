
// =============================================================================
// Project 10: Advanced Shader Mapping
//
// Sphere   — Environment Mapping using real Humus cube map (6 face images)
//            Credit: Emil Persson (Humus), CC Attribution 3.0, humus.name
// Cube     — Parallax Mapping  (brick height map offsets UV coords)
// Cylinder — Bump Mapping      (brick gradient perturbs surface normals)
//
// Camera controls: same as Project 9 (see console on launch)
// =============================================================================

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <cmath>

#include "bump_map_data.h"    // BUMP_DATA  256x256 grayscale
#include "brick_tex_data.h"   // BRICK_DATA 256x256 RGB
#include "cubemap_data.h"     // CM_POSX/NEGX/POSY/NEGY/POSZ/NEGZ 128x128 RGB

const int WIN_W = 1000;
const int WIN_H = 700;

// =============================================================================
// VERTEX SHADER
// Passes world-space position, normal, UV to fragment stage.
// For the skybox pass, position is used directly as the cube map direction.
// =============================================================================
const char* VERT_SRC = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat3 uNormalMat;

out vec3 vFragPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vWorldPos;   // raw model-space position for cube map direction

void main() {
    vec4 world  = uModel * vec4(aPos, 1.0);
    vFragPos    = world.xyz;
    vNormal     = normalize(uNormalMat * aNormal);
    vUV         = aUV;
    vWorldPos   = aPos;   // sphere vertices are on unit sphere, good as directions
    gl_Position = uProj * uView * world;
}
)";

// =============================================================================
// SKYBOX VERTEX SHADER — renders the cube map as a background box
// =============================================================================
const char* SKY_VERT = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uView;
uniform mat4 uProj;
out vec3 vDir;
void main() {
    vDir = aPos;
    // Remove translation from view matrix so skybox stays centred on camera
    mat4 v = mat4(mat3(uView));
    vec4 pos = uProj * v * vec4(aPos, 1.0);
    gl_Position = pos.xyww;   // set z=w so depth = 1.0 (always at far plane)
}
)";

// =============================================================================
// SKYBOX FRAGMENT SHADER
// =============================================================================
const char* SKY_FRAG = R"(
#version 330 core
in vec3 vDir;
uniform samplerCube uSkybox;
out vec4 FragColor;
void main() {
    FragColor = texture(uSkybox, vDir);
}
)";

// =============================================================================
// MAIN FRAGMENT SHADER
// Mode 0 = checkerboard floor
// Mode 1 = environment mapping (real cube map reflection)
// Mode 2 = parallax mapping (cube)
// Mode 3 = bump mapping (cylinder)
// =============================================================================
const char* FRAG_SRC = R"(
#version 330 core
in vec3 vFragPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vWorldPos;

uniform int           uMode;
uniform vec3          uLightPos;
uniform vec3          uViewPos;
uniform sampler2D     uBumpMap;
uniform sampler2D     uBrickTex;
uniform samplerCube   uEnvMap;    // real Humus cube map

out vec4 FragColor;

// Finite-difference gradient of bump map
vec2 bumpGrad(vec2 uv) {
    float s  = 1.0 / 256.0;
    float hR = texture(uBumpMap, uv + vec2(s, 0)).r;
    float hL = texture(uBumpMap, uv - vec2(s, 0)).r;
    float hU = texture(uBumpMap, uv + vec2(0, s)).r;
    float hD = texture(uBumpMap, uv - vec2(0, s)).r;
    return vec2(hR - hL, hU - hD);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightPos - vFragPos);
    vec3 V = normalize(uViewPos  - vFragPos);
    vec3 H = normalize(L + V);

    // ── Mode 0: Checkerboard ────────────────────────────────────────────────
    if (uMode == 0) {
        float c = mod(floor(vUV.x*8.0) + floor(vUV.y*8.0), 2.0);
        FragColor = vec4(mix(vec3(0.90), vec3(0.15), c), 1.0);
        return;
    }

    // ── Mode 1: Environment mapping — real cube map ─────────────────────────
    // Reflect the view direction about the surface normal, then sample the
    // Humus cube map. This gives a physically correct mirror-like reflection
    // showing the actual park environment from all six directions.
    if (uMode == 1) {
        vec3 R      = reflect(-V, N);
        vec3 envCol = texture(uEnvMap, R).rgb;
        // Subtle Phong specular highlight on top of reflection
        float spec  = pow(max(dot(N, H), 0.0), 128.0);
        FragColor   = vec4(envCol + 0.4 * spec * vec3(1.0), 1.0);
        return;
    }

    // ── Mode 2: Parallax mapping ────────────────────────────────────────────
    if (uMode == 2) {
        float h      = texture(uBumpMap, vUV).r;
        vec2  offset = (V.xy / max(V.z, 0.1)) * (h * 0.05);
        vec2  sUV    = vUV - offset;
        vec3  brick  = texture(uBrickTex, sUV).rgb;
        float diff   = max(dot(N, L), 0.0);
        float spec   = pow(max(dot(N, H), 0.0), 32.0);
        FragColor    = vec4((0.15 + 0.8*diff)*brick + 0.3*spec, 1.0);
        return;
    }

    // ── Mode 3: Bump mapping ────────────────────────────────────────────────
    if (uMode == 3) {
        vec2 grad   = bumpGrad(vUV);
        vec3 T      = normalize(vec3(1,0,0) - dot(vec3(1,0,0), N)*N);
        vec3 B      = cross(N, T);
        vec3 Np     = normalize(N + 3.0*(grad.x*T + grad.y*B));
        vec3 brick  = texture(uBrickTex, vUV).rgb;
        float diff  = max(dot(Np, L), 0.0);
        float spec  = pow(max(dot(Np, H), 0.0), 16.0);
        FragColor   = vec4((0.15 + 0.8*diff)*brick + 0.2*spec, 1.0);
        return;
    }
}
)";

// Unit cube vertex data (pos + normal + uv, 8 floats/vertex)
const float CUBE_VERTS[] = {
    -0.5f,-0.5f,-0.5f,0,0,-1,0,0,  0.5f,-0.5f,-0.5f,0,0,-1,1,0,  0.5f,0.5f,-0.5f,0,0,-1,1,1,
     0.5f, 0.5f,-0.5f,0,0,-1,1,1, -0.5f,0.5f,-0.5f, 0,0,-1,0,1, -0.5f,-0.5f,-0.5f,0,0,-1,0,0,
    -0.5f,-0.5f, 0.5f,0,0,1,0,0,  0.5f,-0.5f,0.5f, 0,0,1,1,0,  0.5f,0.5f,0.5f, 0,0,1,1,1,
     0.5f, 0.5f, 0.5f,0,0,1,1,1, -0.5f,0.5f,0.5f,  0,0,1,0,1, -0.5f,-0.5f,0.5f, 0,0,1,0,0,
    -0.5f, 0.5f, 0.5f,-1,0,0,1,0,-0.5f,0.5f,-0.5f,-1,0,0,1,1,-0.5f,-0.5f,-0.5f,-1,0,0,0,1,
    -0.5f,-0.5f,-0.5f,-1,0,0,0,1,-0.5f,-0.5f,0.5f,-1,0,0,0,0,-0.5f,0.5f,0.5f, -1,0,0,1,0,
     0.5f, 0.5f, 0.5f,1,0,0,1,0,  0.5f,0.5f,-0.5f, 1,0,0,1,1,  0.5f,-0.5f,-0.5f,1,0,0,0,1,
     0.5f,-0.5f,-0.5f,1,0,0,0,1,  0.5f,-0.5f,0.5f, 1,0,0,0,0,  0.5f,0.5f,0.5f,  1,0,0,1,0,
    -0.5f,-0.5f,-0.5f,0,-1,0,0,1, 0.5f,-0.5f,-0.5f,0,-1,0,1,1, 0.5f,-0.5f,0.5f,0,-1,0,1,0,
     0.5f,-0.5f, 0.5f,0,-1,0,1,0,-0.5f,-0.5f,0.5f, 0,-1,0,0,0,-0.5f,-0.5f,-0.5f,0,-1,0,0,1,
    -0.5f, 0.5f,-0.5f,0,1,0,0,1,  0.5f,0.5f,-0.5f, 0,1,0,1,1,  0.5f,0.5f,0.5f, 0,1,0,1,0,
     0.5f, 0.5f, 0.5f,0,1,0,1,0, -0.5f,0.5f,0.5f,  0,1,0,0,0, -0.5f,0.5f,-0.5f,0,1,0,0,1,
};

// Skybox cube (positions only, large box surrounding scene)
const float SKY_VERTS[] = {
    -1,-1,-1,  1,-1,-1,  1, 1,-1, -1, 1,-1, -1,-1,-1,  1, 1,-1,
    -1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1, -1,-1, 1,  1, 1, 1,
    -1, 1, 1, -1, 1,-1, -1,-1,-1, -1,-1,-1, -1,-1, 1, -1, 1, 1,
     1, 1, 1,  1, 1,-1,  1,-1,-1,  1,-1,-1,  1,-1, 1,  1, 1, 1,
    -1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1,-1,  1,-1, 1, -1,-1, 1,
    -1, 1,-1,  1, 1,-1,  1, 1, 1, -1, 1,-1,  1, 1, 1, -1, 1, 1,
};

// GPU handles
GLuint g_cubeVAO, g_cubeVBO;
GLuint g_cylVAO, g_cylVBO;
GLuint g_sphVAO, g_sphVBO, g_sphEBO;
GLuint g_skyVAO, g_skyVBO;
GLuint g_bumpTex, g_brickTex, g_envTex;
GLuint g_prog, g_skyProg;
int    g_cylVertCount = 0, g_sphIndexCount = 0;

// Camera
glm::vec3 g_pos = glm::vec3(0.0f, 2.5f, 8.0f);
float g_yaw = -90.f, g_pitch = -15.f, g_roll = 0.f;
const glm::vec3 DP = glm::vec3(0, 2.5f, 8); const float DY = -90, DPI = -15, DR = 0;
const glm::vec3 LIGHT_POS = glm::vec3(2, 8, 4);

// Upload grayscale texture
GLuint upTex1(const unsigned char* d, int w, int h) {
    GLuint id; glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, d);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return id;
}
// Upload RGB texture
GLuint upTex3(const unsigned char* d, int w, int h) {
    GLuint id; glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, d);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return id;
}

// Upload the 6-face cube map texture
GLuint uploadCubeMap() {
    GLuint id; glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_CUBE_MAP, id);
    // Order: +X -X +Y -Y +Z -Z
    struct Face { GLenum target; const unsigned char* data; };
    Face faces[] = {
        {GL_TEXTURE_CUBE_MAP_POSITIVE_X, CM_POSX},
        {GL_TEXTURE_CUBE_MAP_NEGATIVE_X, CM_NEGX},
        {GL_TEXTURE_CUBE_MAP_POSITIVE_Y, CM_POSY},
        {GL_TEXTURE_CUBE_MAP_NEGATIVE_Y, CM_NEGY},
        {GL_TEXTURE_CUBE_MAP_POSITIVE_Z, CM_POSZ},
        {GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, CM_NEGZ},
    };
    for (auto& f : faces)
        glTexImage2D(f.target, 0, GL_RGB, CM_SIZE, CM_SIZE, 0, GL_RGB, GL_UNSIGNED_BYTE, f.data);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    return id;
}

void buildCylinder(int seg = 32) {
    std::vector<float> v; const float pi = 3.14159265f;
    for (int i = 0; i < seg; ++i) {
        float a0 = 2 * pi * i / seg, a1 = 2 * pi * (i + 1) / seg;
        float x0 = .5f * cosf(a0), z0 = .5f * sinf(a0), x1 = .5f * cosf(a1), z1 = .5f * sinf(a1);
        float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;
        v.insert(v.end(), { x0,-.5f,z0,cosf(a0),0,sinf(a0),u0,0 });
        v.insert(v.end(), { x1,-.5f,z1,cosf(a1),0,sinf(a1),u1,0 });
        v.insert(v.end(), { x1,.5f,z1,cosf(a1),0,sinf(a1),u1,1 });
        v.insert(v.end(), { x0,-.5f,z0,cosf(a0),0,sinf(a0),u0,0 });
        v.insert(v.end(), { x1,.5f,z1,cosf(a1),0,sinf(a1),u1,1 });
        v.insert(v.end(), { x0,.5f,z0,cosf(a0),0,sinf(a0),u0,1 });
        v.insert(v.end(), { 0,.5f,0,0,1,0,.5f,.5f, x0,.5f,z0,0,1,0,u0,1, x1,.5f,z1,0,1,0,u1,1 });
        v.insert(v.end(), { 0,-.5f,0,0,-1,0,.5f,.5f, x1,-.5f,z1,0,-1,0,u1,0, x0,-.5f,z0,0,-1,0,u0,0 });
    }
    g_cylVertCount = (int)v.size() / 8;
    glGenVertexArrays(1, &g_cylVAO); glGenBuffers(1, &g_cylVBO);
    glBindVertexArray(g_cylVAO); glBindBuffer(GL_ARRAY_BUFFER, g_cylVBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);          glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

void buildSphere(int st = 32, int sl = 32) {
    std::vector<float> v; std::vector<unsigned int> idx; const float pi = 3.14159265f;
    for (int i = 0; i <= st; ++i) {
        float phi = pi * i / st;
        for (int j = 0; j <= sl; ++j) {
            float th = 2 * pi * j / sl;
            float x = .5f * sinf(phi) * cosf(th), y = .5f * cosf(phi), z = .5f * sinf(phi) * sinf(th);
            v.insert(v.end(), { x,y,z, x * 2,y * 2,z * 2, (float)j / sl,(float)i / st });
        }
    }
    for (int i = 0; i < st; ++i) for (int j = 0; j < sl; ++j) {
        int a = i * (sl + 1) + j;
        idx.push_back(a); idx.push_back(a + sl + 1); idx.push_back(a + 1);
        idx.push_back(a + 1); idx.push_back(a + sl + 1); idx.push_back(a + sl + 2);
    }
    g_sphIndexCount = (int)idx.size();
    glGenVertexArrays(1, &g_sphVAO); glGenBuffers(1, &g_sphVBO); glGenBuffers(1, &g_sphEBO);
    glBindVertexArray(g_sphVAO);
    glBindBuffer(GL_ARRAY_BUFFER, g_sphVBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_sphEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned int), idx.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);          glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

GLuint compileShader(GLenum t, const char* s) {
    GLuint id = glCreateShader(t); glShaderSource(id, 1, &s, nullptr); glCompileShader(id);
    int ok; glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[512]; glGetShaderInfoLog(id, 512, nullptr, l); std::cerr << l; }
    return id;
}
GLuint makeProgram(const char* vs, const char* fs) {
    GLuint v = compileShader(GL_VERTEX_SHADER, vs), f = compileShader(GL_FRAGMENT_SHADER, fs);
    GLuint p = glCreateProgram(); glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f); return p;
}

void setUniforms(const glm::mat4& model, const glm::mat4& view, const glm::mat4& proj, int mode) {
    glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(model)));
    glUniformMatrix4fv(glGetUniformLocation(g_prog, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(g_prog, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_prog, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniformMatrix3fv(glGetUniformLocation(g_prog, "uNormalMat"), 1, GL_FALSE, glm::value_ptr(nm));
    glUniform3fv(glGetUniformLocation(g_prog, "uLightPos"), 1, glm::value_ptr(LIGHT_POS));
    glUniform3fv(glGetUniformLocation(g_prog, "uViewPos"), 1, glm::value_ptr(g_pos));
    glUniform1i(glGetUniformLocation(g_prog, "uMode"), mode);
    // Texture units
    glUniform1i(glGetUniformLocation(g_prog, "uBumpMap"), 0);
    glUniform1i(glGetUniformLocation(g_prog, "uBrickTex"), 1);
    glUniform1i(glGetUniformLocation(g_prog, "uEnvMap"), 2);
}

glm::mat4 getView() {
    glm::vec3 f;
    f.x = cosf(glm::radians(g_yaw)) * cosf(glm::radians(g_pitch));
    f.y = sinf(glm::radians(g_pitch));
    f.z = sinf(glm::radians(g_yaw)) * cosf(glm::radians(g_pitch));
    f = glm::normalize(f);
    glm::mat4 rm = glm::rotate(glm::mat4(1), glm::radians(g_roll), f);
    glm::vec3 up = glm::normalize(glm::vec3(rm * glm::vec4(0, 1, 0, 0)));
    return glm::lookAt(g_pos, g_pos + f, up);
}

void drawScene(const glm::mat4& view, const glm::mat4& proj) {
    // Bind all textures
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_bumpTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, g_brickTex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_CUBE_MAP, g_envTex);

    glUseProgram(g_prog);

    // Floor — checkerboard
    setUniforms(glm::scale(glm::mat4(1), { 16,.05f,16 }), view, proj, 0);
    glBindVertexArray(g_cubeVAO); glDrawArrays(GL_TRIANGLES, 0, 36);

    // Sphere — real cube map environment reflection
    glm::mat4 sm = glm::scale(glm::translate(glm::mat4(1), { -3,1,0 }), { 2,2,2 });
    setUniforms(sm, view, proj, 1);
    glBindVertexArray(g_sphVAO);
    glDrawElements(GL_TRIANGLES, g_sphIndexCount, GL_UNSIGNED_INT, 0);

    // Cube — parallax mapping
    glm::mat4 cm = glm::scale(glm::translate(glm::mat4(1), { 0,1,0 }), { 2,2,2 });
    setUniforms(cm, view, proj, 2);
    glBindVertexArray(g_cubeVAO); glDrawArrays(GL_TRIANGLES, 0, 36);

    // Cylinder — bump mapping
    glm::mat4 ym = glm::scale(glm::translate(glm::mat4(1), { 3,1,0 }), { 2,2,2 });
    setUniforms(ym, view, proj, 3);
    glBindVertexArray(g_cylVAO); glDrawArrays(GL_TRIANGLES, 0, g_cylVertCount);

    // Skybox — draw last with depth test LEQUAL so it fills background
    glDepthFunc(GL_LEQUAL);
    glUseProgram(g_skyProg);
    glUniformMatrix4fv(glGetUniformLocation(g_skyProg, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_skyProg, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniform1i(glGetUniformLocation(g_skyProg, "uSkybox"), 2);
    glBindVertexArray(g_skyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glDepthFunc(GL_LESS);
}

void fbCB(GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); }
void keyCB(GLFWwindow* win, int key, int, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
    bool ctrl = (mods & GLFW_MOD_CONTROL) != 0, shift = (mods & GLFW_MOD_SHIFT) != 0;
    if (key == GLFW_KEY_ESCAPE) { glfwSetWindowShouldClose(win, true); return; }
    if (key == GLFW_KEY_R) { g_pos = DP; g_yaw = DY; g_pitch = DPI; g_roll = DR; return; }
    if (key == GLFW_KEY_COMMA) { g_roll += 2; return; }
    if (key == GLFW_KEY_PERIOD) { g_roll -= 2; return; }
    if (key == GLFW_KEY_RIGHT) { if (ctrl)g_yaw += 2;   else g_pos.x += 1; }
    if (key == GLFW_KEY_LEFT) { if (ctrl)g_yaw -= 2;   else g_pos.x -= 1; }
    if (key == GLFW_KEY_UP) { if (ctrl)g_pitch -= 2; else if (shift)g_pos.z -= 1; else g_pos.y += 1; }
    if (key == GLFW_KEY_DOWN) { if (ctrl)g_pitch += 2; else if (shift)g_pos.z += 1; else g_pos.y -= 1; }
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* win = glfwCreateWindow(WIN_W, WIN_H,
        "Project 10: Env + Parallax + Bump  [See console]", nullptr, nullptr);
    if (!win) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);
    glfwSetFramebufferSizeCallback(win, fbCB);
    glfwSetKeyCallback(win, keyCB);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;
    glEnable(GL_DEPTH_TEST); glEnable(GL_MULTISAMPLE);

    g_prog = makeProgram(VERT_SRC, FRAG_SRC);
    g_skyProg = makeProgram(SKY_VERT, SKY_FRAG);

    // Upload cube geometry
    glGenVertexArrays(1, &g_cubeVAO); glGenBuffers(1, &g_cubeVBO);
    glBindVertexArray(g_cubeVAO); glBindBuffer(GL_ARRAY_BUFFER, g_cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(CUBE_VERTS), CUBE_VERTS, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);          glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    // Skybox VAO (positions only)
    glGenVertexArrays(1, &g_skyVAO); glGenBuffers(1, &g_skyVBO);
    glBindVertexArray(g_skyVAO); glBindBuffer(GL_ARRAY_BUFFER, g_skyVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(SKY_VERTS), SKY_VERTS, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    buildCylinder(32);
    buildSphere(32, 32);

    g_bumpTex = upTex1(BUMP_DATA, BUMP_W, BUMP_H);
    g_brickTex = upTex3(BRICK_DATA, BRICK_W, BRICK_H);
    g_envTex = uploadCubeMap();

    glm::mat4 proj = glm::perspective(glm::radians(45.f), (float)WIN_W / WIN_H, .1f, 100.f);
    glClearColor(0, 0, 0, 1);

    std::cout << "Controls: Arrow=slide X/Y | Shift+Up/Dn=slide Z | Ctrl+Arrow=pitch/yaw | </>=roll | R=reset | ESC=quit\n";

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawScene(getView(), proj);
        glfwSwapBuffers(win);
    }

    glDeleteTextures(1, &g_bumpTex); glDeleteTextures(1, &g_brickTex); glDeleteTextures(1, &g_envTex);
    glDeleteVertexArrays(1, &g_cubeVAO); glDeleteBuffers(1, &g_cubeVBO);
    glDeleteVertexArrays(1, &g_cylVAO);  glDeleteBuffers(1, &g_cylVBO);
    glDeleteVertexArrays(1, &g_sphVAO);  glDeleteBuffers(1, &g_sphVBO); glDeleteBuffers(1, &g_sphEBO);
    glDeleteVertexArrays(1, &g_skyVAO);  glDeleteBuffers(1, &g_skyVBO);
    glDeleteProgram(g_prog); glDeleteProgram(g_skyProg);
    glfwTerminate(); return 0;
}

























