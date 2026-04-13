#undef GLFW_DLL
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>
#include <cstdio>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/string_cast.hpp>

#include "Libs/Window.h"
#include "Libs/Shader.h"
#include "Libs/Mesh.h"

static const GLint WIDTH = 1024, HEIGHT = 768;

enum SolverMode { SOLVER_CCD, SOLVER_DLS };
enum DebugMode  { DEBUG_FULL, DEBUG_DIFFUSE, DEBUG_SPECULAR };

namespace Geometry {
    static float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
    static glm::vec3 getTranslation(const glm::mat4& m) { return glm::vec3(m[3]); }
    
    static std::pair<std::vector<VertexPNU>, std::vector<unsigned int>> makeCube() {
        std::vector<VertexPNU> v = {
            {{-0.5f,-0.5f, 0.5f},{0,0,1},{0,0}}, {{ 0.5f,-0.5f, 0.5f},{0,0,1},{1,0}},
            {{ 0.5f, 0.5f, 0.5f},{0,0,1},{1,1}}, {{-0.5f, 0.5f, 0.5f},{0,0,1},{0,1}},
            {{ 0.5f,-0.5f,-0.5f},{0,0,-1},{0,0}},{{-0.5f,-0.5f,-0.5f},{0,0,-1},{1,0}},
            {{-0.5f, 0.5f,-0.5f},{0,0,-1},{1,1}},{{ 0.5f, 0.5f,-0.5f},{0,0,-1},{0,1}},
            {{-0.5f,-0.5f,-0.5f},{-1,0,0},{0,0}},{{-0.5f,-0.5f, 0.5f},{-1,0,0},{1,0}},
            {{-0.5f, 0.5f, 0.5f},{-1,0,0},{1,1}}, {{-0.5f, 0.5f,-0.5f},{-1,0,0},{0,1}},
            {{ 0.5f,-0.5f, 0.5f},{1,0,0},{0,0}},  {{ 0.5f,-0.5f,-0.5f},{1,0,0},{1,0}},
            {{ 0.5f, 0.5f,-0.5f},{1,0,0},{1,1}},  {{ 0.5f, 0.5f, 0.5f},{1,0,0},{0,1}},
            {{-0.5f, 0.5f, 0.5f},{0,1,0},{0,0}},  {{ 0.5f, 0.5f, 0.5f},{0,1,0},{1,0}},
            {{ 0.5f, 0.5f,-0.5f},{0,1,0},{1,1}},  {{-0.5f, 0.5f,-0.5f},{0,1,0},{0,1}},
            {{-0.5f,-0.5f,-0.5f},{0,-1,0},{0,0}}, {{ 0.5f,-0.5f,-0.5f},{0,-1,0},{1,0}},
            {{ 0.5f,-0.5f, 0.5f},{0,-1,0},{1,1}}, {{-0.5f,-0.5f, 0.5f},{0,-1,0},{0,1}},
        };
        std::vector<unsigned int> idx;
        for (unsigned f = 0; f < 6; ++f) {
            unsigned b = f * 4;
            idx.insert(idx.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
        }
        return {v, idx};
    }

    static std::pair<std::vector<VertexPNU>, std::vector<unsigned int>> makeSphere(int stacks = 32, int slices = 32) {
        std::vector<VertexPNU> verts;
        std::vector<unsigned int> idx;
        for (int i = 0; i <= stacks; ++i) {
            float phi = glm::pi<float>() * i / stacks;
            for (int j = 0; j <= slices; ++j) {
                float theta = 2.0f * glm::pi<float>() * j / slices;
                glm::vec3 n = { std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta) };
                verts.push_back({ n, n, { (float)j / slices, (float)i / stacks } });
            }
        }
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < slices; ++j) {
                unsigned a = i * (slices + 1) + j, b = a + 1, c = a + (slices + 1), d = c + 1;
                idx.insert(idx.end(), {a, c, b, b, c, d});
            }
        }
        return {verts, idx};
    }

    static std::pair<std::vector<VertexPNU>, std::vector<unsigned int>> makePlane(float s = 5.0f) {
        std::vector<VertexPNU> v = {
            {{-s, 0, -s}, {0, 1, 0}, {0, 0}}, {{ s, 0, -s}, {0, 1, 0}, {1, 0}},
            {{ s, 0,  s}, {0, 1, 0}, {1, 1}}, {{-s, 0,  s}, {0, 1, 0}, {0, 1}},
        };
        return {v, {0, 1, 2, 0, 2, 3}};
    }
}

namespace RenderUtils {
    struct LinesGL {
        GLuint VAO = 0, VBO = 0;
        GLsizei vertexCount = 0;
        LinesGL() {}
        LinesGL(float* data, size_t byteSize) {
            vertexCount = (GLsizei)(byteSize / (sizeof(float) * 6));
            glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, byteSize, data, GL_STATIC_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(1);
        }
        void Render() { glBindVertexArray(VAO); glDrawArrays(GL_LINES, 0, vertexCount); }
    };

    static LinesGL makeAxes(float s = 0.5f) {
        float d[] = {
            0,0,0,1,0,0, s,0,0,1,0,0,
            0,0,0,0,1,0, 0,s,0,0,1,0,
            0,0,0,0,0,1, 0,0,s,0,0,1
        };
        
        return LinesGL(d, sizeof(d));
    }

    struct DynamicLine {
        GLuint VAO = 0, VBO = 0;
        DynamicLine() {}  // GL init deferred to init()
        void init() {
            glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, 12 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(1);
        }
        void Update(glm::vec3 a, glm::vec3 b, glm::vec3 col) {
            float d[] = { a.x,a.y,a.z, col.x,col.y,col.z, b.x,b.y,b.z, col.x,col.y,col.z };
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(d), d);
        }
        void Render() { glBindVertexArray(VAO); glDrawArrays(GL_LINES, 0, 2); }
    };
}

struct Node {
    int parent = -1;
    glm::mat4 localFrame = glm::mat4(1.0f);
    glm::mat4 worldFrame = glm::mat4(1.0f);
    glm::mat4 drawFromFrame = glm::mat4(1.0f);
    glm::vec3 color = glm::vec3(1.0f);
};

class LampRig {
public:
    enum { RIG_BASE = 0, RIG_YAW = 1, RIG_PITCH = 2, RIG_HEAD = 3, RIG_COUNT = 4 };
    std::vector<Node> nodes;
    
    float yaw = 0.0f;
    float pitch = 0.0f;
    
    const float L_ARM = 0.8f;
    const float L_HEAD = 0.4f;
    const glm::vec3 ORIGIN = glm::vec3(2.0f, 0.0f, -1.0f);

    LampRig() {
        nodes.resize(RIG_COUNT);
        nodes[RIG_YAW].parent   = RIG_BASE;
        nodes[RIG_PITCH].parent = RIG_YAW;
        nodes[RIG_HEAD].parent  = RIG_PITCH;
        
        nodes[RIG_BASE].color  = glm::vec3(0.4f, 0.4f, 0.4f);
        nodes[RIG_YAW].color   = glm::vec3(0.6f, 0.3f, 0.1f);
        nodes[RIG_PITCH].color = glm::vec3(0.2f, 0.5f, 0.8f);
        nodes[RIG_HEAD].color  = glm::vec3(1.0f, 0.5f, 0.0f);
        
        rebuild();
    }

    void reset() {
        yaw = 0.0f;
        pitch = 0.0f;
        rebuild();
    }

    void rebuild() {
        nodes[RIG_BASE].localFrame
            = glm::translate(glm::mat4(1.0f), ORIGIN);
        nodes[RIG_BASE].drawFromFrame
            = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 0.2f, 1.0f));

        nodes[RIG_YAW].localFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.20f, 0)) *
                glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
        nodes[RIG_YAW].drawFromFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.05f, 0)) *
              glm::scale(glm::mat4(1.0f), glm::vec3(0.15f, 1.5f, 0.15f));
        
        nodes[RIG_PITCH].localFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, L_ARM, 0)) *
                glm::rotate(glm::mat4(1.0f), pitch, glm::vec3(1, 0, 0));
        nodes[RIG_PITCH].drawFromFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.05f, 0)) *
              glm::scale(glm::mat4(1.0f), glm::vec3(0.15f, 0.5f, 0.15f));
        
        nodes[RIG_HEAD].localFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, L_HEAD, 0));
        nodes[RIG_HEAD].drawFromFrame
            = glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.05f, 0)) *
              glm::scale(glm::mat4(1.0f), glm::vec3(0.25f, 0.25f, 0.25f));

        for (size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].parent < 0)
                nodes[i].worldFrame = nodes[i].localFrame;
            else
                nodes[i].worldFrame
                    = nodes[nodes[i].parent].worldFrame *
                      nodes[i].localFrame;
        }
    }

    glm::vec3 getLightPos() const
    {
        return Geometry::getTranslation(nodes[RIG_HEAD].worldFrame);
    }
    
    glm::vec3 getLightDir() const
    {
        return glm::normalize(glm::vec3(nodes[RIG_HEAD].worldFrame * glm::vec4(0, 1, 0, 0)));
    }
};

class IKSolver {
private:
    struct JointInfo {
        int node;
        float* angle;
        glm::vec3 localAxis;
        float lo, hi;
    };

    glm::vec3 projectOntoPlane(const glm::vec3& v, const glm::vec3& axis) {
        glm::vec3 ax = glm::normalize(axis);
        return v - glm::dot(v, ax) * ax;
    }

    float signedAngleAroundAxis(const glm::vec3& a, const glm::vec3& b, const glm::vec3& axis) {
        glm::vec3 aa = glm::normalize(a), bb = glm::normalize(b), ax = glm::normalize(axis);
        float ang = std::acos(glm::clamp(glm::dot(aa, bb), -1.0f, 1.0f));
        if (glm::dot(ax, glm::cross(aa, bb)) < 0.0f) ang = -ang;
        return ang;
    }

public:
    float lambda  = 0.35f;
    float maxStep = glm::radians(10.0f);
    int   iter    = 10;
    bool  enabled = true;

    void solveCCD(LampRig& rig, const glm::vec3& target) {
        JointInfo chain[] = {
            { LampRig::RIG_PITCH, &rig.pitch, glm::vec3(1,0,0), glm::radians(-180.0f), glm::radians(180.0f) },
            { LampRig::RIG_YAW,   &rig.yaw,   glm::vec3(0,1,0), -glm::pi<float>(),     glm::pi<float>() }
        };

        for (int it = 0; it < iter; ++it) {
            for (int ji = 0; ji < 2; ++ji) {
                glm::vec3 ep = rig.getLightPos();
                JointInfo& jd = chain[ji];
                glm::vec3 jp = Geometry::getTranslation(rig.nodes[jd.node].worldFrame);
                glm::vec3 axW = glm::normalize(glm::mat3(rig.nodes[jd.node].worldFrame) * jd.localAxis);
                
                glm::vec3 pEnd = projectOntoPlane(ep - jp, axW);
                glm::vec3 pTar = projectOntoPlane(target - jp, axW);
                
                if (glm::length(pEnd) > 1e-5f && glm::length(pTar) > 1e-5f) {
                    float d = Geometry::clampf(signedAngleAroundAxis(pEnd, pTar, axW) * 0.8f, -maxStep, maxStep);
                    *jd.angle = Geometry::clampf(*jd.angle + d, jd.lo, jd.hi);
                    rig.rebuild();
                }
            }
        }
    }

    void solveDLS(LampRig& rig, const glm::vec3& target) {
        JointInfo chain[] = {
            { LampRig::RIG_PITCH, &rig.pitch, glm::vec3(1,0,0), glm::radians(-180.0f), glm::radians(180.0f) },
            { LampRig::RIG_YAW,   &rig.yaw,   glm::vec3(0,1,0), -glm::pi<float>(),     glm::pi<float>() }
        };

        for (int it = 0; it < iter; ++it) {
            rig.rebuild();
            glm::vec3 ep = rig.getLightPos(), e = target - ep;
            if (glm::length(e) < 0.01f) break;
            
            std::vector<glm::vec3> Jcols(2);
            for (int i = 0; i < 2; ++i) {
                glm::vec3 axW = glm::normalize(glm::mat3(rig.nodes[chain[i].node].worldFrame) * chain[i].localAxis);
                Jcols[i] = glm::cross(axW, ep - Geometry::getTranslation(rig.nodes[chain[i].node].worldFrame));
            }
            
            glm::mat3 A(0.0f);
            for (int r = 0; r < 3; r++) 
                for (int c = 0; c < 3; c++) 
                    for (int k = 0; k < 2; k++) 
                        A[c][r] += Jcols[k][r] * Jcols[k][c];
                        
            float l2 = lambda * lambda; 
            A[0][0] += l2; A[1][1] += l2; A[2][2] += l2;
            
            glm::vec3 x = glm::inverse(A) * e;
            for (int i = 0; i < 2; i++) {
                float dt = Geometry::clampf(glm::dot(Jcols[i], x), -maxStep, maxStep);
                *chain[i].angle = Geometry::clampf(*chain[i].angle + dt, chain[i].lo, chain[i].hi);
            }
        }
    }
};

class Application {
private:
    Window mainWindow;
    Shader pbrSh, lineSh;
    Mesh cubeMesh, sphereMesh, planeMesh;
    
    RenderUtils::LinesGL axes;
    RenderUtils::DynamicLine debugLine;
    
    LampRig rig;
    IKSolver ikSolver;

    // State
    SolverMode solverMode  = SOLVER_CCD;
    DebugMode  debugMode   = DEBUG_FULL;
    glm::vec3  targetPos   = glm::vec3(0, 0.8f, 0);
    glm::vec3  smoothTar   = glm::vec3(0, 0.8f, 0);
    
    bool  animAuto      = true;
    bool  smoothEnabled = true;
    bool  showAxes      = true;
    float animTime      = 0.0f;
    
    // Key States
    int pC = 0, pV = 0, pT = 0, pX = 0, pP = 0, pM = 0;
    int p1 = 0, p2 = 0, p3 = 0, pR = 0;

    bool pressedOnce(int key, int& prev) {
        int cur = glfwGetKey(mainWindow.getWindow(), key);
        bool p = (cur == GLFW_PRESS && prev == GLFW_RELEASE);
        prev = cur; 
        return p;
    }

public:
    Application() : mainWindow(WIDTH, HEIGHT, 3, 3) {}

    int init() {
        if (mainWindow.initialise() != 0) return 1;
        glEnable(GL_DEPTH_TEST);

        pbrSh.CreateFromFiles("Shaders/Midterm/pbr.vert", "Shaders/Midterm/pbr.frag");
        lineSh.CreateFromFiles("Shaders/Lab3/line.vert", "Shaders/Lab3/line.frag");

        auto [cv, ci] = Geometry::makeCube();   cubeMesh.CreateMesh(cv, ci);
        auto [sv, si] = Geometry::makeSphere(); sphereMesh.CreateMesh(sv, si);
        auto [pv, pi] = Geometry::makePlane();  planeMesh.CreateMesh(pv, pi);

        axes = RenderUtils::makeAxes();
        debugLine.init();

        return 0;
    }

    void processInput(float dt) {
        GLFWwindow* w = mainWindow.getWindow();
        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, true);

        // Toggles
        if (pressedOnce(GLFW_KEY_C, pC)) solverMode = SOLVER_CCD;
        if (pressedOnce(GLFW_KEY_V, pV)) solverMode = SOLVER_DLS;
        if (pressedOnce(GLFW_KEY_T, pT)) ikSolver.enabled = !ikSolver.enabled;
        if (pressedOnce(GLFW_KEY_P, pP)) animAuto = !animAuto;
        if (pressedOnce(GLFW_KEY_M, pM)) smoothEnabled = !smoothEnabled;
        if (pressedOnce(GLFW_KEY_X, pX)) showAxes = !showAxes;
        
        // Debug modes
        if (pressedOnce(GLFW_KEY_1, p1)) debugMode = DEBUG_FULL;
        if (pressedOnce(GLFW_KEY_2, p2)) debugMode = DEBUG_DIFFUSE;
        if (pressedOnce(GLFW_KEY_3, p3)) debugMode = DEBUG_SPECULAR;

        // Reset
        if (pressedOnce(GLFW_KEY_R, pR)) {
            rig.reset();
            animTime = 0;
            targetPos = smoothTar = glm::vec3(0, 0.8f, 0);
        }

        // IK Tuning
        if (glfwGetKey(w, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS)  ikSolver.lambda  = std::max(0.01f, ikSolver.lambda - 0.5f * dt);
        if (glfwGetKey(w, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS) ikSolver.lambda  = std::min(5.0f,  ikSolver.lambda + 0.5f * dt);
        if (glfwGetKey(w, GLFW_KEY_COMMA) == GLFW_PRESS)         ikSolver.maxStep = std::max(glm::radians(1.0f), ikSolver.maxStep - glm::radians(20.0f) * dt);
        if (glfwGetKey(w, GLFW_KEY_PERIOD) == GLFW_PRESS)        ikSolver.maxStep = std::min(glm::radians(30.0f), ikSolver.maxStep + glm::radians(20.0f) * dt);
        if (glfwGetKey(w, GLFW_KEY_MINUS) == GLFW_PRESS)         ikSolver.iter    = std::max(1, ikSolver.iter - 1);
        if (glfwGetKey(w, GLFW_KEY_EQUAL) == GLFW_PRESS)         ikSolver.iter    = std::min(100, ikSolver.iter + 1);

        // Manual Target Move
        if (!animAuto) {
            float ms = 1.5f;
            if (glfwGetKey(w, GLFW_KEY_J) == GLFW_PRESS) targetPos.x -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_L) == GLFW_PRESS) targetPos.x += ms * dt;
            if (glfwGetKey(w, GLFW_KEY_I) == GLFW_PRESS) targetPos.y += ms * dt;
            if (glfwGetKey(w, GLFW_KEY_K) == GLFW_PRESS) targetPos.y -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_U) == GLFW_PRESS) targetPos.z -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_O) == GLFW_PRESS) targetPos.z += ms * dt;
        }
    }

    void update(float dt) {
        if (animAuto) {
            animTime += dt;
            targetPos = glm::vec3(
                1.4f * std::sin(animTime * 0.7f), 
                0.8f + 0.3f * std::sin(animTime * 1.1f), 
                1.4f * std::sin(animTime * 0.7f) * std::cos(animTime * 0.7f)
            );
        }

        smoothTar = smoothEnabled 
            ? glm::mix(smoothTar, targetPos, 1.0f - std::exp(-8.0f * dt)) 
            : targetPos;

        if (ikSolver.enabled) {
            if (solverMode == SOLVER_CCD) ikSolver.solveCCD(rig, smoothTar);
            else ikSolver.solveDLS(rig, smoothTar);
        } else {
            rig.rebuild();
        }

        updateWindowTitle();
    }

    void updateWindowTitle() {
        char title[512];
        std::snprintf(title, sizeof(title),
            "Mid-term | Solver:%s IK:%s | Lambda:%.2f Step:%.1f Iterations:%d | Debug Mode:%d | Smooth:%s Anim:%s",
            solverMode == SOLVER_CCD ? "CCD" : "DLS",
            ikSolver.enabled ? "ON" : "OFF",
            ikSolver.lambda,
            glm::degrees(ikSolver.maxStep),
            ikSolver.iter,
            (int)debugMode,
            smoothEnabled ? "ON" : "OFF",
            animAuto ? "ON" : "OFF"
        );
        glfwSetWindowTitle(mainWindow.getWindow(), title);
    }

    void render() {
        glViewport(0, 0, WIDTH, HEIGHT);
        glClearColor(0.1f, 0.1f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::vec3 camPos = glm::vec3(-3, 3.5, 1.5);
        glm::vec3 camTarget = glm::vec3(0.5, 0, -1.5);

        glm::mat4 view = glm::lookAt(camPos, camTarget, glm::vec3(0, 1, 0));
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)WIDTH / (float)HEIGHT, 0.1f, 100.0f);

        glm::vec3 lightPos = rig.getLightPos() + rig.getLightDir() * 0.3f;

        // Setup PBR Uniforms
        pbrSh.UseShader();
        glUniformMatrix4fv(pbrSh.GetUniformLocation("uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(pbrSh.GetUniformLocation("uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3fv(pbrSh.GetUniformLocation("uLightPos"), 1, glm::value_ptr(lightPos));
        glUniform3f (pbrSh.GetUniformLocation("uLightColor"), 1.0f, 0.92f, 0.5f);
        glUniform3f (pbrSh.GetUniformLocation("uCamPos"), camPos.x, camPos.y, camPos.z);
        glUniform1i (pbrSh.GetUniformLocation("uDebugMode"), (int)debugMode);
        glUniform1f (pbrSh.GetUniformLocation("uAO"), 0.15f);

        GLuint uModel = pbrSh.GetUniformLocation("uModel");
        GLuint uAlbedo = pbrSh.GetUniformLocation("uAlbedo");
        GLuint uMetallic = pbrSh.GetUniformLocation("uMetallic");
        GLuint uRoughness = pbrSh.GetUniformLocation("uRoughness");

        // Render Ground Plane
        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
        glUniform3f(uAlbedo, 0.7f, 0.7f, 0.7f); 
        glUniform1f(uMetallic, 0.0f); 
        glUniform1f(uRoughness, 0.6f);
        planeMesh.RenderMesh();

        std::vector<glm::vec3> sphereColors = {
            {0.2f, 0.6f, 0.9f},
            {1.0f, 0.0f, 0.0f}
        };

        std::vector<float> roughnessValues = { 0.1f, 0.4f, 0.8f };

        // Render PBR Spheres
        for (int r = 0; r < 2; r++) {
            for (int c = 0; c < 3; c++) {
                glm::mat4 m
                    = glm::translate(glm::mat4(1.0f), glm::vec3(-1.5f + c, 0.35f, -1.5f + r)) *
                        glm::scale(glm::mat4(1.0f), glm::vec3(0.35f));

                glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(m));
                glUniform3f(uAlbedo, sphereColors[r].x, sphereColors[r].y, sphereColors[r].z);
                glUniform1f(uMetallic, (float)r); 
                glUniform1f(uRoughness, roughnessValues[c]);
                sphereMesh.RenderMesh();
            }
        }

        // Render Target Sphere
        glm::mat4 tarMat = glm::translate(glm::mat4(1.0f), targetPos) * glm::scale(glm::mat4(1.0f), glm::vec3(0.12f));
        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(tarMat));
        glUniform3f(uAlbedo, 1.0f, 0.1f, 0.9f);
        sphereMesh.RenderMesh();

        // Render Rig
        for (auto& n : rig.nodes) {
            glm::mat4 m = n.worldFrame * n.drawFromFrame;
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(m));
            glUniform3fv(uAlbedo, 1, glm::value_ptr(n.color));
            glUniform1f(uMetallic, 1.0f); 
            glUniform1f(uRoughness, 1.0f);
            cubeMesh.RenderMesh();
        }

        // Render Debug Lines
        lineSh.UseShader();
        glUniformMatrix4fv(lineSh.GetUniformLocation("uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(lineSh.GetUniformLocation("uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        
        glUniformMatrix4fv(lineSh.GetUniformLocation("uModel"), 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
        debugLine.Update(lightPos, smoothTar, glm::vec3(1, 1, 0));
        debugLine.Render();

        if (showAxes) {
            for (auto& n : rig.nodes) {
                glUniformMatrix4fv(lineSh.GetUniformLocation("uModel"), 1, GL_FALSE, glm::value_ptr(n.worldFrame));
                axes.Render();
            }
        }

        glfwSwapBuffers(mainWindow.getWindow());
    }

    void run() {
        double lastTime = glfwGetTime();
        while (!glfwWindowShouldClose(mainWindow.getWindow())) {
            double now = glfwGetTime();
            float dt = (float)(now - lastTime);
            lastTime = now;

            glfwPollEvents();
            processInput(dt);
            update(dt);
            render();
        }
    }
};

int main() {
    Application app;
    if (app.init() == 0) {
        app.run();
    }
    return 0;
}