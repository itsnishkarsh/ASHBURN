#include "Renderer/Renderer.h"

#include <glad/gl.h>
#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <iostream>

namespace Ashburn
{
    Renderer::~Renderer()
    {
        Shutdown();
    }

    bool Renderer::Initialize()
    {
        int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
        if (version == 0)
        {
            std::cerr << "[Renderer] Failed to initialize GLAD!\n";
            return false;
        }

        std::cout << "[Renderer] GLAD loaded OpenGL "
                  << GLAD_VERSION_MAJOR(version) << "."
                  << GLAD_VERSION_MINOR(version) << "\n";

        glEnable(GL_DEPTH_TEST);

        if (!m_LitShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/basic.frag"))
        {
            return false;
        }

        if (!m_LightOrbShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/light.frag"))
        {
            return false;
        }

        m_CubeMesh = Mesh::CreateCube(glm::vec3(0.92f, 0.36f, 0.18f));
        m_GroundMesh = Mesh::CreatePlane(14.0f, glm::vec3(0.22f, 0.25f, 0.30f));
        m_LightOrbMesh = Mesh::CreateCube(glm::vec3(1.0f, 1.0f, 1.0f));

        m_Initialized = true;
        return true;
    }

    void Renderer::OnResize(int width, int height)
    {
        if (width <= 0 || height <= 0)
        {
            return;
        }

        glViewport(0, 0, width, height);
        m_AspectRatio = static_cast<float>(width) / static_cast<float>(height);
    }

    void Renderer::BeginFrame()
    {
        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Draw(const Camera& camera)
    {
        if (!m_Initialized)
        {
            return;
        }

        float timeSeconds = static_cast<float>(SDL_GetTicks()) * 0.001f;

        // Orbiting point light
        glm::vec3 lightPos(
            std::cos(timeSeconds * 0.9f) * 3.2f,
            2.2f,
            std::sin(timeSeconds * 0.9f) * 3.2f
        );
        glm::vec3 lightColor(1.0f, 0.96f, 0.90f);

        glm::mat4 view = camera.GetViewMatrix();
        glm::mat4 projection = camera.GetProjectionMatrix(m_AspectRatio);

        // 1. Render lit scene objects
        m_LitShader.Bind();
        m_LitShader.SetMat4("uView", view);
        m_LitShader.SetMat4("uProjection", projection);
        m_LitShader.SetVec3("uLightPos", lightPos);
        m_LitShader.SetVec3("uLightColor", lightColor);
        m_LitShader.SetVec3("uViewPos", camera.GetPosition());

        // Ground plane at Y = -1.0
        glm::mat4 groundModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.0f, 0.0f));
        m_LitShader.SetMat4("uModel", groundModel);
        m_GroundMesh.Draw();

        // Three cubes resting above the floor
        glm::vec3 cubePositions[] = {
            glm::vec3( 0.0f, -0.35f,  0.0f),
            glm::vec3( 2.2f,  0.10f, -2.2f),
            glm::vec3(-2.0f, -0.25f, -1.5f)
        };

        for (int i = 0; i < 3; ++i)
        {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), cubePositions[i]);
            float angle = timeSeconds * glm::radians(30.0f + i * 18.0f);
            model = glm::rotate(model, angle, glm::vec3(0.3f, 1.0f, 0.0f));

            m_LitShader.SetMat4("uModel", model);
            m_CubeMesh.Draw();
        }

        // 2. Render small glowing cube at the light source position
        m_LightOrbShader.Bind();
        m_LightOrbShader.SetMat4("uView", view);
        m_LightOrbShader.SetMat4("uProjection", projection);
        m_LightOrbShader.SetVec3("uLightColor", lightColor);

        glm::mat4 orbModel = glm::translate(glm::mat4(1.0f), lightPos);
        orbModel = glm::scale(orbModel, glm::vec3(0.22f));
        m_LightOrbShader.SetMat4("uModel", orbModel);
        m_LightOrbMesh.Draw();
    }

    void Renderer::EndFrame()
    {
    }

    void Renderer::Shutdown()
    {
        if (!m_Initialized)
        {
            return;
        }

        m_CubeMesh.Destroy();
        m_GroundMesh.Destroy();
        m_LightOrbMesh.Destroy();
        m_LitShader.Destroy();
        m_LightOrbShader.Destroy();

        m_Initialized = false;
    }
}