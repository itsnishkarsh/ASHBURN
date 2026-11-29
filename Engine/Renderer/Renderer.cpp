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

        m_WhiteTexture.CreateWhite();

        if (!m_CrateTexture.LoadFromFile("Assets/Textures/crate.jpg"))
        {
            return false;
        }

        if (!m_FloorTexture.LoadFromFile("Assets/Textures/floor.png"))
        {
            return false;
        }

        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));
        m_GroundMesh = Mesh::CreatePlane(16.0f, glm::vec3(1.0f));
        m_TeapotMesh = Mesh::LoadFromOBJ("Assets/Models/teapot.obj", glm::vec3(1.0f));
        m_LightOrbMesh = Mesh::CreateCube(glm::vec3(1.0f));

        // --- Build Initial Dojo Arena Scene ---
        Entity& floor = m_Scene.CreateEntity("DojoFloor");
        floor.EntityTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
        floor.EntityMesh = &m_GroundMesh;
        floor.EntityTexture = &m_FloorTexture;
        floor.TintColor = glm::vec3(0.85f, 0.85f, 0.85f);

        // Fighter 1 (Left - Shadow Silhouette)
        Entity& fighter1 = m_Scene.CreateEntity("Fighter1");
        fighter1.EntityTransform.Position = glm::vec3(-1.6f, -0.1f, 0.0f);
        fighter1.EntityTransform.Scale = glm::vec3(0.7f, 1.8f, 0.5f);
        fighter1.EntityMesh = &m_CubeMesh;
        fighter1.EntityTexture = &m_WhiteTexture;
        fighter1.TintColor = glm::vec3(0.12f, 0.12f, 0.15f);

        // Fighter 2 (Right - Crimson Shadow Opponent)
        Entity& fighter2 = m_Scene.CreateEntity("Fighter2");
        fighter2.EntityTransform.Position = glm::vec3(1.6f, -0.1f, 0.0f);
        fighter2.EntityTransform.Scale = glm::vec3(0.7f, 1.8f, 0.5f);
        fighter2.EntityMesh = &m_CubeMesh;
        fighter2.EntityTexture = &m_WhiteTexture;
        fighter2.TintColor = glm::vec3(0.28f, 0.08f, 0.08f);

        // Background Dojo Shrine Prop
        Entity& shrineProp = m_Scene.CreateEntity("ShrineTeapot");
        shrineProp.EntityTransform.Position = glm::vec3(0.0f, -1.0f, -3.5f);
        shrineProp.EntityTransform.Scale = glm::vec3(0.45f);
        shrineProp.EntityMesh = &m_TeapotMesh;
        shrineProp.EntityTexture = &m_WhiteTexture;
        shrineProp.TintColor = glm::vec3(0.82f, 0.65f, 0.35f);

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
        // Warm sunset dojo backdrop so dark shadow silhouettes stand out sharply
        glClearColor(0.55f, 0.32f, 0.20f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Draw(const Camera& camera)
    {
        if (!m_Initialized)
        {
            return;
        }

        float timeSeconds = static_cast<float>(SDL_GetTicks()) * 0.001f;

        // Subtle idle breathing animation on both fighters
        if (Entity* f1 = m_Scene.FindEntity("Fighter1"))
        {
            f1->EntityTransform.Scale.y = 1.8f + std::sin(timeSeconds * 4.0f) * 0.04f;
        }
        if (Entity* f2 = m_Scene.FindEntity("Fighter2"))
        {
            f2->EntityTransform.Scale.y = 1.8f + std::cos(timeSeconds * 4.0f) * 0.04f;
        }

        // Backlight positioned behind the fighters to create rim lighting
        glm::vec3 lightPos(0.0f, 2.8f, -2.5f);
        glm::vec3 lightColor(1.0f, 0.88f, 0.72f);

        glm::mat4 view = camera.GetViewMatrix();
        glm::mat4 projection = camera.GetProjectionMatrix(m_AspectRatio);

        m_LitShader.Bind();
        m_LitShader.SetInt("uDiffuseMap", 0);
        m_LitShader.SetMat4("uView", view);
        m_LitShader.SetMat4("uProjection", projection);
        m_LitShader.SetVec3("uLightPos", lightPos);
        m_LitShader.SetVec3("uLightColor", lightColor);
        m_LitShader.SetVec3("uViewPos", camera.GetPosition());

        for (const Entity& entity : m_Scene.GetEntities())
        {
            if (!entity.Visible || entity.EntityMesh == nullptr)
            {
                continue;
            }

            if (entity.EntityTexture != nullptr)
            {
                entity.EntityTexture->Bind(0);
            }
            else
            {
                m_WhiteTexture.Bind(0);
            }

            m_LitShader.SetVec3("uTintColor", entity.TintColor);
            m_LitShader.SetMat4("uModel", entity.EntityTransform.GetModelMatrix());
            entity.EntityMesh->Draw();
        }

        // Light source visual indicator
        m_LightOrbShader.Bind();
        m_LightOrbShader.SetMat4("uView", view);
        m_LightOrbShader.SetMat4("uProjection", projection);
        m_LightOrbShader.SetVec3("uLightColor", lightColor);

        Transform orbTransform;
        orbTransform.Position = lightPos;
        orbTransform.Scale = glm::vec3(0.25f);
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
        m_WhiteTexture.Destroy();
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