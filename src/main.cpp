#undef GLFW_DLL
#include <iostream>
#include <vector>
#include <cmath>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Libs/Window.h"
#include "Libs/Shader.h"
#include "Libs/Mesh.h"

static const GLint WIDTH = 800, HEIGHT = 600;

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

    // Two triangles per face, 6 faces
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
    int parent = -1;
    glm::mat4 localFrame = glm::mat4(1.0f);
    glm::mat4 worldFrame = glm::mat4(1.0f);
    glm::mat4 drawFromFrame = glm::mat4(1.0f);
    glm::vec3 color = glm::vec3(1.0f);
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
        vertexCount = byteSize / (sizeof(float) * 6); // 6 floats per vertex (pos + color)

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);

        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, byteSize, data, GL_STATIC_DRAW);

        // aPos
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        // aColor
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
    }

    void Render()
    {
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINES, 0, vertexCount);
    }
};

static LinesGL makeAxes(float s=0.7f)
{
    // aPos and aColor
    float data[] = {
        0,0,0, 1,0,0, s,0,0, 1,0,0,
        0,0,0, 0,1,0, 0,s,0, 0,1,0,
        0,0,0, 0,0,1, 0,0,s, 0,0,1
    };
    
    return LinesGL(data, sizeof(data));
}

int main()
{
    Window mainWindow(WIDTH, HEIGHT, 3, 3);
    if (mainWindow.initialise() != 0)
    {
        std::cerr << "Failed to initialize window.\n";
        return 1;
    }

    GLFWwindow *w = mainWindow.getWindow();
    glfwSetWindowTitle(w, "Lab 3 - Hierarchical Modelling");
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // PBR shader
    Shader meshSh;
    meshSh.CreateFromFiles("Shaders/Lab3/mesh.vert", "Shaders/Lab3/mesh.frag");
    
    Shader lineSh;
    lineSh.CreateFromFiles("Shaders/Lab3/line.vert", "Shaders/Lab3/line.frag");

    GLuint uModel_m = meshSh.GetUniformLocation("uModel");
    GLuint uView_m = meshSh.GetUniformLocation("uView");
    GLuint uProj_m = meshSh.GetUniformLocation("uProj");
    GLuint uColor_m = meshSh.GetUniformLocation("uColor");
    GLuint uLightDir = meshSh.GetUniformLocation("uLightDir");

    GLuint uModel_l = lineSh.GetUniformLocation("uModel");
    GLuint uView_l = lineSh.GetUniformLocation("uView");
    GLuint uProj_l = lineSh.GetUniformLocation("uProj");

    float shoulderYaw = 0.0f;
    float shoulderPitch = 0.0f;
    float elbowBend = glm::radians(40.0f);
    float wristTwist = 0.0f;
    float tipBend = 0.0f;

    float speed = 2.0f;

    float maxShoulderPitch = glm::radians(50.0f);
    float minShoulderPitch = glm::radians(-50.0f);
    
    float maxElbowBend = glm::radians(150.0f);
    float minElbowBend = glm::radians(0.0f);

    float maxWristTwist = glm::radians(90.0f);
    float minWristTwist = glm::radians(-90.0f);

    float maxTipBend = glm::radians(90.0f);
    float minTipBend = glm::radians(-90.0f);

    auto clamp = [](float val, float minVal, float maxVal)
    {
        return std::max(minVal, std::min(maxVal, val));
    };

    std::vector<Node> nodes(5);
    std::vector<glm::vec3> cubeScale = {
        {1.20f, 0.12f, 0.80f}, // base
        {0.24f, 1.20f, 0.16f}, // upper arm
        {0.16f, 0.75f, 0.26f}, // forearm
        {0.48f, 0.24f, 0.22f}, // hand/wrist 
        {0.10f, 0.40f, 0.08f}  // tip
    };

    nodes[0].color = glm::vec3(0.55f, 0.55f, 0.58f);
    nodes[1].color = glm::vec3(0.55f, 0.27f, 0.07f);
    nodes[2].color = glm::vec3(0.18f, 0.45f, 0.80f);
    nodes[3].color = glm::vec3(0.40f, 0.52f, 0.12f);
    nodes[4].color = glm::vec3(0.80f, 0.18f, 0.45f);

    nodes[0].parent = -1; // base
    nodes[1].parent = 0;  // upper arm
    nodes[2].parent = 1;  // forearm
    nodes[3].parent = 2;  // hand/wrist
    nodes[4].parent = 3;  // tip

    Mesh cube;
    auto [cubeVerts, cubeIndices] = makeCube();
    cube.CreateMesh(cubeVerts, cubeIndices);
    
    auto rebuildFK = [&]()
    {
        float upperLen = 1.20f;
        float foreLen  = 0.75f;
        float handLen = 0.24f;
        float tipLen  = 0.40f;

        // Base
        nodes[0].localFrame = glm::mat4(1.0f);
        
        // Upper arm frame
        nodes[1].localFrame =
            glm::rotate(glm::mat4(1.0f), shoulderYaw, glm::vec3(0,1,0)) *
            glm::rotate(glm::mat4(1.0f), shoulderPitch, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, upperLen / 2, 0.0f));

        // Elbow — pivot at the top of the upper arm
        nodes[2].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, upperLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), elbowBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, foreLen / 2.0f, 0.0f));

        // Wrist — pivot at top of forearm
        nodes[3].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, foreLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), wristTwist, glm::vec3(0,1,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, handLen / 2.0f, 0.0f));

        // Tip — pivot at top of hand
        nodes[4].localFrame =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, handLen / 2.0f, 0.0f)) *
            glm::rotate(glm::mat4(1.0f), tipBend, glm::vec3(1,0,0)) *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, tipLen / 2.0f, 0.0f));

        updateWorldFrames(nodes);
    };

    double currentFrameTime, dt;
    double lastFrameTime = glfwGetTime();

    while (!glfwWindowShouldClose(w))
    {
        glfwPollEvents();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Time frame
        currentFrameTime = glfwGetTime();
        dt = currentFrameTime - lastFrameTime;
        lastFrameTime = currentFrameTime;
    
        // Shoulder yaw (left/right)
        if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) shoulderYaw += speed * dt;
        if (glfwGetKey(w, GLFW_KEY_E) == GLFW_PRESS) shoulderYaw -= speed * dt;
        // Shoulder pitch (forward/back)
        if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) shoulderPitch += speed * dt;
        if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) shoulderPitch -= speed * dt;
        // Elbow bend
        if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) elbowBend += speed * dt;
        if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) elbowBend -= speed * dt;
        // Wrist twist
        if (glfwGetKey(w, GLFW_KEY_Z) == GLFW_PRESS) wristTwist += speed * dt;
        if (glfwGetKey(w, GLFW_KEY_X) == GLFW_PRESS) wristTwist -= speed * dt;
        // Tip bend
        if (glfwGetKey(w, GLFW_KEY_C) == GLFW_PRESS) tipBend += speed * dt;
        if (glfwGetKey(w, GLFW_KEY_V) == GLFW_PRESS) tipBend -= speed * dt;

        shoulderPitch = clamp(shoulderPitch, minShoulderPitch, maxShoulderPitch);
        elbowBend = clamp(elbowBend, minElbowBend, maxElbowBend);
        wristTwist = clamp(wristTwist, minWristTwist, maxWristTwist);
        tipBend = clamp(tipBend, minTipBend, maxTipBend);

        rebuildFK();

        // Camera / projection
        glm::mat4 view = glm::lookAt(
            glm::vec3(2.0f, 2.0f, 4.0f),
            glm::vec3(0.0f, 0.5f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f)
        );
        glm::mat4 proj = glm::perspective(
            glm::radians(45.0f),
            (float)WIDTH / (float)HEIGHT,
            0.1f, 100.0f
        );

        meshSh.UseShader();
        glUniformMatrix4fv(uView_m,  1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProj_m,  1, GL_FALSE, glm::value_ptr(proj));

        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const Node& n = nodes[i];
            glm::mat4 model = glm::scale(n.worldFrame * n.drawFromFrame, cubeScale[i]);
            glUniformMatrix4fv(uModel_m, 1, GL_FALSE, glm::value_ptr(model));
            glUniform3f(uLightDir, 0.5f, 1.0f, 0.5f);
            glUniform3f(uColor_m, n.color.x, n.color.y, n.color.z);
            cube.RenderMesh();
        }

        lineSh.UseShader();
        glUniformMatrix4fv(uView_l, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProj_l, 1, GL_FALSE, glm::value_ptr(proj));
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const Node& n = nodes[i];
            glm::mat4 model = n.worldFrame * n.drawFromFrame;
            glUniformMatrix4fv(uModel_l, 1, GL_FALSE, glm::value_ptr(model));

            makeAxes().Render();
        }

        glBindVertexArray(0);
        glUseProgram(0);
        glfwSwapBuffers(w);
    }

    return 0;
}