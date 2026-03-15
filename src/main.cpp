#undef GLFW_DLL
#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>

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
        // Front  (+Z)
        {{ -0.5f, -0.5f,  0.5f }, { 0,0,1 }, { 0,0 }},
        {{  0.5f, -0.5f,  0.5f }, { 0,0,1 }, { 1,0 }},
        {{  0.5f,  0.5f,  0.5f }, { 0,0,1 }, { 1,1 }},
        {{ -0.5f,  0.5f,  0.5f }, { 0,0,1 }, { 0,1 }},
        // Back   (-Z)
        {{  0.5f, -0.5f, -0.5f }, { 0,0,-1 }, { 0,0 }},
        {{ -0.5f, -0.5f, -0.5f }, { 0,0,-1 }, { 1,0 }},
        {{ -0.5f,  0.5f, -0.5f }, { 0,0,-1 }, { 1,1 }},
        {{  0.5f,  0.5f, -0.5f }, { 0,0,-1 }, { 0,1 }},
        // Left   (-X)
        {{ -0.5f, -0.5f, -0.5f }, { -1,0,0 }, { 0,0 }},
        {{ -0.5f, -0.5f,  0.5f }, { -1,0,0 }, { 1,0 }},
        {{ -0.5f,  0.5f,  0.5f }, { -1,0,0 }, { 1,1 }},
        {{ -0.5f,  0.5f, -0.5f }, { -1,0,0 }, { 0,1 }},
        // Right  (+X)
        {{  0.5f, -0.5f,  0.5f }, { 1,0,0 }, { 0,0 }},
        {{  0.5f, -0.5f, -0.5f }, { 1,0,0 }, { 1,0 }},
        {{  0.5f,  0.5f, -0.5f }, { 1,0,0 }, { 1,1 }},
        {{  0.5f,  0.5f,  0.5f }, { 1,0,0 }, { 0,1 }},
        // Top    (+Y)
        {{ -0.5f,  0.5f,  0.5f }, { 0,1,0 }, { 0,0 }},
        {{  0.5f,  0.5f,  0.5f }, { 0,1,0 }, { 1,0 }},
        {{  0.5f,  0.5f, -0.5f }, { 0,1,0 }, { 1,1 }},
        {{ -0.5f,  0.5f, -0.5f }, { 0,1,0 }, { 0,1 }},
        // Bottom (-Y)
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
                nodes[nodes[i].parent].worldFrame *
                nodes[i].localFrame;
    }
}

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
//  Dynamic debug line  [NEW for Lab 4]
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
//  CCD math helpers  [NEW for Lab 4]
// ─────────────────────────────────────────────────────────────
static float clampf(float v, float lo, float hi)
{
    return std::max(lo, std::min(hi, v));
}

static glm::vec3 getTranslation(const glm::mat4& m)
{
    return glm::vec3(m[3]);
}

static glm::vec3 projectOntoPlane(const glm::vec3& v, const glm::vec3& axis)
{
    glm::vec3 ax = glm::normalize(axis);
    return v - glm::dot(v, ax) * ax;
}

static float signedAngleAroundAxis(const glm::vec3& a,
                                   const glm::vec3& b,
                                   const glm::vec3& axis)
{
    glm::vec3 aa = glm::normalize(a);
    glm::vec3 bb = glm::normalize(b);
    glm::vec3 ax = glm::normalize(axis);
    float cosang = glm::clamp(glm::dot(aa, bb), -1.0f, 1.0f);
    float ang    = std::acos(cosang);
    float s      = glm::dot(ax, glm::cross(aa, bb));
    if (s < 0.0f) ang = -ang;
    return ang;
}

// ─────────────────────────────────────────────────────────────
//  One-shot key helper  [NEW for Lab 4]
// ─────────────────────────────────────────────────────────────
static bool pressedOnce(GLFWwindow* w, int key, int& prev)
{
    int cur = glfwGetKey(w, key);
    bool p  = (cur == GLFW_PRESS && prev == GLFW_RELEASE);
    prev    = cur;
    return p;
}

// ─────────────────────────────────────────────────────────────
//  main
// ─────────────────────────────────────────────────────────────
int main()
{
    Window mainWindow(WIDTH, HEIGHT, 3, 3);
    if (mainWindow.initialise() != 0)
    {
        std::cerr << "Failed to initialize window.\n";
        return 1;
    }

    GLFWwindow* w = mainWindow.getWindow();
    glfwSetWindowTitle(w, "Lab 4 - CCD IK");
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // ── Shaders (same as Lab 3) ───────────────────────────────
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

    // ── Joint angles ─────────────────────────────────────────
    float shoulderYaw   = 0.0f;
    float shoulderPitch = 0.0f;
    float elbowBend     = glm::radians(40.0f);
    float wristTwist    = 0.0f;
    float tipBend       = 0.0f;

    // Joint limits
    const float maxShoulderPitch = glm::radians( 70.0f);
    const float minShoulderPitch = glm::radians(-70.0f);
    const float maxElbowBend     = glm::radians(160.0f);
    const float minElbowBend     = glm::radians(  0.0f);
    const float maxWristTwist    = glm::radians( 90.0f);
    const float minWristTwist    = glm::radians(-90.0f);
    const float maxTipBend       = glm::radians( 90.0f);
    const float minTipBend       = glm::radians(-90.0f);

    // ── Segment lengths (must match rebuildFK offsets) ────────
    const float upperLen = 1.20f;
    const float foreLen  = 0.75f;
    const float handLen  = 0.24f;
    const float tipLen   = 0.40f;

    // ── Nodes ─────────────────────────────────────────────────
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

    nodes[0].parent = -1;
    nodes[1].parent =  0;
    nodes[2].parent =  1;
    nodes[3].parent =  2;
    nodes[4].parent =  3;

    // ── Mesh ──────────────────────────────────────────────────
    Mesh cube;
    auto [cubeVerts, cubeIndices] = makeCube();
    cube.CreateMesh(cubeVerts, cubeIndices);

    // ── Debug helpers [NEW] ───────────────────────────────────
    DynamicLine debugLine;
    bool showAxes = true;

    // ── IK state [NEW] ────────────────────────────────────────
    bool      ikEnabled = true;
    glm::vec3 target(0.8f, 1.5f, 0.0f);

    int prevT = GLFW_RELEASE, prevR = GLFW_RELEASE, prevX = GLFW_RELEASE;

    // ── rebuildFK (same as Lab 3, untouched) ──────────────────
    auto rebuildFK = [&]()
    {
        nodes[0].localFrame = glm::mat4(1.0f);

        nodes[1].localFrame =
            glm::rotate(glm::mat4(1.0f), shoulderYaw,   glm::vec3(0,1,0)) *
            glm::rotate(glm::mat4(1.0f), shoulderPitch, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, upperLen / 2.0f, 0.0f));

        nodes[2].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, upperLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), elbowBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, foreLen / 2.0f, 0.0f));

        nodes[3].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, foreLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), wristTwist, glm::vec3(0,1,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, handLen / 2.0f, 0.0f));

        nodes[4].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, handLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), tipBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, tipLen / 2.0f, 0.0f));

        updateWorldFrames(nodes);
    };

    // ── CCD solver [NEW] ──────────────────────────────────────
    // Chain ordered end → base: tip, wrist, elbow, shoulder-pitch, shoulder-yaw
    auto solveCCD = [&]()
    {
        struct JDesc { int node; float* angle; glm::vec3 localAxis; float lo, hi; };
        JDesc chain[] = {
            { 4, &tipBend,       glm::vec3(1, 0, 0), minTipBend,       maxTipBend       },
            { 3, &wristTwist,    glm::vec3(0, 1, 0), minWristTwist,    maxWristTwist    },
            { 2, &elbowBend,     glm::vec3(1, 0, 0), minElbowBend,     maxElbowBend     },
            { 1, &shoulderPitch, glm::vec3(1, 0, 0), minShoulderPitch, maxShoulderPitch },
            { 1, &shoulderYaw,   glm::vec3(0, 1, 0), -glm::pi<float>(), glm::pi<float>() },
        };
        const int   numJoints  = 5;
        const int   iterations = 10;
        const float threshold  = 0.01f;
        const float gain       = 0.75f;
        const float maxDelta   = glm::radians(12.0f);

        // End-effector = tip of the tip segment
        auto endEffectorPos = [&]() -> glm::vec3 {
            return glm::vec3(
                nodes[4].worldFrame * glm::vec4(0.0f, tipLen / 2.0f, 0.0f, 1.0f));
        };

        for (int iter = 0; iter < iterations; ++iter)
        {
            glm::vec3 endPos = endEffectorPos();
            if (glm::length(endPos - target) < threshold) break;

            for (int ji = 0; ji < numJoints; ++ji)
            {
                JDesc& jd = chain[ji];

                glm::vec3 jointPos = getTranslation(nodes[jd.node].worldFrame);
                glm::vec3 axisW    = glm::normalize(
                    glm::mat3(nodes[jd.node].worldFrame) * jd.localAxis);

                glm::vec3 vEnd = endPos - jointPos;
                glm::vec3 vTar = target  - jointPos;
                glm::vec3 pEnd = projectOntoPlane(vEnd, axisW);
                glm::vec3 pTar = projectOntoPlane(vTar, axisW);

                if (glm::length(pEnd) > 1e-5f && glm::length(pTar) > 1e-5f)
                {
                    float d = signedAngleAroundAxis(pEnd, pTar, axisW);
                    d = clampf(d * gain, -maxDelta, maxDelta);

                    *jd.angle += d;
                    *jd.angle  = clampf(*jd.angle, jd.lo, jd.hi);

                    // Rebuild so next joint sees updated world frames
                    rebuildFK();
                    endPos = endEffectorPos();
                }
            }
        }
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

        // T – toggle IK  [NEW]
        if (pressedOnce(w, GLFW_KEY_T, prevT))
            ikEnabled = !ikEnabled;

        // R – reset all angles + target  [NEW]
        if (pressedOnce(w, GLFW_KEY_R, prevR))
        {
            shoulderYaw = shoulderPitch = wristTwist = tipBend = 0.0f;
            elbowBend   = glm::radians(40.0f);
            target      = glm::vec3(0.8f, 1.5f, 0.0f);
        }

        // X – toggle axes  [NEW]
        if (pressedOnce(w, GLFW_KEY_X, prevX))
            showAxes = !showAxes;

        // Manual joint control (only when IK is off)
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

        // Move IK target  (I J K L U O)  [NEW]
        const float moveSpeed = 1.2f;
        if (glfwGetKey(w, GLFW_KEY_J) == GLFW_PRESS) target.x -= moveSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_L) == GLFW_PRESS) target.x += moveSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_I) == GLFW_PRESS) target.y += moveSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_K) == GLFW_PRESS) target.y -= moveSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_U) == GLFW_PRESS) target.z -= moveSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_O) == GLFW_PRESS) target.z += moveSpeed * dt;

        target.x = clampf(target.x, -2.0f,  2.0f);
        target.y = clampf(target.y,  0.2f,  2.5f);
        target.z = clampf(target.z, -2.0f,  2.0f);

        // FK / IK
        if (ikEnabled)
            solveCCD();
        else
            rebuildFK();

        // ── Render ────────────────────────────────────────────
        glClearColor(0.12f, 0.12f, 0.16f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = glm::lookAt(
            glm::vec3(2.0f, 2.0f, 4.0f),
            glm::vec3(0.0f, 0.5f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 proj = glm::perspective(
            glm::radians(45.0f),
            (float)WIDTH / (float)HEIGHT,
            0.1f, 100.0f);

        // Arm segments
        meshSh.UseShader();
        glUniformMatrix4fv(uView_m, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProj_m, 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3f(uLightDir, 0.5f, 1.0f, 0.5f);

        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const Node& n = nodes[i];
            glm::mat4 model = glm::scale(n.worldFrame * n.drawFromFrame, cubeScale[i]);
            glUniformMatrix4fv(uModel_m, 1, GL_FALSE, glm::value_ptr(model));
            glUniform3f(uColor_m, n.color.x, n.color.y, n.color.z);
            cube.RenderMesh();
        }

        // Target marker – magenta cube  [NEW]
        {
            glm::mat4 targetM =
                glm::translate(glm::mat4(1.0f), target) *
                glm::scale    (glm::mat4(1.0f), glm::vec3(0.18f));
            glUniformMatrix4fv(uModel_m, 1, GL_FALSE, glm::value_ptr(targetM));
            glUniform3f(uColor_m, 1.0f, 0.1f, 0.9f);
            cube.RenderMesh();
        }

        // Debug line: end-effector → target  [NEW]
        {
            lineSh.UseShader();
            glUniformMatrix4fv(uView_l, 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(uProj_l, 1, GL_FALSE, glm::value_ptr(proj));
            glm::mat4 id(1.0f);
            glUniformMatrix4fv(uModel_l, 1, GL_FALSE, glm::value_ptr(id));

            glm::vec3 endPos = glm::vec3(
                nodes[4].worldFrame * glm::vec4(0.0f, tipLen / 2.0f, 0.0f, 1.0f));
            debugLine.Update(endPos, target, glm::vec3(1.0f, 1.0f, 0.0f));
            glLineWidth(2.0f);
            debugLine.Render();
        }

        // Joint axes (toggled with X)  [NEW]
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