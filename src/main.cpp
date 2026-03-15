#undef GLFW_DLL
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Libs/Window.h"
#include "Libs/Shader.h"
#include "Libs/Mesh.h"

static const GLint WIDTH = 800, HEIGHT = 600;

// ─────────────────────────────────────────────────────────────
//  Cube geometry  (unchanged from Lab 3)
// ─────────────────────────────────────────────────────────────
static std::pair<std::vector<VertexPNU>, std::vector<unsigned int>> makeCube()
{
    std::vector<VertexPNU> verts = {
        {{ -0.5f, -0.5f,  0.5f }, { 0,0,1 },  { 0,0 }},
        {{  0.5f, -0.5f,  0.5f }, { 0,0,1 },  { 1,0 }},
        {{  0.5f,  0.5f,  0.5f }, { 0,0,1 },  { 1,1 }},
        {{ -0.5f,  0.5f,  0.5f }, { 0,0,1 },  { 0,1 }},
        {{  0.5f, -0.5f, -0.5f }, { 0,0,-1 }, { 0,0 }},
        {{ -0.5f, -0.5f, -0.5f }, { 0,0,-1 }, { 1,0 }},
        {{ -0.5f,  0.5f, -0.5f }, { 0,0,-1 }, { 1,1 }},
        {{  0.5f,  0.5f, -0.5f }, { 0,0,-1 }, { 0,1 }},
        {{ -0.5f, -0.5f, -0.5f }, { -1,0,0 }, { 0,0 }},
        {{ -0.5f, -0.5f,  0.5f }, { -1,0,0 }, { 1,0 }},
        {{ -0.5f,  0.5f,  0.5f }, { -1,0,0 }, { 1,1 }},
        {{ -0.5f,  0.5f, -0.5f }, { -1,0,0 }, { 0,1 }},
        {{  0.5f, -0.5f,  0.5f }, { 1,0,0 },  { 0,0 }},
        {{  0.5f, -0.5f, -0.5f }, { 1,0,0 },  { 1,0 }},
        {{  0.5f,  0.5f, -0.5f }, { 1,0,0 },  { 1,1 }},
        {{  0.5f,  0.5f,  0.5f }, { 1,0,0 },  { 0,1 }},
        {{ -0.5f,  0.5f,  0.5f }, { 0,1,0 },  { 0,0 }},
        {{  0.5f,  0.5f,  0.5f }, { 0,1,0 },  { 1,0 }},
        {{  0.5f,  0.5f, -0.5f }, { 0,1,0 },  { 1,1 }},
        {{ -0.5f,  0.5f, -0.5f }, { 0,1,0 },  { 0,1 }},
        {{ -0.5f, -0.5f, -0.5f }, { 0,-1,0 }, { 0,0 }},
        {{  0.5f, -0.5f, -0.5f }, { 0,-1,0 }, { 1,0 }},
        {{  0.5f, -0.5f,  0.5f }, { 0,-1,0 }, { 1,1 }},
        {{ -0.5f, -0.5f,  0.5f }, { 0,-1,0 }, { 0,1 }},
    };
    std::vector<unsigned int> indices;
    for (unsigned int f = 0; f < 6; ++f)
    {
        unsigned int b = f * 4;
        indices.insert(indices.end(), { b,b+1,b+2, b,b+2,b+3 });
    }
    return { verts, indices };
}

// ─────────────────────────────────────────────────────────────
//  Node / hierarchy  (unchanged from Lab 3)
// ─────────────────────────────────────────────────────────────
struct Node
{
    int       parent        = -1;
    glm::mat4 localFrame    = glm::mat4(1.0f);
    glm::mat4 worldFrame    = glm::mat4(1.0f);
    glm::mat4 drawFromFrame = glm::mat4(1.0f);
    glm::vec3 color         = glm::vec3(1.0f);
};

static void updateWorldFrames(std::vector<Node>& nodes)
{
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        if (nodes[i].parent < 0)
            nodes[i].worldFrame = nodes[i].localFrame;
        else
            nodes[i].worldFrame =
                nodes[nodes[i].parent].worldFrame * nodes[i].localFrame;
    }
}

// ─────────────────────────────────────────────────────────────
//  LinesGL  (unchanged from Lab 3)
// ─────────────────────────────────────────────────────────────
struct LinesGL
{
    GLuint VAO, VBO;
    GLsizei vertexCount;

    LinesGL(float* data, size_t byteSize)
    {
        vertexCount = (GLsizei)(byteSize / (sizeof(float) * 6));
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, byteSize, data, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)(3*sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }
    void Render()
    {
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINES, 0, vertexCount);
        glBindVertexArray(0);
    }
};

static LinesGL makeAxes(float s = 0.7f)
{
    float data[] = {
        0,0,0, 1,0,0,  s,0,0, 1,0,0,
        0,0,0, 0,1,0,  0,s,0, 0,1,0,
        0,0,0, 0,0,1,  0,0,s, 0,0,1
    };
    return LinesGL(data, sizeof(data));
}

// ─────────────────────────────────────────────────────────────
//  DynamicLine  (from Lab 4)
// ─────────────────────────────────────────────────────────────
struct DynamicLine
{
    GLuint VAO, VBO;
    DynamicLine()
    {
        float empty[12] = {};
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)(3*sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }
    void Update(const glm::vec3& a, const glm::vec3& b, const glm::vec3& col)
    {
        float d[] = {
            a.x,a.y,a.z, col.x,col.y,col.z,
            b.x,b.y,b.z, col.x,col.y,col.z
        };
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(d), d);
    }
    void Render()
    {
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINES, 0, 2);
        glBindVertexArray(0);
    }
};

// ─────────────────────────────────────────────────────────────
//  Math helpers  (from Lab 4, unchanged)
// ─────────────────────────────────────────────────────────────
static float clampf(float v, float lo, float hi)
{
    return std::max(lo, std::min(hi, v));
}
static glm::vec3 getTranslation(const glm::mat4& m) { return glm::vec3(m[3]); }

static glm::vec3 projectOntoPlane(const glm::vec3& v, const glm::vec3& axis)
{
    glm::vec3 ax = glm::normalize(axis);
    return v - glm::dot(v, ax) * ax;
}
static float signedAngleAroundAxis(const glm::vec3& a, const glm::vec3& b, const glm::vec3& axis)
{
    glm::vec3 aa = glm::normalize(a), bb = glm::normalize(b), ax = glm::normalize(axis);
    float cosang = glm::clamp(glm::dot(aa, bb), -1.0f, 1.0f);
    float ang    = std::acos(cosang);
    if (glm::dot(ax, glm::cross(aa, bb)) < 0.0f) ang = -ang;
    return ang;
}

// ─────────────────────────────────────────────────────────────
//  One-shot key helper  (from Lab 4, unchanged)
// ─────────────────────────────────────────────────────────────
static bool justPressed(GLFWwindow* w, int key, int& prev)
{
    int cur = glfwGetKey(w, key);
    bool p  = (cur == GLFW_PRESS && prev == GLFW_RELEASE);
    prev    = cur;
    return p;
}

// ─────────────────────────────────────────────────────────────
//  Solver mode enum  [NEW Lab 5]
// ─────────────────────────────────────────────────────────────
enum SolverMode { SOLVER_CCD = 0, SOLVER_JACT, SOLVER_DLS };

// ─────────────────────────────────────────────────────────────
//  main
// ─────────────────────────────────────────────────────────────
int main()
{
    Window mainWindow(WIDTH, HEIGHT, 3, 3);
    if (mainWindow.initialise() != 0) { std::cerr << "Window init failed\n"; return 1; }

    GLFWwindow* w = mainWindow.getWindow();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // ── Shaders (same Lab 3 shaders) ─────────────────────────
    Shader meshSh, lineSh;
    meshSh.CreateFromFiles("Shaders/Lab3/mesh.vert", "Shaders/Lab3/mesh.frag");
    lineSh.CreateFromFiles("Shaders/Lab3/line.vert", "Shaders/Lab3/line.frag");

    GLuint uModel_m  = meshSh.GetUniformLocation("uModel");
    GLuint uView_m   = meshSh.GetUniformLocation("uView");
    GLuint uProj_m   = meshSh.GetUniformLocation("uProj");
    GLuint uColor_m  = meshSh.GetUniformLocation("uColor");
    GLuint uLightDir = meshSh.GetUniformLocation("uLightDir");
    GLuint uModel_l  = lineSh.GetUniformLocation("uModel");
    GLuint uView_l   = lineSh.GetUniformLocation("uView");
    GLuint uProj_l   = lineSh.GetUniformLocation("uProj");

    // ── Joint angles (same as Lab 4) ─────────────────────────
    float shoulderYaw   = 0.0f;
    float shoulderPitch = 0.0f;
    float elbowBend     = glm::radians(40.0f);
    float wristTwist    = 0.0f;
    float tipBend       = 0.0f;

    const float maxShoulderPitch = glm::radians( 70.0f);
    const float minShoulderPitch = glm::radians(-70.0f);
    const float maxElbowBend     = glm::radians(160.0f);
    const float minElbowBend     = glm::radians(  0.0f);
    const float maxWristTwist    = glm::radians( 90.0f);
    const float minWristTwist    = glm::radians(-90.0f);
    const float maxTipBend       = glm::radians( 90.0f);
    const float minTipBend       = glm::radians(-90.0f);

    const float upperLen = 1.20f;
    const float foreLen  = 0.75f;
    const float handLen  = 0.24f;
    const float tipLen   = 0.40f;

    // ── Nodes (same as Lab 4) ─────────────────────────────────
    std::vector<glm::vec3> cubeScale = {
        {1.20f, 0.12f, 0.80f},
        {0.24f, 1.20f, 0.16f},
        {0.16f, 0.75f, 0.26f},
        {0.48f, 0.24f, 0.22f},
        {0.10f, 0.40f, 0.08f}
    };
    std::vector<Node> nodes(5);
    nodes[0].color = glm::vec3(0.55f, 0.55f, 0.58f);
    nodes[1].color = glm::vec3(0.55f, 0.27f, 0.07f);
    nodes[2].color = glm::vec3(0.18f, 0.45f, 0.80f);
    nodes[3].color = glm::vec3(0.40f, 0.52f, 0.12f);
    nodes[4].color = glm::vec3(0.80f, 0.18f, 0.45f);
    nodes[0].parent=-1; nodes[1].parent=0;
    nodes[2].parent= 1; nodes[3].parent=2; nodes[4].parent=3;

    Mesh cube;
    auto [cubeVerts, cubeIndices] = makeCube();
    cube.CreateMesh(cubeVerts, cubeIndices);

    DynamicLine debugLine;
    bool showAxes = true;

    // ── IK / solver state ─────────────────────────────────────
    bool       ikEnabled   = true;
    SolverMode solverMode  = SOLVER_CCD;   // default: CCD
    glm::vec3  target(0.8f, 1.5f, 0.0f);

    // Animated target [NEW Lab 5]
    bool  animTarget  = false;
    float animTime    = 0.0f;

    // One-shot key state
    int prevT=GLFW_RELEASE, prevR=GLFW_RELEASE, prevX=GLFW_RELEASE;
    int prevP=GLFW_RELEASE;
    int prev1=GLFW_RELEASE, prev2=GLFW_RELEASE, prev3=GLFW_RELEASE;

    // ── rebuildFK (same as Lab 4, untouched) ──────────────────
    auto rebuildFK = [&]()
    {
        nodes[0].localFrame = glm::mat4(1.0f);
        nodes[1].localFrame =
            glm::rotate(glm::mat4(1.0f), shoulderYaw,   glm::vec3(0,1,0)) *
            glm::rotate(glm::mat4(1.0f), shoulderPitch, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0, upperLen/2.0f, 0));
        nodes[2].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0, upperLen/2.0f, 0)) *
            glm::rotate(glm::mat4(1.0f), elbowBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0, foreLen/2.0f, 0));
        nodes[3].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0, foreLen/2.0f, 0)) *
            glm::rotate(glm::mat4(1.0f), wristTwist, glm::vec3(0,1,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0, handLen/2.0f, 0));
        nodes[4].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0, handLen/2.0f, 0)) *
            glm::rotate(glm::mat4(1.0f), tipBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0, tipLen/2.0f, 0));
        updateWorldFrames(nodes);
    };

    // Helper: get end-effector world position
    auto endEffectorPos = [&]() -> glm::vec3 {
        return glm::vec3(nodes[4].worldFrame * glm::vec4(0, tipLen/2.0f, 0, 1));
    };

    // ── Joint descriptor shared by all solvers ────────────────
    // Order matters for Jacobian: DOF 0..3 = wrist, elbow, shoulderPitch, shoulderYaw
    struct JDesc { int node; float* angle; glm::vec3 localAxis; float lo, hi; };
    // CCD uses end→base order; Jacobian uses any consistent order (we use same)
    JDesc chain[] = {
        { 4, &tipBend,       glm::vec3(1,0,0), minTipBend,        maxTipBend        },
        { 3, &wristTwist,    glm::vec3(0,1,0), minWristTwist,     maxWristTwist     },
        { 2, &elbowBend,     glm::vec3(1,0,0), minElbowBend,      maxElbowBend      },
        { 1, &shoulderPitch, glm::vec3(1,0,0), minShoulderPitch,  maxShoulderPitch  },
        { 1, &shoulderYaw,   glm::vec3(0,1,0), -glm::pi<float>(), glm::pi<float>()  },
    };
    constexpr int NDOF = 5;

    // ── CCD solver (from Lab 4, unchanged) ────────────────────
    auto solveCCD = [&]()
    {
        const int   iterations = 10;
        const float threshold  = 0.01f;
        const float gain       = 0.75f;
        const float maxDelta   = glm::radians(12.0f);

        for (int iter = 0; iter < iterations; ++iter)
        {
            glm::vec3 endPos = endEffectorPos();
            if (glm::length(endPos - target) < threshold) break;

            for (int ji = 0; ji < NDOF; ++ji)
            {
                JDesc& jd = chain[ji];
                glm::vec3 jointPos = getTranslation(nodes[jd.node].worldFrame);
                glm::vec3 axisW    = glm::normalize(glm::mat3(nodes[jd.node].worldFrame) * jd.localAxis);
                glm::vec3 pEnd = projectOntoPlane(endPos - jointPos, axisW);
                glm::vec3 pTar = projectOntoPlane(target  - jointPos, axisW);

                if (glm::length(pEnd) > 1e-5f && glm::length(pTar) > 1e-5f)
                {
                    float d = signedAngleAroundAxis(pEnd, pTar, axisW);
                    d = clampf(d * gain, -maxDelta, maxDelta);
                    *jd.angle += d;
                    *jd.angle  = clampf(*jd.angle, jd.lo, jd.hi);
                    rebuildFK();
                    endPos = endEffectorPos();
                }
            }
        }
    };

    // ── Jacobian Transpose solver [NEW Lab 5] ─────────────────
    auto solveJacT = [&]()
    {
        const int   iterations = 10;
        const float threshold  = 0.01f;
        const float alpha      = 0.3f;              // gain – larger → faster but may oscillate
        const float maxStep    = glm::radians(8.0f);

        for (int iter = 0; iter < iterations; ++iter)
        {
            rebuildFK();
            glm::vec3 endPos = endEffectorPos();
            glm::vec3 e      = target - endPos;     // error vector (3D)
            if (glm::length(e) < 0.01f) break;

            // Build Jacobian columns Ji = axis_i × (endPos - jointPos_i)
            // then apply:  dtheta_i = alpha * dot(Ji, e)
            for (int ji = 0; ji < NDOF; ++ji)
            {
                JDesc& jd = chain[ji];
                glm::vec3 jointPos = getTranslation(nodes[jd.node].worldFrame);
                glm::vec3 axisW    = glm::normalize(glm::mat3(nodes[jd.node].worldFrame) * jd.localAxis);

                glm::vec3 Ji = glm::cross(axisW, endPos - jointPos); // Jacobian column i

                float dtheta = alpha * glm::dot(Ji, e);
                dtheta = clampf(dtheta, -maxStep, maxStep);

                *jd.angle += dtheta;
                *jd.angle  = clampf(*jd.angle, jd.lo, jd.hi);
            }
        }
        rebuildFK();
    };

    // ── Jacobian DLS solver [NEW Lab 5] ───────────────────────
    // Δθ = J^T (J J^T + λ²I)^{-1} e
    auto solveDLS = [&]()
    {
        const int   iterations = 10;
        const float threshold  = 0.01f;
        const float lambda     = 0.35f;             // damping – larger → smoother near singularity
        const float gain       = 0.8f;
        const float maxStep    = glm::radians(10.0f);

        for (int iter = 0; iter < iterations; ++iter)
        {
            rebuildFK();
            glm::vec3 endPos = endEffectorPos();
            glm::vec3 e      = target - endPos;
            if (glm::length(e) < 0.01f) break;

            // ── Build Jacobian columns (3-vector each) ────────
            glm::vec3 Jcols[5];
            for (int ji = 0; ji < 5; ++ji)
            {
                JDesc& jd = chain[ji];
                glm::vec3 jointPos = getTranslation(nodes[jd.node].worldFrame);
                glm::vec3 axisW    = glm::normalize(glm::mat3(nodes[jd.node].worldFrame) * jd.localAxis);
                Jcols[ji] = glm::cross(axisW, endPos - jointPos);
            }

            // ── A = J J^T + λ²I  (3×3) ───────────────────────
            // glm stores matrices column-major; A[col][row]
            glm::mat3 A(0.0f);
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c)
                    for (int k = 0; k < NDOF; ++k)
                        A[c][r] += Jcols[k][r] * Jcols[k][c];
            float l2 = lambda * lambda;
            A[0][0] += l2;  A[1][1] += l2;  A[2][2] += l2;

            // ── x = A^{-1} e ──────────────────────────────────
            glm::vec3 x = glm::inverse(A) * e;

            // ── dθ_i = dot(Ji, x), clamp, apply ──────────────
            for (int ji = 0; ji < NDOF; ++ji)
            {
                JDesc& jd = chain[ji];
                float dtheta = glm::dot(Jcols[ji], x);
                dtheta = clampf(gain * dtheta, -maxStep, maxStep);
                *jd.angle += dtheta;
                *jd.angle  = clampf(*jd.angle, jd.lo, jd.hi);
            }
        }
        rebuildFK();
    };

    // ── Timing ────────────────────────────────────────────────
    double lastFrameTime = glfwGetTime();

    // ── Main loop ─────────────────────────────────────────────
    while (!glfwWindowShouldClose(w))
    {
        glfwPollEvents();
        double now = glfwGetTime();
        float  dt  = (float)(now - lastFrameTime);
        lastFrameTime = now;

        // ESC – exit
        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(w, true);

        // 1/2/3 – solver select [NEW Lab 5]
        if (justPressed(w, GLFW_KEY_1, prev1)) solverMode = SOLVER_CCD;
        if (justPressed(w, GLFW_KEY_2, prev2)) solverMode = SOLVER_JACT;
        if (justPressed(w, GLFW_KEY_3, prev3)) solverMode = SOLVER_DLS;

        // T – toggle IK
        if (justPressed(w, GLFW_KEY_T, prevT)) ikEnabled = !ikEnabled;

        // X – toggle axes
        if (justPressed(w, GLFW_KEY_X, prevX)) showAxes = !showAxes;

        // P – toggle animated target [NEW Lab 5]
        if (justPressed(w, GLFW_KEY_P, prevP)) animTarget = !animTarget;

        // R – reset
        if (justPressed(w, GLFW_KEY_R, prevR))
        {
            shoulderYaw = shoulderPitch = wristTwist = tipBend = 0.0f;
            elbowBend   = glm::radians(40.0f);
            target      = glm::vec3(0.8f, 1.5f, 0.0f);
            animTime    = 0.0f;
        }

        // Manual joint control (only when IK off)
        const float speed = 2.0f;
        if (!ikEnabled)
        {
            if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) shoulderYaw   += speed * dt;
            if (glfwGetKey(w, GLFW_KEY_E) == GLFW_PRESS) shoulderYaw   -= speed * dt;
            if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) shoulderPitch += speed * dt;
            if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) shoulderPitch -= speed * dt;
            if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) elbowBend     += speed * dt;
            if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) elbowBend     -= speed * dt;
            if (glfwGetKey(w, GLFW_KEY_Z) == GLFW_PRESS) wristTwist    += speed * dt;
            if (glfwGetKey(w, GLFW_KEY_C) == GLFW_PRESS) tipBend       += speed * dt;
            if (glfwGetKey(w, GLFW_KEY_V) == GLFW_PRESS) tipBend       -= speed * dt;
            shoulderPitch = clampf(shoulderPitch, minShoulderPitch, maxShoulderPitch);
            elbowBend     = clampf(elbowBend,     minElbowBend,     maxElbowBend);
            wristTwist    = clampf(wristTwist,    minWristTwist,    maxWristTwist);
            tipBend       = clampf(tipBend,        minTipBend,       maxTipBend);
        }

        // Animated target [NEW Lab 5]
        if (animTarget)
        {
            animTime += dt;
            target.x  =  1.0f * std::sin(animTime * 0.8f);
            target.y  =  1.2f + 0.5f * std::cos(animTime * 0.6f);
            target.z  =  0.8f * std::sin(animTime * 0.5f);
        }
        else
        {
            // Manual target movement (I J K L U O)
            const float ms = 1.2f;
            if (glfwGetKey(w, GLFW_KEY_J) == GLFW_PRESS) target.x -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_L) == GLFW_PRESS) target.x += ms * dt;
            if (glfwGetKey(w, GLFW_KEY_I) == GLFW_PRESS) target.y += ms * dt;
            if (glfwGetKey(w, GLFW_KEY_K) == GLFW_PRESS) target.y -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_U) == GLFW_PRESS) target.z -= ms * dt;
            if (glfwGetKey(w, GLFW_KEY_O) == GLFW_PRESS) target.z += ms * dt;
        }
        target.x = clampf(target.x, -2.0f, 2.0f);
        target.y = clampf(target.y,  0.2f, 2.5f);
        target.z = clampf(target.z, -2.0f, 2.0f);

        // ── Run selected IK solver ────────────────────────────
        if (ikEnabled)
        {
            switch (solverMode)
            {
                case SOLVER_CCD:  solveCCD();  break;
                case SOLVER_JACT: solveJacT(); break;
                case SOLVER_DLS:  solveDLS();  break;
            }
        }
        else
        {
            rebuildFK();
        }

        // ── Compute error for window title [NEW Lab 5] ────────
        float err = glm::length(endEffectorPos() - target);

        const char* solverName =
            solverMode == SOLVER_CCD  ? "CCD" :
            solverMode == SOLVER_JACT ? "Jacobian Transpose" : "Jacobian DLS";

        char title[256];
        std::snprintf(title, sizeof(title),
            "Lab 5 | Solver: %s | IK: %s | Anim: %s | Err: %.4f  "
            "[1=CCD 2=JacT 3=DLS | T=IK P=Anim X=Axes R=Reset ESC=Exit]",
            solverName,
            ikEnabled  ? "ON"  : "OFF",
            animTarget ? "ON"  : "OFF",
            err);
        glfwSetWindowTitle(w, title);

        // ── Render ────────────────────────────────────────────
        glClearColor(0.12f, 0.12f, 0.16f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = glm::lookAt(
            glm::vec3(2.0f, 2.0f, 4.0f),
            glm::vec3(0.0f, 0.5f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(
            glm::radians(45.0f), (float)WIDTH/(float)HEIGHT, 0.1f, 100.0f);

        // Arm segments
        meshSh.UseShader();
        glUniformMatrix4fv(uView_m, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProj_m, 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3f(uLightDir, 0.5f, 1.0f, 0.5f);
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            glm::mat4 model = glm::scale(nodes[i].worldFrame * nodes[i].drawFromFrame, cubeScale[i]);
            glUniformMatrix4fv(uModel_m, 1, GL_FALSE, glm::value_ptr(model));
            glUniform3f(uColor_m, nodes[i].color.x, nodes[i].color.y, nodes[i].color.z);
            cube.RenderMesh();
        }

        // Target marker – magenta cube
        {
            glm::mat4 targetM =
                glm::translate(glm::mat4(1.0f), target) *
                glm::scale    (glm::mat4(1.0f), glm::vec3(0.18f));
            glUniformMatrix4fv(uModel_m, 1, GL_FALSE, glm::value_ptr(targetM));
            glUniform3f(uColor_m, 1.0f, 0.1f, 0.9f);
            cube.RenderMesh();
        }

        // Debug line: end-effector → target (yellow)
        {
            lineSh.UseShader();
            glUniformMatrix4fv(uView_l, 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(uProj_l, 1, GL_FALSE, glm::value_ptr(proj));
            glm::mat4 id(1.0f);
            glUniformMatrix4fv(uModel_l, 1, GL_FALSE, glm::value_ptr(id));
            debugLine.Update(endEffectorPos(), target, glm::vec3(1.0f, 1.0f, 0.0f));
            glLineWidth(2.0f);
            debugLine.Render();
        }

        // Joint axes
        if (showAxes)
        {
            lineSh.UseShader();
            glUniformMatrix4fv(uView_l, 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(uProj_l, 1, GL_FALSE, glm::value_ptr(proj));
            for (size_t i = 0; i < nodes.size(); ++i)
            {
                glm::mat4 model = nodes[i].worldFrame * nodes[i].drawFromFrame;
                glUniformMatrix4fv(uModel_l, 1, GL_FALSE, glm::value_ptr(model));
                makeAxes().Render();
            }
        }

        glBindVertexArray(0);
        glUseProgram(0);
        glfwSwapBuffers(w);
    }

    return 0;
}