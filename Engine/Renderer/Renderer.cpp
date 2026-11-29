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

        // --- Arena Environment Entities ---
        Entity& floor = m_Scene.CreateEntity("DojoFloor");
        floor.EntityTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
        floor.EntityMesh = &m_GroundMesh;
        floor.EntityTexture = &m_FloorTexture;
        floor.TintColor = glm::vec3(0.85f, 0.85f, 0.85f);

        Entity& shrineProp = m_Scene.CreateEntity("ShrineTeapot");
        shrineProp.EntityTransform.Position = glm::vec3(0.0f, -1.0f, -3.5f);
        shrineProp.EntityTransform.Scale = glm::vec3(0.45f);
        shrineProp.EntityMesh = &m_TeapotMesh;
        shrineProp.EntityTexture = &m_WhiteTexture;
        shrineProp.TintColor = glm::vec3(0.82f, 0.65f, 0.35f);

        // --- Initialize Articulated Fighters ---
        m_Player.Initialize("Player", glm::vec3(-1.5f, -1.0f, 0.0f), 1, glm::vec3(0.11f, 0.11f, 0.14f));
        m_Opponent.Initialize("Opponent", glm::vec3(1.5f, -1.0f, 0.0f), -1, glm::vec3(0.28f, 0.07f, 0.08f));

        m_LastFrameTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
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
        glClearColor(0.55f, 0.32f, 0.20f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Update(float deltaTime)
    {
        float timeSeconds = static_cast<float>(SDL_GetTicks()) * 0.001f;

        // Read direct keyboard controls for Player combat (Arrow keys + J / K / L)
        const bool* keys = SDL_GetKeyboardState(nullptr);
        float moveDir = 0.0f;
        if (keys[SDL_SCANCODE_LEFT])  moveDir -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) moveDir += 1.0f;

        m_Player.SetBlocking(keys[SDL_SCANCODE_L]);
        m_Player.Move(moveDir, deltaTime);

        if (keys[SDL_SCANCODE_J]) m_Player.TriggerPunch();
        if (keys[SDL_SCANCODE_K]) m_Player.TriggerKick();

        // Simple sparring AI for Opponent (advances into range and alternates strikes)
        m_AITimer += deltaTime;
        float dist = m_Player.GetPosition().x - m_Opponent.GetPosition().x;
        float absDist = std::abs(dist);

        if (absDist > 1.35f)
        {
            m_Opponent.Move((dist > 0.0f) ? 0.65f : -0.65f, deltaTime);
        }
        else
        {
            m_Opponent.Move(0.0f, deltaTime);
            if (m_AITimer >= 1.6f)
            {
                m_AITimer = 0.0f;
                if (static_cast<int>(timeSeconds) % 2 == 0)
                {
                    m_Opponent.TriggerPunch();
                }
                else
                {
                    m_Opponent.TriggerKick();
                }
            }
        }

        m_Player.Update(deltaTime, timeSeconds, m_Opponent.GetPosition().x);
        m_Opponent.Update(deltaTime, timeSeconds, m_Player.GetPosition().x);

        // --- Hitbox Detection ---
        if (m_Player.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Player.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Opponent.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < 0.85f)
            {
                m_Player.MarkAttackLanded();
                float damage = (m_Player.GetState() == FighterState::Kick) ? 14.0f : 9.0f;
                m_Opponent.TakeHit(damage, static_cast<float>(m_Player.GetFacing()));
                std::cout << "[Combat] Player hit Opponent! Opponent HP: " << m_Opponent.GetHealth() << "\n";
            }
        }

        if (m_Opponent.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Opponent.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Player.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < 0.85f)
            {
                m_Opponent.MarkAttackLanded();
                float damage = (m_Opponent.GetState() == FighterState::Kick) ? 14.0f : 9.0f;
                m_Player.TakeHit(damage, static_cast<float>(m_Opponent.GetFacing()));
                std::cout << "[Combat] Opponent hit Player! Player HP: " << m_Player.GetHealth() << "\n";
            }
        }
    }

    void Renderer::Draw(const Camera& camera)
    {
        if (!m_Initialized)
        {
            return;
        }

        float currentTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        float deltaTime = glm::clamp(currentTime - m_LastFrameTime, 0.0001f, 0.05f);
        m_LastFrameTime = currentTime;

        Update(deltaTime);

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

        // 1. Draw static arena entities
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

        // 2. Draw articulated fighters
        m_Player.Draw(m_LitShader, m_CubeMesh, m_WhiteTexture);
        m_Opponent.Draw(m_LitShader, m_CubeMesh, m_WhiteTexture);

        // 3. Draw backlight orb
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