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

        if (!m_CrateTexture.LoadFromFile("Assets/Textures/crate.jpg"))
        {
            return false;
        }

        if (!m_FloorTexture.LoadFromFile("Assets/Textures/floor.png"))
        {
            return false;
        }

        m_TeapotMesh = Mesh::LoadFromOBJ("Assets/Models/teapot.obj", glm::vec3(0.95f, 0.85f, 0.72f));
        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));
        m_GroundMesh = Mesh::CreatePlane(14.0f, glm::vec3(1.0f));
        m_LightOrbMesh = Mesh::CreateCube(glm::vec3(1.0f));

        // Center-stage pedestal placement (teapot.obj is ~3 units wide, so scale down to 0.45)
        m_TeapotTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
        m_TeapotTransform.Scale = glm::vec3(0.45f);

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

        // 1. Render lit textured scene objects
        m_LitShader.Bind();
        m_LitShader.SetInt("uDiffuseMap", 0);
        m_LitShader.SetMat4("uView", view);
        m_LitShader.SetMat4("uProjection", projection);
        m_LitShader.SetVec3("uLightPos", lightPos);
        m_LitShader.SetVec3("uLightColor", lightColor);
        m_LitShader.SetVec3("uViewPos", camera.GetPosition());

        // Ground plane at Y = -1.0
        m_FloorTexture.Bind(0);
        Transform groundTransform;
        groundTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
        m_LitShader.SetMat4("uModel", groundTransform.GetModelMatrix());
        m_GroundMesh.Draw();

        // Center-stage 3D Teapot mesh
        m_CrateTexture.Bind(0);
        m_TeapotTransform.Rotation.y = timeSeconds * 25.0f;
        m_LitShader.SetMat4("uModel", m_TeapotTransform.GetModelMatrix());
        m_TeapotMesh.Draw();

        // Flanking textured crates
        glm::vec3 cubePositions[] = {
            glm::vec3( 2.4f, -0.5f, -1.5f),
            glm::vec3(-2.4f, -0.5f, -1.5f)
        };

        for (int i = 0; i < 2; ++i)
        {
            Transform crateTransform;
            crateTransform.Position = cubePositions[i];
            crateTransform.Rotation.y = timeSeconds * (30.0f + i * 20.0f);

            m_LitShader.SetMat4("uModel", crateTransform.GetModelMatrix());
            m_CubeMesh.Draw();
        }

        // 2. Render small glowing cube at the light source position
        m_LightOrbShader.Bind();
        m_LightOrbShader.SetMat4("uView", view);
        m_LightOrbShader.SetMat4("uProjection", projection);
        m_LightOrbShader.SetVec3("uLightColor", lightColor);

        Transform orbTransform;
        orbTransform.Position = lightPos;
        orbTransform.Scale = glm::vec3(0.22f);
        m_LightOrbShader.SetMat4("uModel", orbTransform.GetModelMatrix());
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

        m_TeapotMesh.Destroy();
        m_CrateTexture.Destroy();
        m_FloorTexture.Destroy();
        m_CubeMesh.Destroy();
        m_GroundMesh.Destroy();
        m_LightOrbMesh.Destroy();
        m_LitShader.Destroy();
        m_LightOrbShader.Destroy();

        m_Initialized = false;
    }
}