#include "Renderer/Renderer.h"

#include <glad/gl.h>
#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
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

        glEnable(GL_DEPTH_TEST);

        if (!m_LitShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/basic.frag"))
        {
            return false;
        }

        if (!m_SilhouetteShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/silhouette.frag"))
        {
            return false;
        }

        if (!m_SkinnedShader.LoadFromFiles("Assets/Shaders/skinned.vert", "Assets/Shaders/silhouette.frag"))
        {
            return false;
        }

        if (!m_Hud.Initialize())
        {
            return false;
        }

        if (!m_SpriteRenderer.Initialize())
        {
            return false;
        }

        auto loadAnyExt = [](Texture& tex, const std::string& basePath) -> bool {
            if (tex.LoadFromFile(basePath + ".jpg"))  return true;
            if (tex.LoadFromFile(basePath + ".jpeg")) return true;
            if (tex.LoadFromFile(basePath + ".png"))  return true;
            std::cerr << "[Renderer] Could not find texture: " << basePath << " (.jpg/.jpeg/.png)\n";
            return false;
        };

        m_HasKurukshetraBg  = loadAnyExt(m_KurukshetraBg,  "Assets/Textures/Arenas/kurukshetra_bg");
        m_HasArjunaPortrait = loadAnyExt(m_ArjunaPortrait, "Assets/Textures/UI/arjuna_portrait");
        m_HasKarnaPortrait  = loadAnyExt(m_KarnaPortrait,  "Assets/Textures/UI/karna_portrait");

        // Load Mixamo FBX Base + Combat Clips
        if (m_ArjunaSkinned.LoadFromFBX("Assets/Models/Characters/arjuna_idle.fbx", "idle"))
        {
            m_ArjunaSkinned.LoadAnimationClip("walk_fwd", "Assets/Models/Characters/arjuna_walk_fwd.fbx");
            m_ArjunaSkinned.LoadAnimationClip("walk_bwd", "Assets/Models/Characters/arjuna_walk_bwd.fbx");
            m_ArjunaSkinned.LoadAnimationClip("attack",   "Assets/Models/Characters/arjuna_attack.fbx");
            m_ArjunaSkinned.LoadAnimationClip("kick",     "Assets/Models/Characters/arjuna_kick.fbx");
            m_ArjunaSkinned.LoadAnimationClip("block",    "Assets/Models/Characters/arjuna_block.fbx");
        }

        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));
        m_ArjunaBladeMesh = Mesh::CreateSword(1.08f, glm::vec3(1.0f));
        m_KarnaBladeMesh = Mesh::CreateSword(1.20f, glm::vec3(1.0f));

        SetChapter(ArenaChapter::Chapter1_Kurukshetra_Karna);

        m_LastFrameTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        m_Initialized = true;
        return true;
    }

    void Renderer::SetChapter(ArenaChapter chapter)
    {
        m_CurrentChapter = chapter;
        ResetDuel();
    }

    void Renderer::ResetDuel()
    {
        // Y = -1.36f plants both Mixamo boots flush on the black Kurukshetra ground strip
        m_Arjuna.Initialize(
            "Arjuna",
            CharacterArchetype::Arjuna,
            glm::vec3(-1.55f, -1.36f, 0.0f),
            1,
            glm::vec3(0.28f, 0.78f, 1.0f),
            glm::vec3(0.35f, 0.88f, 1.0f));
        m_Arjuna.EquipWeapon(&m_ArjunaBladeMesh, 1.08f, 1.35f);

        m_Opponent.Initialize(
            "Karna",
            CharacterArchetype::RivalWarrior,
            glm::vec3(1.55f, -1.36f, 0.0f),
            -1,
            glm::vec3(1.0f, 0.72f, 0.22f),
            glm::vec3(1.0f, 0.76f, 0.22f));
        m_Opponent.EquipWeapon(&m_KarnaBladeMesh, 1.20f, 1.45f);

        m_ArjunaAnim = {};
        m_KarnaAnim = {};
        m_AIDecisionTimer = 0.0f;
        m_AIMode = 0;

        m_Particles.clear();
        m_RoundOver = false;
        m_HitStopTimer = 0.0f;
        m_CameraShake = 0.0f;
    }

    void Renderer::UpdateFighterAnimation(const Fighter& fighter, FighterAnimTracker& tracker, float deltaTime)
    {
        if (!m_ArjunaSkinned.IsLoaded()) return;

        std::string desiredClip = "idle";
        bool loop = true;

        switch (fighter.GetState())
        {
        case FighterState::Idle:
            desiredClip = "idle";
            loop = true;
            break;
        case FighterState::MoveForward:
            desiredClip = m_ArjunaSkinned.HasClip("walk_fwd") ? "walk_fwd" : "idle";
            loop = true;
            break;
        case FighterState::MoveBackward:
            desiredClip = m_ArjunaSkinned.HasClip("walk_bwd") ? "walk_bwd" : "idle";
            loop = true;
            break;
        case FighterState::SlashCombo:
        case FighterState::AstralDash:
            desiredClip = m_ArjunaSkinned.HasClip("attack") ? "attack" : "idle";
            loop = false;
            break;
        case FighterState::RoundhouseKick:
            desiredClip = m_ArjunaSkinned.HasClip("kick") ? "kick" : "idle";
            loop = false;
            break;
        case FighterState::Block:
            desiredClip = m_ArjunaSkinned.HasClip("block") ? "block" : "idle";
            loop = true;
            break;
        case FighterState::HitStun:
            desiredClip = "idle";
            loop = true;
            break;
        }

        if (desiredClip != tracker.CurrentClip)
        {
            tracker.PrevClip = tracker.CurrentClip;
            tracker.PrevTime = tracker.CurrentTime;
            tracker.PrevLoop = tracker.CurrentLoop;

            tracker.CurrentClip = desiredClip;
            tracker.CurrentTime = 0.0f;
            tracker.CurrentLoop = loop;
            tracker.BlendTimer = 0.0f;
        }

        tracker.CurrentTime += deltaTime;
        tracker.PrevTime += deltaTime;
        tracker.BlendTimer = std::min(tracker.BlendDuration, tracker.BlendTimer + deltaTime);

        float alpha = (tracker.BlendDuration > 0.001f) ? (tracker.BlendTimer / tracker.BlendDuration) : 1.0f;

        m_ArjunaSkinned.EvaluateBlendedPose(
            tracker.PrevClip, tracker.PrevTime, tracker.PrevLoop,
            tracker.CurrentClip, tracker.CurrentTime, tracker.CurrentLoop,
            alpha,
            tracker.BoneMatrices);
    }

    void Renderer::UpdateKarnaAI(float deltaTime)
    {
        float dist = m_Arjuna.GetPosition().x - m_Opponent.GetPosition().x;
        float absDist = std::abs(dist);
        float dirToPlayer = (dist >= 0.0f) ? 1.0f : -1.0f;

        m_AIDecisionTimer -= deltaTime;

        // Reactive defense: if Arjuna attacks within strike range, Karna sometimes blocks
        bool playerAttacking = (m_Arjuna.GetState() == FighterState::SlashCombo ||
                                m_Arjuna.GetState() == FighterState::RoundhouseKick ||
                                m_Arjuna.GetState() == FighterState::AstralDash);

        if (playerAttacking && absDist < 2.1f && m_AIMode != 3)
        {
            if ((std::rand() % 100) < 45)
            {
                m_AIMode = 3; // Guard
                m_AIDecisionTimer = 0.45f;
            }
        }

        if (m_AIDecisionTimer <= 0.0f)
        {
            int roll = std::rand() % 100;
            if (absDist > 2.8f)
            {
                // Far away: mostly close distance, occasionally hold ground
                m_AIMode = (roll < 75) ? 1 : 0;
                m_AIDecisionTimer = 0.45f + (std::rand() % 40) * 0.01f;
            }
            else if (absDist < 1.35f)
            {
                // Very close: attack, kick, or step back to create space
                if (roll < 38)
                {
                    m_Opponent.SetBlocking(false);
                    m_Opponent.TriggerPunch();
                    m_AIMode = 0;
                    m_AIDecisionTimer = 0.55f;
                }
                else if (roll < 68)
                {
                    m_Opponent.SetBlocking(false);
                    m_Opponent.TriggerKick();
                    m_AIMode = 0;
                    m_AIDecisionTimer = 0.60f;
                }
                else
                {
                    m_AIMode = 2; // Step back
                    m_AIDecisionTimer = 0.40f;
                }
            }
            else
            {
                // Mid-range footsies: hold, advance, retreat, or strike
                if (roll < 30)      m_AIMode = 0; // Hold & read
                else if (roll < 60) m_AIMode = 1; // Advance
                else if (roll < 80) m_AIMode = 2; // Space back
                else
                {
                    m_Opponent.SetBlocking(false);
                    m_Opponent.TriggerKick();
                    m_AIMode = 0;
                }
                m_AIDecisionTimer = 0.40f + (std::rand() % 45) * 0.01f;
            }
        }

        if (m_AIMode == 3)
        {
            m_Opponent.SetBlocking(true);
            m_Opponent.Move(0.0f, deltaTime);
        }
        else
        {
            m_Opponent.SetBlocking(false);
            if (m_AIMode == 1)      m_Opponent.Move(dirToPlayer * 0.65f, deltaTime);
            else if (m_AIMode == 2) m_Opponent.Move(-dirToPlayer * 0.55f, deltaTime);
            else                    m_Opponent.Move(0.0f, deltaTime);
        }
    }

    void Renderer::SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float rx = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 5.5f;
            float ry = (static_cast<float>(std::rand() % 200) / 100.0f - 0.3f) * 5.5f;
            float rz = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 2.0f;
            float life = 0.22f + (static_cast<float>(std::rand() % 100) / 400.0f);
            m_Particles.push_back({ origin, glm::vec3(rx, ry, rz), color, life, life, 0.05f });
        }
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
        glClearColor(0.92f, 0.68f, 0.32f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Update(float deltaTime)
    {
        const bool* keys = SDL_GetKeyboardState(nullptr);

        if (m_CameraShake > 0.0f)
        {
            m_CameraShake = std::max(0.0f, m_CameraShake - deltaTime * 2.6f);
        }

        for (size_t i = 0; i < m_Particles.size();)
        {
            m_Particles[i].Pos += m_Particles[i].Vel * deltaTime;
            m_Particles[i].Vel.y -= 6.5f * deltaTime;
            m_Particles[i].Life -= deltaTime;
            if (m_Particles[i].Life <= 0.0f)
            {
                m_Particles[i] = m_Particles.back();
                m_Particles.pop_back();
            }
            else
            {
                ++i;
            }
        }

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

        m_Arjuna.SetBlocking(keys[SDL_SCANCODE_L]);
        m_Arjuna.Move(moveDir, deltaTime);

        if (keys[SDL_SCANCODE_J]) m_Arjuna.TriggerPunch();
        if (keys[SDL_SCANCODE_K]) m_Arjuna.TriggerKick();
        if (keys[SDL_SCANCODE_I]) m_Arjuna.TriggerAstralDash();

        UpdateKarnaAI(deltaTime);

        m_Arjuna.Update(deltaTime, timeSeconds, m_Opponent.GetPosition().x);
        m_Opponent.Update(deltaTime, timeSeconds, m_Arjuna.GetPosition().x);

        UpdateFighterAnimation(m_Arjuna, m_ArjunaAnim, deltaTime);
        UpdateFighterAnimation(m_Opponent, m_KarnaAnim, deltaTime);

        if (m_Arjuna.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Arjuna.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Opponent.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < m_Arjuna.GetStrikeRadius())
            {
                m_Arjuna.MarkAttackLanded();
                bool isAstral = (m_Arjuna.GetState() == FighterState::AstralDash);
                float comboBonus = (m_Arjuna.GetComboStep() == 3) ? 6.0f : 0.0f;
                float damage = isAstral ? 25.0f : ((m_Arjuna.GetState() == FighterState::RoundhouseKick) ? 15.0f : (10.0f + comboBonus));
                m_Opponent.TakeHit(damage, static_cast<float>(m_Arjuna.GetFacing()));
                if (!isAstral) m_Arjuna.GainEnergy(18.0f);
                m_HitStopTimer = isAstral ? 0.07f : 0.038f;
                m_CameraShake = isAstral ? 0.28f : 0.14f;
                SpawnHitSparks(strikePos, glm::vec3(0.55f, 0.95f, 1.0f), isAstral ? 22 : 14);
            }
        }

        if (m_Opponent.IsStrikeActive())
        {
            glm::vec3 strikePos = m_Opponent.GetActiveStrikeWorldPos();
            glm::vec3 targetCenter = m_Arjuna.GetPosition() + glm::vec3(0.0f, 1.0f, 0.0f);
            if (glm::distance(strikePos, targetCenter) < m_Opponent.GetStrikeRadius())
            {
                m_Opponent.MarkAttackLanded();
                float damage = (m_Opponent.GetState() == FighterState::RoundhouseKick) ? 14.0f : 9.0f;
                m_Arjuna.TakeHit(damage, static_cast<float>(m_Opponent.GetFacing()));
                m_HitStopTimer = 0.038f;
                m_CameraShake = 0.14f;
                SpawnHitSparks(strikePos, glm::vec3(1.0f, 0.92f, 0.55f), 14);
            }
        }

        if (m_Arjuna.GetHealth() <= 0.0f || m_Opponent.GetHealth() <= 0.0f)
        {
            m_RoundOver = true;
            std::cout << (m_Arjuna.GetHealth() > 0.0f
                ? "[ASHBURN - KURUKSHETRA] ARJUNA PREVAILS! Press R to duel again.\n"
                : "[ASHBURN - KURUKSHETRA] KARNA PREVAILS! Press R to duel again.\n");
        }
    }

    void Renderer::DrawChapterBackdrop()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        float tSec = static_cast<float>(SDL_GetTicks()) * 0.001f;

        if (m_HasKurukshetraBg)
        {
            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            m_SpriteRenderer.DrawTexture(m_KurukshetraBg, 0.0f, 0.0f, w, h);
            m_SpriteRenderer.End();

            m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
            float groundY = h * 0.86f;
            for (int i = 0; i < 18; ++i)
            {
                float driftX = std::fmod((i * 113.0f + tSec * (16.0f + (i % 4) * 5.0f)), w);
                float riseY = groundY - std::fmod((i * 59.0f + tSec * (12.0f + (i % 3) * 4.0f)), groundY * 0.85f);
                float sz = 2.5f + (i % 3) * 1.5f;
                m_Hud.DrawRect(driftX, riseY, sz, sz, glm::vec4(1.0f, 0.90f, 0.48f, 0.65f));
            }
            m_Hud.End();
        }
        else
        {
            m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
            DrawFallbackKurukshetraBackdrop(w, h, tSec);
            m_Hud.End();
        }
    }

    void Renderer::DrawFallbackKurukshetraBackdrop(float w, float h, float tSec)
    {
        float groundY = h * 0.84f;
        m_Hud.DrawRect(0.0f, 0.0f, w, groundY, glm::vec4(0.92f, 0.72f, 0.36f, 1.0f));
        m_Hud.DrawRect(0.0f, groundY, w, h - groundY, glm::vec4(0.01f, 0.01f, 0.012f, 1.0f));
        (void)tSec;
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

        DrawChapterBackdrop();

        // Keep camera framed cleanly on the arena with gentle dynamic zoom
        float midX = glm::clamp((m_Arjuna.GetPosition().x + m_Opponent.GetPosition().x) * 0.5f, -2.2f, 2.2f);
        float separation = std::abs(m_Arjuna.GetPosition().x - m_Opponent.GetPosition().x);
        float camZ = glm::clamp(4.6f + separation * 0.52f, 4.9f, 7.8f);

        float shakeX = std::sin(currentTime * 68.0f) * m_CameraShake;
        float shakeY = std::cos(currentTime * 54.0f) * m_CameraShake * 0.7f;

        glm::vec3 camPos(midX + shakeX, -0.02f + shakeY, camZ);
        glm::vec3 camTarget(midX, -0.02f, 0.0f);
        glm::mat4 view = glm::lookAt(camPos, camTarget, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(38.0f), m_AspectRatio, 0.1f, 100.0f);

        if (m_ArjunaSkinned.IsLoaded())
        {
            m_SkinnedShader.Bind();
            m_SkinnedShader.SetMat4("uView", view);
            m_SkinnedShader.SetMat4("uProjection", projection);
            m_SkinnedShader.SetVec3("uViewPos", camPos);
            m_SkinnedShader.SetVec3("uBodyColor", glm::vec3(0.01f, 0.01f, 0.012f));
            m_SkinnedShader.SetFloat("uEmissiveMix", 0.0f);

            // Arjuna (independent animation pose)
            glm::mat4 arjunaModel = glm::translate(glm::mat4(1.0f), m_Arjuna.GetPosition());
            arjunaModel = glm::rotate(arjunaModel, glm::radians(90.0f * static_cast<float>(m_Arjuna.GetFacing())), glm::vec3(0.0f, 1.0f, 0.0f));
            m_SkinnedShader.SetMat4("uModel", arjunaModel);
            m_ArjunaSkinned.Draw(m_SkinnedShader, m_ArjunaAnim.BoneMatrices);

            // Karna (independent animation pose)
            glm::mat4 karnaModel = glm::translate(glm::mat4(1.0f), m_Opponent.GetPosition());
            karnaModel = glm::rotate(karnaModel, glm::radians(90.0f * static_cast<float>(m_Opponent.GetFacing())), glm::vec3(0.0f, 1.0f, 0.0f));
            m_SkinnedShader.SetMat4("uModel", karnaModel);
            m_ArjunaSkinned.Draw(m_SkinnedShader, m_KarnaAnim.BoneMatrices);
        }

        // Render impact sparks
        m_SilhouetteShader.Bind();
        m_SilhouetteShader.SetMat4("uView", view);
        m_SilhouetteShader.SetMat4("uProjection", projection);
        m_SilhouetteShader.SetVec3("uViewPos", camPos);
        m_SilhouetteShader.SetFloat("uEmissiveMix", 1.0f);

        for (const auto& p : m_Particles)
        {
            float alpha = glm::clamp(p.Life / p.MaxLife, 0.0f, 1.0f);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), p.Pos);
            m = glm::scale(m, glm::vec3(p.Size * alpha));
            m_SilhouetteShader.SetVec3("uEmissiveColor", p.Color);
            m_SilhouetteShader.SetMat4("uModel", m);
            m_CubeMesh.Draw();
        }

        DrawDuelHUD();
    }

    void Renderer::DrawDuelHUD()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float margin = 28.0f;
        float medallionSize = 88.0f;
        float barStart = margin + medallionSize - 6.0f;
        float barWidth = (w * 0.5f) - barStart - 46.0f;
        float barHeight = 14.0f;
        float topY = 38.0f;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        float p1Ratio = m_Arjuna.GetHealth() / m_Arjuna.GetMaxHealth();
        m_Hud.DrawRect(barStart - 2.0f, topY - 2.0f, barWidth + 4.0f, barHeight + 4.0f, glm::vec4(0.18f, 0.08f, 0.04f, 0.92f));
        m_Hud.DrawRect(barStart, topY, barWidth * p1Ratio, barHeight, glm::vec4(0.95f, 0.34f, 0.06f, 1.0f));

        for (int i = 0; i < 3; ++i)
        {
            float threshold = (i + 1) * 33.0f;
            bool filled = m_Arjuna.GetAstraEnergy() >= threshold;
            glm::vec4 pipCol = filled ? glm::vec4(0.16f, 0.07f, 0.04f, 1.0f) : glm::vec4(0.45f, 0.32f, 0.16f, 0.45f);
            m_Hud.DrawRect(barStart + 10.0f + i * 26.0f, topY + 20.0f, 20.0f, 8.0f, pipCol);
        }

        float rightMedX = w - margin - medallionSize;
        float rightBarEnd = rightMedX + 6.0f;
        float rightBarStart = rightBarEnd - barWidth;
        float p2Ratio = m_Opponent.GetHealth() / m_Opponent.GetMaxHealth();
        float p2FillWidth = barWidth * p2Ratio;
        m_Hud.DrawRect(rightBarStart - 2.0f, topY - 2.0f, barWidth + 4.0f, barHeight + 4.0f, glm::vec4(0.18f, 0.08f, 0.04f, 0.92f));
        m_Hud.DrawRect(rightBarStart + (barWidth - p2FillWidth), topY, p2FillWidth, barHeight, glm::vec4(0.95f, 0.34f, 0.06f, 1.0f));

        m_Hud.DrawRect((w * 0.5f) - 20.0f, 28.0f, 40.0f, 40.0f, glm::vec4(0.45f, 0.52f, 0.42f, 0.95f));
        m_Hud.DrawRect((w * 0.5f) - 7.0f, 38.0f, 4.0f, 20.0f, glm::vec4(0.15f, 0.18f, 0.14f, 1.0f));
        m_Hud.DrawRect((w * 0.5f) + 3.0f, 38.0f, 4.0f, 20.0f, glm::vec4(0.15f, 0.18f, 0.14f, 1.0f));

        m_Hud.End();

        m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
        glm::vec4 bronzeRing(0.32f, 0.14f, 0.08f, 1.0f);
        if (m_HasArjunaPortrait)
        {
            m_SpriteRenderer.DrawCircularPortrait(m_ArjunaPortrait, margin, 14.0f, medallionSize, bronzeRing);
        }
        if (m_HasKarnaPortrait)
        {
            m_SpriteRenderer.DrawCircularPortrait(m_KarnaPortrait, rightMedX, 14.0f, medallionSize, bronzeRing);
        }
        m_SpriteRenderer.End();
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
        m_SpriteRenderer.Shutdown();
        m_KurukshetraBg.Destroy();
        m_ArjunaPortrait.Destroy();
        m_KarnaPortrait.Destroy();

        m_ArjunaSkinned.Destroy();
        m_SkinnedShader.Destroy();

        m_ArjunaBladeMesh.Destroy();
        m_KarnaBladeMesh.Destroy();
        m_CubeMesh.Destroy();

        m_LitShader.Destroy();
        m_SilhouetteShader.Destroy();

        m_Initialized = false;
    }
}