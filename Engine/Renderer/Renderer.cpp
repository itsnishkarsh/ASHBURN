#include "Renderer/Renderer.h"

#include <glad/gl.h>
#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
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

        if (!m_Hud.Initialize())
        {
            return false;
        }

        m_WhiteTexture.CreateWhite();

        if (!m_FloorTexture.LoadFromFile("Assets/Textures/floor.png"))
        {
            return false;
        }

        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));
        m_GroundMesh = Mesh::CreatePlane(22.0f, glm::vec3(1.0f));
        m_LightOrbMesh = Mesh::CreateCube(glm::vec3(1.0f));

        BuildGothicArena();
        ResetDuel();

        m_LastFrameTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        m_Initialized = true;
        return true;
    }

    void Renderer::BuildGothicArena()
    {
        Entity& floor = m_Scene.CreateEntity("ArenaFloor");
        floor.EntityTransform.Position = glm::vec3(0.0f, -1.0f, 0.0f);
        floor.EntityMesh = &m_GroundMesh;
        floor.EntityTexture = &m_FloorTexture;
        floor.TintColor = glm::vec3(0.28f, 0.28f, 0.34f);

        float pillarX[] = { -5.5f, -2.8f, 0.0f, 2.8f, 5.5f };
        for (int i = 0; i < 5; ++i)
        {
            Entity& pillar = m_Scene.CreateEntity("Monolith_" + std::to_string(i));
            pillar.EntityTransform.Position = glm::vec3(pillarX[i], 1.5f, -4.5f);
            pillar.EntityTransform.Scale = glm::vec3(0.65f, 5.5f, 0.65f);
            pillar.EntityMesh = &m_CubeMesh;
            pillar.EntityTexture = &m_WhiteTexture;
            pillar.TintColor = glm::vec3(0.14f, 0.14f, 0.18f);
        }
    }

    void Renderer::ResetDuel()
    {
        m_Witness.Initialize("The Witness", glm::vec3(-1.6f, -1.0f, 0.0f), 1, glm::vec3(0.10f, 0.10f, 0.13f));
        m_Vaelis.Initialize("Commander Vaelis", glm::vec3(1.6f, -1.0f, 0.0f), -1, glm::vec3(0.32f, 0.08f, 0.10f));
        m_RoundOver = false;
        m_HitStopTimer = 0.0f;
    }

    void Renderer::OnResize(int width, int height)
    {
        if (width <= 0 || height <= 0)
        {
            return;
        }

        m_ScreenWidth = width;
        m_ScreenHeight = height;
        glViewport(0, 0, width, height);
        m_AspectRatio = static_cast<float>(width) / static_cast<float>(height);
    }

    void Renderer::BeginFrame()
    {
        glClearColor(0.16f, 0.11f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Update(float deltaTime)
    {
        const bool* keys = SDL_GetKeyboardState(nullptr);

        if (keys[SDL_SCANCODE_R])
        {
            ResetDuel();
            return;
        }

        if (m_RoundOver)
        {
            return;
        }

        if (m_HitStopTimer > 0.0f)
        {
            m_HitStopTimer = std::max(0.0f, m_HitStopTimer - deltaTime);
            return;
        }

        float timeSeconds = static_cast<float>(SDL_GetTicks()) * 0.001f;

        float moveDir = 0.0f;
        if (keys[SDL_SCANCODE_LEFT])  moveDir -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) moveDir += 1.0f;

        m_Witness.SetBlocking(keys[SDL_SCANCODE_L]);
        m_Witness.Move(moveDir, deltaTime);

        if (keys[SDL_SCANCODE_J]) m_Witness.TriggerPunch();
        if (keys[SDL_SCANCODE_K]) m_Witness.TriggerKick();
        if (keys[SDL_SCANCODE_I]) m_Witness.TriggerRemnantEcho();

        m_AITimer += deltaTime;
        float dist = m_Witness.GetPosition().x - m_Vaelis.GetPosition().x;
        float absDist = std::abs(dist);

        if (absDist > 1.40f)
        {
            m_Vaelis.Move((dist > 0.0f) ? 0.72f : -0.72f, deltaTime);
        }
        else
        {
            m_Vaelis.Move(0.0f, deltaTime);
            if (m_AITimer >= 1.45f)
            {
                m_AITimer = 0.0f;
                int pattern = static_cast<int>(timeSeconds * 10.0f) % 3;
                if (pattern == 0)      m_Vaelis.TriggerPunch();
                else if (pattern == 1) m_Vaelis.TriggerKick();
                else                   m_Vaelis.SetBlocking(true);
            }
            else if (m_AITimer > 0.55f)
            {
                m_Vaelis.SetBlocking(false);
            }
        }

        m_Witness.Update(deltaTime, timeSeconds, m_Vaelis.GetPosition().x);
        m_Vaelis.Update(deltaTime, timeSeconds, m_Witness.GetPosition().x);

        if (m_Witness.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Witness.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Vaelis.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < 0.90f)
            {
                m_Witness.MarkAttackLanded();
                bool isRemnant = (m_Witness.GetState() == FighterState::RemnantEcho);
                float damage = isRemnant ? 24.0f : ((m_Witness.GetState() == FighterState::Kick) ? 14.0f : 9.0f);
                m_Vaelis.TakeHit(damage, static_cast<float>(m_Witness.GetFacing()));
                if (!isRemnant) m_Witness.GainRemnant(18.0f);
                m_HitStopTimer = isRemnant ? 0.065f : 0.035f;
            }
        }

        if (m_Vaelis.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Vaelis.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Witness.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < 0.90f)
            {
                m_Vaelis.MarkAttackLanded();
                float damage = (m_Vaelis.GetState() == FighterState::Kick) ? 13.0f : 8.0f;
                m_Witness.TakeHit(damage, static_cast<float>(m_Vaelis.GetFacing()));
                m_HitStopTimer = 0.035f;
            }
        }

        if (m_Witness.GetHealth() <= 0.0f || m_Vaelis.GetHealth() <= 0.0f)
        {
            m_RoundOver = true;
            std::cout << (m_Witness.GetHealth() > 0.0f
                ? "[ASHBURN] THE WITNESS PREVAILS! Press R to duel again.\n"
                : "[ASHBURN] COMMANDER VAELIS PREVAILS! Press R to duel again.\n");
        }
    }

    void Renderer::Draw(const Camera& /*camera*/)
    {
        if (!m_Initialized)
        {
            return;
        }

        float currentTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        float deltaTime = glm::clamp(currentTime - m_LastFrameTime, 0.0001f, 0.05f);
        m_LastFrameTime = currentTime;

        Update(deltaTime);

        float midX = (m_Witness.GetPosition().x + m_Vaelis.GetPosition().x) * 0.5f;
        float separation = std::abs(m_Witness.GetPosition().x - m_Vaelis.GetPosition().x);
        float camZ = glm::clamp(4.2f + separation * 0.65f, 4.5f, 8.2f);

        glm::vec3 camPos(midX, 0.65f, camZ);
        glm::vec3 camTarget(midX, 0.35f, 0.0f);
        glm::mat4 view = glm::lookAt(camPos, camTarget, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), m_AspectRatio, 0.1f, 100.0f);

        glm::vec3 lightPos(midX, 3.0f, -3.2f);
        glm::vec3 lightColor(1.0f, 0.82f, 0.58f);

        m_LitShader.Bind();
        m_LitShader.SetInt("uDiffuseMap", 0);
        m_LitShader.SetMat4("uView", view);
        m_LitShader.SetMat4("uProjection", projection);
        m_LitShader.SetVec3("uLightPos", lightPos);
        m_LitShader.SetVec3("uLightColor", lightColor);
        m_LitShader.SetVec3("uViewPos", camPos);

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

        m_Witness.Draw(m_LitShader, m_CubeMesh, m_WhiteTexture);
        m_Vaelis.Draw(m_LitShader, m_CubeMesh, m_WhiteTexture);

        m_LightOrbShader.Bind();
        m_LightOrbShader.SetMat4("uView", view);
        m_LightOrbShader.SetMat4("uProjection", projection);
        m_LightOrbShader.SetVec3("uLightColor", lightColor);

        Transform orbTransform;
        orbTransform.Position = lightPos;
        orbTransform.Scale = glm::vec3(0.45f);
        m_LightOrbShader.SetMat4("uModel", orbTransform.GetModelMatrix());
        m_LightOrbMesh.Draw();

        DrawDuelHUD();
    }

    void Renderer::DrawDuelHUD()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float margin = 48.0f;
        float barWidth = (w * 0.5f) - margin - 40.0f;
        float barHeight = 20.0f;
        float topY = 32.0f;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        float p1Ratio = m_Witness.GetHealth() / m_Witness.GetMaxHealth();
        m_Hud.DrawRect(margin - 3.0f, topY - 3.0f, barWidth + 6.0f, barHeight + 6.0f, glm::vec4(0.05f, 0.05f, 0.07f, 0.85f));
        m_Hud.DrawRect(margin, topY, barWidth * p1Ratio, barHeight, glm::vec4(0.85f, 0.72f, 0.36f, 1.0f));

        float remRatio = m_Witness.GetRemnantEnergy() / m_Witness.GetMaxRemnantEnergy();
        glm::vec4 remColor = (m_Witness.GetRemnantEnergy() >= 50.0f)
            ? glm::vec4(0.35f, 0.85f, 0.95f, 1.0f)
            : glm::vec4(0.22f, 0.48f, 0.58f, 0.9f);
        m_Hud.DrawRect(margin - 2.0f, topY + 26.0f, barWidth * 0.65f + 4.0f, 10.0f, glm::vec4(0.05f, 0.05f, 0.07f, 0.85f));
        m_Hud.DrawRect(margin, topY + 28.0f, (barWidth * 0.65f) * remRatio, 6.0f, remColor);

        float rightX = w - margin - barWidth;
        float p2Ratio = m_Vaelis.GetHealth() / m_Vaelis.GetMaxHealth();
        float p2FillWidth = barWidth * p2Ratio;
        m_Hud.DrawRect(rightX - 3.0f, topY - 3.0f, barWidth + 6.0f, barHeight + 6.0f, glm::vec4(0.05f, 0.05f, 0.07f, 0.85f));
        m_Hud.DrawRect(rightX + (barWidth - p2FillWidth), topY, p2FillWidth, barHeight, glm::vec4(0.76f, 0.16f, 0.20f, 1.0f));

        m_Hud.DrawRect((w * 0.5f) - 14.0f, topY - 2.0f, 28.0f, 28.0f, glm::vec4(0.85f, 0.68f, 0.32f, 0.9f));

        m_Hud.End();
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

        m_Hud.Shutdown();
        m_WhiteTexture.Destroy();
        m_FloorTexture.Destroy();
        m_CubeMesh.Destroy();
        m_GroundMesh.Destroy();
        m_LightOrbMesh.Destroy();
        m_LitShader.Destroy();
        m_LightOrbShader.Destroy();

        m_Initialized = false;
    }
}