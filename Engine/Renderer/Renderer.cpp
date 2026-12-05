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
    void CharacterTextures::DestroyAll()
    {
        Head.Destroy();
        Torso.Destroy();
        Coat.Destroy();
        UpperArm.Destroy();
        Forearm.Destroy();
        Thigh.Destroy();
        Calf.Destroy();
        Foot.Destroy();
        Weapon.Destroy();
        Portrait.Destroy();
        HasPortrait = false;
        Set = {};
    }

    Renderer::~Renderer()
    {
        Shutdown();
    }

    void Renderer::InitSpriteQuad()
    {
        float quadVerts[] = {
            0.0f, 0.0f,      0.0f, 0.0f,
            1.0f, 0.0f,      1.0f, 0.0f,
            1.0f, 1.0f,      1.0f, 1.0f,

            0.0f, 0.0f,      0.0f, 0.0f,
            1.0f, 1.0f,      1.0f, 1.0f,
            0.0f, 1.0f,      0.0f, 1.0f
        };

        glGenVertexArrays(1, &m_SpriteQuadVAO);
        glGenBuffers(1, &m_SpriteQuadVBO);

        glBindVertexArray(m_SpriteQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_SpriteQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

        glBindVertexArray(0);
    }

    void Renderer::LoadCharacterSprites(CharacterTextures& outTex, const std::string& folder)
    {
        outTex.Set.SpriteShader = &m_SpriteSilShader;
        outTex.Set.QuadVAO = m_SpriteQuadVAO;

        auto tryLoad = [&](Texture& t, const std::string& file, const Texture*& slot) {
            if (t.LoadFromFile(folder + "/" + file))
            {
                slot = &t;
                std::cout << "[Renderer] Loaded sprite part: " << folder << "/" << file << "\n";
            }
        };

        tryLoad(outTex.Head,   "head.png",   outTex.Set.Head);
        tryLoad(outTex.Torso,  "torso.png",  outTex.Set.Torso);
        tryLoad(outTex.Coat,   "coat.png",   outTex.Set.Coat);
        tryLoad(outTex.Weapon, "weapon.png", outTex.Set.Weapon);
        tryLoad(outTex.Foot,   "foot.png",   outTex.Set.Foot);

        if (outTex.Portrait.LoadFromFile(folder + "/portrait.png") ||
            outTex.Portrait.LoadFromFile(folder + "/portrait.jpg") ||
            outTex.Portrait.LoadFromFile(folder + "/portrait.jpeg"))
        {
            outTex.HasPortrait = true;
            std::cout << "[Renderer] Loaded portrait from: " << folder << "\n";
        }
        else
        {
            outTex.HasPortrait = false;
            std::cerr << "[Renderer] Portrait NOT found in: " << folder << " (checked portrait.png/.jpg/.jpeg)\n";
        }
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
            return false;

        if (!m_SilhouetteShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/silhouette.frag"))
            return false;

        if (!m_SpriteSilShader.LoadFromFiles("Assets/Shaders/sprite_silhouette.vert", "Assets/Shaders/sprite_silhouette.frag"))
            return false;

        if (!m_Hud.Initialize())
            return false;

        if (!m_SpriteRenderer.Initialize())
            return false;

        InitSpriteQuad();

        auto loadAnyExt = [](Texture& tex, const std::string& basePath) -> bool {
            if (tex.LoadFromFile(basePath + ".jpg"))  return true;
            if (tex.LoadFromFile(basePath + ".jpeg")) return true;
            if (tex.LoadFromFile(basePath + ".png"))  return true;
            std::cerr << "[Renderer] Could not find texture: " << basePath << " (.jpg/.jpeg/.png)\n";
            return false;
        };

        m_HasKurukshetraBg = loadAnyExt(m_KurukshetraBg, "Assets/Textures/Arenas/kurukshetra_bg");

        LoadCharacterSprites(m_ArjunaSprites, "Assets/Textures/Characters/Arjuna");
        LoadCharacterSprites(m_KarnaSprites,  "Assets/Textures/Characters/Karna");

        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));

        m_HeadProfileMesh = Mesh::Create2DAnatomyPart({
            { -0.02f, -0.048f,  0.048f },
            {  0.04f, -0.050f,  0.055f },
            {  0.07f, -0.068f,  0.095f },
            {  0.12f, -0.088f,  0.105f },
            {  0.17f, -0.092f,  0.095f },
            {  0.22f, -0.082f,  0.072f },
            {  0.25f, -0.048f,  0.036f }
        });

        m_Torso2DMesh = Mesh::Create2DAnatomyPart({
            {  0.00f, -0.095f,  0.092f },
            {  0.14f, -0.102f,  0.100f },
            {  0.30f, -0.138f,  0.148f },
            {  0.46f, -0.168f,  0.162f },
            {  0.54f, -0.105f,  0.095f },
            {  0.58f, -0.052f,  0.052f }
        });

        m_Dhoti2DMesh = Mesh::Create2DAnatomyPart({
            {  0.04f, -0.095f,  0.095f },
            { -0.12f, -0.125f,  0.115f },
            { -0.32f, -0.145f,  0.095f },
            { -0.48f, -0.090f,  0.025f }
        });

        m_UpperArm2DMesh = Mesh::Create2DAnatomyPart({
            {  0.02f, -0.074f,  0.074f },
            { -0.05f, -0.088f,  0.092f },
            { -0.14f, -0.092f,  0.104f },
            { -0.23f, -0.070f,  0.078f },
            { -0.30f, -0.054f,  0.054f }
        });

        m_Forearm2DMesh = Mesh::Create2DAnatomyPart({
            {  0.01f, -0.056f,  0.058f },
            { -0.07f, -0.072f,  0.082f },
            { -0.16f, -0.058f,  0.066f },
            { -0.24f, -0.038f,  0.042f },
            { -0.28f, -0.050f,  0.058f },
            { -0.34f, -0.042f,  0.046f }
        });

        m_Thigh2DMesh = Mesh::Create2DAnatomyPart({
            {  0.02f, -0.122f,  0.122f },
            { -0.11f, -0.120f,  0.142f },
            { -0.24f, -0.106f,  0.132f },
            { -0.34f, -0.084f,  0.098f },
            { -0.42f, -0.068f,  0.068f }
        });

        m_Calf2DMesh = Mesh::Create2DAnatomyPart({
            {  0.01f, -0.070f,  0.070f },
            { -0.11f, -0.110f,  0.068f },
            { -0.22f, -0.094f,  0.060f },
            { -0.32f, -0.056f,  0.046f },
            { -0.42f, -0.038f,  0.038f }
        });

        m_Foot2DMesh = Mesh::Create2DAnatomyPart({
            {  0.02f, -0.040f,  0.040f },
            { -0.03f, -0.058f,  0.112f },
            { -0.06f, -0.060f,  0.172f }
        });

        m_JointCircleMesh = Mesh::Create2DCircle(1.0f, 16);

        m_ArjunaBladeMesh = Mesh::CreateSword(1.26f, glm::vec3(1.0f));
        m_KarnaBladeMesh  = Mesh::CreateSword(1.34f, glm::vec3(1.0f));

        m_ShadowAnatomy = {
            &m_HeadProfileMesh, &m_Torso2DMesh, &m_Dhoti2DMesh,
            &m_UpperArm2DMesh, &m_Forearm2DMesh, &m_Thigh2DMesh,
            &m_Calf2DMesh, &m_Foot2DMesh, &m_JointCircleMesh, &m_CubeMesh
        };

        SetChapter(ArenaChapter::Chapter1_Kurukshetra_Karna);

        m_LastFrameTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        m_Initialized = true;
        return true;
    }

    void Renderer::SetChapter(ArenaChapter chapter)
    {
        m_CurrentChapter = chapter;
        ResetMatch();
    }

    void Renderer::ResetMatch()
    {
        m_ArjunaWins = 0;
        m_KarnaWins = 0;
        m_CurrentRound = 1;
        m_MatchOver = false;
        m_BloodDrops.clear();
        StartRound();
    }

    void Renderer::StartRound()
    {
        m_Arjuna.Initialize(
            "Arjuna",
            CharacterArchetype::Arjuna,
            glm::vec3(-1.85f, -1.30f, 0.0f),
            1,
            glm::vec3(0.28f, 0.78f, 1.0f),
            glm::vec3(0.35f, 0.88f, 1.0f));
        m_Arjuna.EquipWeapon(&m_ArjunaBladeMesh, 1.26f, 1.40f);

        m_Opponent.Initialize(
            "Karna",
            CharacterArchetype::RivalWarrior,
            glm::vec3(1.85f, -1.30f, 0.0f),
            -1,
            glm::vec3(1.0f, 0.72f, 0.22f),
            glm::vec3(1.0f, 0.76f, 0.22f));
        m_Opponent.EquipWeapon(&m_KarnaBladeMesh, 1.34f, 1.48f);

        m_ArjunaDisplayHealth = m_Arjuna.GetHealth();
        m_KarnaDisplayHealth = m_Opponent.GetHealth();

        m_CamX = 0.0f;
        m_CamZ = 6.00f;
        float tanHalfFov = std::tan(glm::radians(38.0f * 0.5f));
        m_CamY = -1.32f + 0.68f * (m_CamZ * tanHalfFov);

        m_RoundTimer = 99.0f;
        m_AIDecisionTimer = 0.0f;
        m_AIMode = 0;
        m_AIQueuedCounter = false;

        m_ArjunaCombo = 0;
        m_ArjunaComboTimer = 0.0f;
        m_KarnaCombo = 0;
        m_KarnaComboTimer = 0.0f;
        m_ComboSlowMoTimer = 0.0f;

        m_SuryaPhase = SuryaCinematicPhase::None;
        m_SuryaPhaseTimer = 0.0f;

        m_Particles.clear();
        m_RoundOver = false;
        m_RoundIntroTimer = 1.60f;
        m_RoundEndTimer = 0.0f;
        m_HitStopTimer = 0.0f;
        m_SlowMoTimer = 0.0f;
        m_CameraShake = 0.0f;

        if (m_ArjunaWins == 1 && m_KarnaWins == 1)
            m_BannerText = "FINAL ROUND";
        else
            m_BannerText = "ROUND " + std::to_string(m_CurrentRound);
    }

    void Renderer::UpdateDynamicCamera(float deltaTime)
    {
        const glm::vec3& p1 = m_Arjuna.GetPosition();
        const glm::vec3& p2 = m_Opponent.GetPosition();

        float midX = (p1.x + p2.x) * 0.5f;
        float separationX = std::abs(p1.x - p2.x);
        float maxAirHeight = std::max(0.0f, std::max(p1.y, p2.y) - (-1.30f));

        float tanHalfFov = std::tan(glm::radians(38.0f * 0.5f));
        float aspect = std::max(0.6f, m_AspectRatio);

        float desiredHalfWidth = (separationX + 3.80f) * 0.5f;
        float requiredZFromWidth = (desiredHalfWidth / aspect) / tanHalfFov;
        float targetZ = glm::clamp(requiredZFromWidth + maxAirHeight * 0.45f, 5.10f, 15.80f);

        if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory || m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
        {
            midX = p1.x;
            targetZ = 4.35f;
        }
        else if (m_SuryaPhase == SuryaCinematicPhase::LightBeamAscension)
        {
            midX = glm::mix(p2.x, (p1.x + p2.x) * 0.5f, 0.25f);
            targetZ = 7.40f;
        }

        float halfHeightAtZ = targetZ * tanHalfFov;
        float targetY = -1.32f + 0.68f * halfHeightAtZ + maxAirHeight * 0.28f;

        float maxPanX = std::max(0.0f, 10.60f - halfHeightAtZ * aspect * 0.72f);
        float targetX = glm::clamp(midX, -maxPanX, maxPanX);

        float smoothRate = (m_SuryaPhase != SuryaCinematicPhase::None) ? 3.8f : 7.5f;
        float smooth = 1.0f - std::exp(-smoothRate * deltaTime);
        m_CamX = glm::mix(m_CamX, targetX, smooth);
        m_CamY = glm::mix(m_CamY, targetY, smooth);
        m_CamZ = glm::mix(m_CamZ, targetZ, smooth);
    }

    void Renderer::UpdateKarnaAI(float deltaTime)
    {
        if (m_Opponent.IsAwakening())
        {
            m_Opponent.Move(0.0f, deltaTime);
            return;
        }

        if (!m_Opponent.HasWeapon() && !m_Opponent.IsWrathActive())
        {
            float dxSword = m_Opponent.GetDroppedWeaponPos().x - m_Opponent.GetPosition().x;
            if (std::abs(dxSword) < 0.75f)
            {
                m_Opponent.TryPickupWeapon();
                return;
            }
            else if (std::abs(dxSword) < 4.0f)
            {
                m_Opponent.SetBlocking(false);
                m_Opponent.Move(dxSword > 0.0f ? 1.0f : -1.0f, deltaTime);
                return;
            }
        }

        float dist = m_Arjuna.GetPosition().x - m_Opponent.GetPosition().x;
        float absDist = std::abs(dist);
        float dirToPlayer = (dist >= 0.0f) ? 1.0f : -1.0f;

        m_AIDecisionTimer -= deltaTime;

        bool playerAttacking = m_Arjuna.IsAttacking();

        if (playerAttacking && absDist < 1.95f && m_AIMode != 3 && !m_Opponent.IsWrathActive())
        {
            int react = std::rand() % 100;
            if (react < 24)
            {
                m_Opponent.SetBlocking(false);
                m_Opponent.TriggerBackflip();
                m_AIMode = 0;
                m_AIDecisionTimer = 0.50f;
                return;
            }
            else if (react < 66)
            {
                m_AIMode = 3;
                m_AIQueuedCounter = true;
                m_AIDecisionTimer = 0.28f;
            }
        }

        if (m_AIQueuedCounter && !playerAttacking && m_AIDecisionTimer <= 0.0f)
        {
            m_AIQueuedCounter = false;
            m_Opponent.SetBlocking(false);
            if (absDist < 1.65f)
            {
                int counterRoll = std::rand() % 3;
                if (counterRoll == 0)      m_Opponent.TriggerPunch(false);
                else if (counterRoll == 1) m_Opponent.TriggerKick(true);
                else                       m_Opponent.TriggerKick(false);
                m_AIMode = 0;
                m_AIDecisionTimer = 0.42f;
                return;
            }
        }

        if (m_AIDecisionTimer <= 0.0f)
        {
            int roll = std::rand() % 100;
            float aggressiveness = m_Opponent.IsWrathActive() ? 0.35f : 3.80f;

            if (absDist > aggressiveness)
            {
                m_AIMode = 1;
                m_AIDecisionTimer = m_Opponent.IsWrathActive() ? 0.14f : (0.35f + (std::rand() % 20) * 0.01f);
            }
            else if (absDist > 2.15f)
            {
                if (roll < (m_Opponent.IsWrathActive() ? 55 : 28))
                {
                    m_Opponent.SetBlocking(false);
                    m_Opponent.TriggerFrontFlipSlam();
                    m_AIMode = 0;
                    m_AIDecisionTimer = 0.48f;
                }
                else
                {
                    m_AIMode = (roll < 86) ? 1 : 0;
                    m_AIDecisionTimer = 0.26f;
                }
            }
            else if (absDist < 1.50f)
            {
                m_Opponent.SetBlocking(false);
                if (roll < 44)
                {
                    m_Opponent.TriggerPunch(false);
                    m_AIMode = 0;
                    m_AIDecisionTimer = m_Opponent.IsWrathActive() ? 0.18f : 0.36f;
                }
                else if (roll < 74)
                {
                    m_Opponent.TriggerKick(false);
                    m_AIMode = 0;
                    m_AIDecisionTimer = m_Opponent.IsWrathActive() ? 0.22f : 0.42f;
                }
                else
                {
                    m_Opponent.TriggerKick(true);
                    m_AIMode = 0;
                    m_AIDecisionTimer = 0.38f;
                }
            }
            else
            {
                m_Opponent.SetBlocking(false);
                m_Opponent.TriggerPunch(false);
                m_AIMode = 0;
                m_AIDecisionTimer = 0.26f;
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
            float speedMul = m_Opponent.IsWrathActive() ? 1.25f : 0.96f;
            if (m_AIMode == 1)      m_Opponent.Move(dirToPlayer * speedMul, deltaTime);
            else if (m_AIMode == 2) m_Opponent.Move(-dirToPlayer * 0.72f, deltaTime);
            else                    m_Opponent.Move(0.0f, deltaTime);
        }
    }

    void Renderer::ResolveStrike(Fighter& attacker, Fighter& defender, const glm::vec3& sparkColor, bool isPlayerAttack)
    {
        if (!attacker.IsStrikeActive()) return;

        StrikeInfo strike = attacker.GetStrikeInfo();
        glm::vec3 targetCenter = defender.GetPosition() + glm::vec3(0.0f, 0.92f, 0.0f);
        if (glm::distance(strike.WorldPos, targetCenter) >= strike.Radius) return;

        int nextCombo = isPlayerAttack ? (m_ArjunaCombo + 1) : (m_KarnaCombo + 1);
        HitOutcome outcome = defender.TakeHit(strike, static_cast<float>(attacker.GetFacing()), nextCombo);
        if (outcome == HitOutcome::None) return;

        attacker.MarkAttackLanded();

        if (defender.ConsumeFirstDefeat())
        {
            m_SuryaPhase = SuryaCinematicPhase::FakeVictory;
            m_SuryaPhaseTimer = 0.0f;
            m_SlowMoTimer = 0.65f;
            m_HitStopTimer = 0.14f;
            m_CameraShake = 0.32f;
            m_Arjuna.TriggerVictory();
            return;
        }

        if (outcome == HitOutcome::Parried)
        {
            attacker.ApplyParryStagger(-static_cast<float>(attacker.GetFacing()));
            m_HitStopTimer = 0.11f;
            m_CameraShake = 0.22f;
            SpawnHitSparks(strike.WorldPos, glm::vec3(1.0f, 0.95f, 0.55f), 28, 1.45f);
            return;
        }

        if (outcome == HitOutcome::Blocked)
        {
            m_HitStopTimer = 0.035f;
            m_CameraShake = 0.08f;
            SpawnHitSparks(strike.WorldPos, glm::vec3(1.0f, 0.85f, 0.45f), 10, 0.85f);
            return;
        }

        int activeCombo = 1;
        if (isPlayerAttack)
        {
            m_ArjunaCombo++;
            m_ArjunaComboTimer = 2.15f;
            m_KarnaCombo = 0;
            m_KarnaComboTimer = 0.0f;
            activeCombo = m_ArjunaCombo;
        }
        else
        {
            m_KarnaCombo++;
            m_KarnaComboTimer = 2.15f;
            m_ArjunaCombo = 0;
            m_ArjunaComboTimer = 0.0f;
            activeCombo = m_KarnaCombo;
        }

        if (isPlayerAttack && attacker.GetState() != FighterState::AstralDash)
        {
            attacker.GainEnergy(strike.IsHeavy ? 24.0f : 16.0f);
        }

        m_HitStopTimer = strike.IsHeavy ? 0.085f : 0.045f;
        m_CameraShake = strike.IsHeavy ? 0.30f : 0.14f;

        SpawnHitSparks(strike.WorldPos, sparkColor, strike.IsHeavy ? 26 : 15, strike.IsHeavy ? 1.35f : 1.0f);

        if (activeCombo >= 2)
        {
            m_ComboSlowMoTimer = 0.13f;
            int dropCount = std::min(12, 4 + activeCombo * 2);
            SpawnBloodDrops(strike.WorldPos, static_cast<float>(attacker.GetFacing()), dropCount);
        }
    }

    void Renderer::SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count, float speedScale)
    {
        for (int i = 0; i < count; ++i)
        {
            float rx = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 6.5f * speedScale;
            float ry = (static_cast<float>(std::rand() % 200) / 100.0f - 0.22f) * 6.5f * speedScale;
            float rz = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 1.5f;
            float life = 0.22f + (static_cast<float>(std::rand() % 100) / 360.0f);
            m_Particles.push_back({ origin, glm::vec3(rx, ry, rz), color, life, life, 0.058f });
        }
    }

    void Renderer::SpawnBloodDrops(const glm::vec3& origin, float hitDir, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float vx = hitDir * (1.4f + (static_cast<float>(std::rand() % 100) / 100.0f) * 3.0f)
                     + ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.6f;
            float vy = 1.0f + (static_cast<float>(std::rand() % 100) / 100.0f) * 2.4f;
            float sz = 0.013f + (static_cast<float>(std::rand() % 100) / 100.0f) * 0.014f;
            m_BloodDrops.push_back({ origin + glm::vec3(0.0f, 0.0f, 0.06f), glm::vec3(vx, vy, 0.0f), sz, false, 18.0f });
        }
        while (m_BloodDrops.size() > 110)
        {
            m_BloodDrops.erase(m_BloodDrops.begin());
        }
    }

    void Renderer::SpawnDustPuff(const glm::vec3& origin, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float rx = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 2.8f;
            float ry = (static_cast<float>(std::rand() % 100) / 100.0f) * 1.8f + 0.4f;
            float life = 0.24f + (static_cast<float>(std::rand() % 100) / 400.0f);
            m_Particles.push_back({ origin, glm::vec3(rx, ry, 0.0f), glm::vec3(0.24f, 0.16f, 0.09f), life, life, 0.085f });
        }
    }

    void Renderer::OnResize(int width, int height)
    {
        if (width <= 0 || height <= 0) return;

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

        if (keys[SDL_SCANCODE_R])
        {
            ResetMatch();
            return;
        }

        if (m_CameraShake > 0.0f)
        {
            m_CameraShake = std::max(0.0f, m_CameraShake - deltaTime * 2.8f);
        }

        float drainRate = 38.0f * deltaTime;
        if (m_ArjunaDisplayHealth > m_Arjuna.GetHealth())
            m_ArjunaDisplayHealth = std::max(m_Arjuna.GetHealth(), m_ArjunaDisplayHealth - drainRate);
        else
            m_ArjunaDisplayHealth = m_Arjuna.GetHealth();

        if (m_Opponent.IsWrathActive())
        {
            m_KarnaDisplayHealth = m_Opponent.GetHealth();
        }
        else if (m_KarnaDisplayHealth > m_Opponent.GetHealth())
        {
            m_KarnaDisplayHealth = std::max(m_Opponent.GetHealth(), m_KarnaDisplayHealth - drainRate);
        }
        else
        {
            m_KarnaDisplayHealth = m_Opponent.GetHealth();
        }

        if (m_ArjunaComboTimer > 0.0f)
        {
            m_ArjunaComboTimer = std::max(0.0f, m_ArjunaComboTimer - deltaTime);
            if (m_ArjunaComboTimer <= 0.0f) m_ArjunaCombo = 0;
        }
        if (m_KarnaComboTimer > 0.0f)
        {
            m_KarnaComboTimer = std::max(0.0f, m_KarnaComboTimer - deltaTime);
            if (m_KarnaComboTimer <= 0.0f) m_KarnaCombo = 0;
        }

        if (m_Opponent.ConsumeSuryaExpired())
        {
            m_RoundOver = true;
            m_SlowMoTimer = 1.25f;
            m_HitStopTimer = 0.14f;
            m_CameraShake = 0.40f;
            m_Arjuna.TriggerVictory();
            m_ArjunaWins++;

            if (m_ArjunaWins >= 2)
            {
                m_MatchOver = true;
                m_BannerText = "ARJUNA CONQUERS KURUKSHETRA";
            }
            else
            {
                m_RoundEndTimer = 3.20f;
                m_BannerText = "ARJUNA WINS ROUND " + std::to_string(m_CurrentRound);
            }
        }

        float simDt = deltaTime;
        if (m_SlowMoTimer > 0.0f)
        {
            m_SlowMoTimer = std::max(0.0f, m_SlowMoTimer - deltaTime);
            simDt = deltaTime * 0.28f;
        }
        else if (m_ComboSlowMoTimer > 0.0f)
        {
            m_ComboSlowMoTimer = std::max(0.0f, m_ComboSlowMoTimer - deltaTime);
            simDt = deltaTime * 0.36f;
        }

        for (size_t i = 0; i < m_Particles.size();)
        {
            m_Particles[i].Pos += m_Particles[i].Vel * simDt;
            m_Particles[i].Vel.y -= 7.5f * simDt;
            m_Particles[i].Life -= simDt;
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

        for (size_t i = 0; i < m_BloodDrops.size();)
        {
            auto& b = m_BloodDrops[i];
            if (!b.Landed)
            {
                b.Vel.y -= 18.0f * simDt;
                b.Pos += b.Vel * simDt;
                if (b.Pos.y <= -1.29f)
                {
                    b.Pos.y = -1.29f;
                    b.Vel = glm::vec3(0.0f);
                    b.Landed = true;
                }
            }
            b.Life -= deltaTime;
            if (b.Life <= 0.0f)
            {
                m_BloodDrops[i] = m_BloodDrops.back();
                m_BloodDrops.pop_back();
            }
            else
            {
                ++i;
            }
        }

        if (m_HitStopTimer > 0.0f)
        {
            m_HitStopTimer = std::max(0.0f, m_HitStopTimer - deltaTime);
            UpdateDynamicCamera(deltaTime);
            return;
        }

        float timeSeconds = static_cast<float>(SDL_GetTicks()) * 0.001f;

        if (m_SuryaPhase != SuryaCinematicPhase::None)
        {
            m_SuryaPhaseTimer += deltaTime;

            if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory)
            {
                m_Arjuna.Update(simDt, timeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(simDt, timeSeconds, m_Arjuna.GetPosition().x);
                if (m_SuryaPhaseTimer >= 2.80f)
                {
                    m_SuryaPhase = SuryaCinematicPhase::TypingWarning;
                    m_SuryaPhaseTimer = 0.0f;
                    m_Arjuna.ForceUnsheatheIdle();
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
            {
                float awayDir = (m_Arjuna.GetPosition().x <= m_Opponent.GetPosition().x) ? -1.0f : 1.0f;
                if (m_SuryaPhaseTimer < 1.60f)
                {
                    m_Arjuna.SetFacing(awayDir > 0.0f ? 1 : -1);
                    m_Arjuna.Move(awayDir * 0.45f, deltaTime);
                }
                else
                {
                    m_Arjuna.Move(0.0f, deltaTime);
                    m_Arjuna.SetFacing(awayDir > 0.0f ? -1 : 1);
                }

                m_Arjuna.Update(deltaTime, timeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime, timeSeconds, m_Arjuna.GetPosition().x);

                if (m_SuryaPhaseTimer >= 4.80f)
                {
                    m_SuryaPhase = SuryaCinematicPhase::LightBeamAscension;
                    m_SuryaPhaseTimer = 0.0f;
                    m_Opponent.TriggerSuryaAscension();
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::LightBeamAscension)
            {
                m_Arjuna.Update(deltaTime, timeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime, timeSeconds, m_Arjuna.GetPosition().x);

                glm::vec3 dustPos;
                if (m_Opponent.ConsumeLandingDust(dustPos)) SpawnDustPuff(dustPos, 18);

                if (!m_Opponent.IsAwakening())
                {
                    m_SuryaPhase = SuryaCinematicPhase::None;
                    m_CameraShake = 0.35f;
                }
            }

            UpdateDynamicCamera(deltaTime);
            return;
        }

        if (m_RoundIntroTimer > 0.0f)
        {
            m_RoundIntroTimer = std::max(0.0f, m_RoundIntroTimer - deltaTime);
            if (m_RoundIntroTimer < 0.55f) m_BannerText = "FIGHT!";
            m_Arjuna.Update(simDt, timeSeconds, m_Opponent.GetPosition().x);
            m_Opponent.Update(simDt, timeSeconds, m_Arjuna.GetPosition().x);
            UpdateDynamicCamera(deltaTime);
            return;
        }

        if (m_RoundOver)
        {
            m_Arjuna.Update(simDt, timeSeconds, m_Opponent.GetPosition().x);
            m_Opponent.Update(simDt, timeSeconds, m_Arjuna.GetPosition().x);

            glm::vec3 dustPos;
            if (m_Arjuna.ConsumeLandingDust(dustPos))   SpawnDustPuff(dustPos, 14);
            if (m_Opponent.ConsumeLandingDust(dustPos)) SpawnDustPuff(dustPos, 14);

            if (!m_MatchOver)
            {
                m_RoundEndTimer -= deltaTime;
                if (m_RoundEndTimer <= 0.0f)
                {
                    m_CurrentRound++;
                    StartRound();
                }
            }

            UpdateDynamicCamera(deltaTime);
            return;
        }

        m_RoundTimer = std::max(0.0f, m_RoundTimer - simDt);
        if (m_RoundTimer <= 0.0f)
        {
            m_RoundOver = true;
            bool arjunaAhead = (m_Arjuna.GetHealth() >= m_Opponent.GetHealth());
            if (arjunaAhead)
            {
                m_Arjuna.TriggerVictory();
                m_ArjunaWins++;
                if (m_ArjunaWins >= 2)
                {
                    m_MatchOver = true;
                    m_BannerText = "TIME OVER - ARJUNA WINS";
                }
                else
                {
                    m_RoundEndTimer = 3.20f;
                    m_BannerText = "TIME OVER - ARJUNA WINS ROUND";
                }
            }
            else
            {
                m_Opponent.TriggerVictory();
                m_KarnaWins++;
                if (m_KarnaWins >= 2)
                {
                    m_MatchOver = true;
                    m_BannerText = "TIME OVER - KARNA WINS";
                }
                else
                {
                    m_RoundEndTimer = 3.20f;
                    m_BannerText = "TIME OVER - KARNA WINS ROUND";
                }
            }
            return;
        }

        float moveDir = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]  || keys[SDL_SCANCODE_A]) moveDir -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) moveDir += 1.0f;
        bool holdingDown = (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]);
        bool holdingForward = (moveDir * static_cast<float>(m_Arjuna.GetFacing()) > 0.5f);

        bool curJ     = keys[SDL_SCANCODE_J];
        bool curK     = keys[SDL_SCANCODE_K];
        bool curI     = keys[SDL_SCANCODE_I];
        bool curU     = keys[SDL_SCANCODE_U];
        bool curE     = keys[SDL_SCANCODE_E];
        bool curSpace = keys[SDL_SCANCODE_SPACE];
        bool curUp    = (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);

        bool pressJ     = curJ && !m_PrevJ;
        bool pressK     = curK && !m_PrevK;
        bool pressI     = curI && !m_PrevI;
        bool pressU     = curU && !m_PrevU;
        bool pressE     = curE && !m_PrevE;
        bool pressSpace = curSpace && !m_PrevSpace;
        bool pressUp    = curUp && !m_PrevUp;

        m_PrevJ = curJ;
        m_PrevK = curK;
        m_PrevI = curI;
        m_PrevU = curU;
        m_PrevE = curE;
        m_PrevSpace = curSpace;
        m_PrevUp = curUp;

        m_Arjuna.SetBlocking(keys[SDL_SCANCODE_L]);
        m_Arjuna.SetCrouching(holdingDown);
        m_Arjuna.Move(moveDir, simDt);

        if (pressE)     m_Arjuna.TryPickupWeapon();
        if (pressUp)    m_Arjuna.TriggerJump(moveDir);
        if (pressU)     m_Arjuna.TriggerFrontFlipSlam();
        if (pressSpace)
        {
            if (holdingForward) m_Arjuna.TriggerFrontFlipSlam();
            else                m_Arjuna.TriggerBackflip();
        }
        if (pressJ) m_Arjuna.TriggerPunch(holdingDown);
        if (pressK) m_Arjuna.TriggerKick(holdingDown);
        if (pressI) m_Arjuna.TriggerAstralDash();

        UpdateKarnaAI(simDt);

        m_Arjuna.Update(simDt, timeSeconds, m_Opponent.GetPosition().x);
        m_Opponent.Update(simDt, timeSeconds, m_Arjuna.GetPosition().x);

        glm::vec3 dustPos;
        if (m_Arjuna.ConsumeLandingDust(dustPos))   SpawnDustPuff(dustPos, 10);
        if (m_Opponent.ConsumeLandingDust(dustPos)) SpawnDustPuff(dustPos, 10);

        ResolveStrike(m_Arjuna, m_Opponent, glm::vec3(0.45f, 0.95f, 1.0f), true);
        ResolveStrike(m_Opponent, m_Arjuna, glm::vec3(1.0f, 0.88f, 0.42f), false);

        if (m_Arjuna.GetHealth() <= 0.0f)
        {
            m_RoundOver = true;
            m_SlowMoTimer = 0.85f;
            m_HitStopTimer = 0.14f;
            m_CameraShake = 0.36f;
            m_Opponent.TriggerVictory();
            m_KarnaWins++;

            if (m_KarnaWins >= 2)
            {
                m_MatchOver = true;
                m_BannerText = "KARNA PREVAILS";
            }
            else
            {
                m_RoundEndTimer = 3.20f;
                m_BannerText = "KARNA WINS ROUND " + std::to_string(m_CurrentRound);
            }
        }

        UpdateDynamicCamera(deltaTime);
    }

    void Renderer::DrawSuryaLightBeam(const glm::mat4& viewProj)
    {
        if (m_SuryaPhase != SuryaCinematicPhase::LightBeamAscension) return;

        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        float prog = m_Opponent.GetSuryaAscensionProgress();

        float intensity = std::sin(prog * 3.14159f);
        intensity = glm::clamp(intensity * 1.35f, 0.0f, 1.0f);

        glm::vec4 clip = viewProj * glm::vec4(m_Opponent.GetPosition().x, -1.32f, 0.0f, 1.0f);
        if (std::abs(clip.w) < 0.0001f) return;
        float targetX = (clip.x / clip.w + 1.0f) * 0.5f * w;
        float groundY = (1.0f - clip.y / clip.w) * 0.5f * h;

        float topX = targetX + 110.0f;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        m_Hud.DrawQuad(
            glm::vec2(topX - 95.0f, 0.0f),
            glm::vec2(topX + 95.0f, 0.0f),
            glm::vec2(targetX + 195.0f, groundY + 18.0f),
            glm::vec2(targetX - 195.0f, groundY + 18.0f),
            glm::vec4(1.0f, 0.82f, 0.25f, 0.18f * intensity));

        m_Hud.DrawQuad(
            glm::vec2(topX - 52.0f, 0.0f),
            glm::vec2(topX + 52.0f, 0.0f),
            glm::vec2(targetX + 112.0f, groundY + 10.0f),
            glm::vec2(targetX - 112.0f, groundY + 10.0f),
            glm::vec4(1.0f, 0.90f, 0.45f, 0.28f * intensity));

        m_Hud.DrawQuad(
            glm::vec2(topX - 20.0f, 0.0f),
            glm::vec2(topX + 20.0f, 0.0f),
            glm::vec2(targetX + 46.0f, groundY + 4.0f),
            glm::vec2(targetX - 46.0f, groundY + 4.0f),
            glm::vec4(1.0f, 0.98f, 0.82f, 0.36f * intensity));

        m_Hud.End();
    }

    void Renderer::DrawChariotWall(float worldX, int facingDir, float timeSeconds)
    {
        m_SilhouetteShader.SetVec3("uBodyColor", glm::vec3(0.01f, 0.01f, 0.012f));
        m_SilhouetteShader.SetFloat("uEmissiveMix", 0.0f);

        glm::mat4 root = glm::translate(glm::mat4(1.0f), glm::vec3(worldX, -1.32f, -0.14f));
        root = glm::scale(root, glm::vec3(static_cast<float>(facingDir), 1.0f, 1.0f));

        auto drawBox = [&](float cx, float cy, float w, float h, float rotDeg = 0.0f, float zOff = 0.0f) {
            glm::mat4 m = root;
            m = glm::translate(m, glm::vec3(cx, cy, zOff));
            if (std::abs(rotDeg) > 0.001f)
            {
                m = glm::rotate(m, glm::radians(rotDeg), glm::vec3(0.0f, 0.0f, 1.0f));
            }
            m = glm::scale(m, glm::vec3(w, h, 0.04f));
            m_SilhouetteShader.SetMat4("uModel", m);
            m_CubeMesh.Draw();
        };

        auto drawCircle = [&](float cx, float cy, float rx, float ry, float zOff = 0.0f) {
            glm::mat4 m = root;
            m = glm::translate(m, glm::vec3(cx, cy, zOff));
            m = glm::scale(m, glm::vec3(rx, ry, 1.0f));
            m_SilhouetteShader.SetMat4("uModel", m);
            m_JointCircleMesh.Draw();
        };

        auto drawSpokedWheel = [&](float wx, float wy, float radius, float rimThick, int spokes, float zOff) {
            const int rimSegs = 24;
            const float pi = 3.14159265f;
            float segLen = 2.0f * radius * std::tan(pi / static_cast<float>(rimSegs)) + 0.03f;

            for (int i = 0; i < rimSegs; ++i)
            {
                float angle = (static_cast<float>(i) / static_cast<float>(rimSegs)) * 2.0f * pi;
                float rx = wx + std::cos(angle) * radius;
                float ry = wy + std::sin(angle) * radius;
                drawBox(rx, ry, rimThick, segLen, glm::degrees(angle), zOff);
            }

            for (int i = 0; i < spokes; ++i)
            {
                float deg = (static_cast<float>(i) / static_cast<float>(spokes)) * 180.0f;
                drawBox(wx, wy, 0.042f, radius * 1.94f, deg, zOff);
            }

            drawCircle(wx, wy, radius * 0.24f, radius * 0.24f, zOff + 0.005f);
        };

        drawSpokedWheel(0.02f, 0.74f, 0.74f, 0.095f, 8, 0.03f);
        drawSpokedWheel(-0.98f, 0.56f, 0.56f, 0.075f, 6, -0.02f);

        drawBox(-0.18f, 0.80f, 2.55f, 0.16f, 0.0f, 0.01f);
        drawBox(-0.12f, 0.94f, 2.25f, 0.18f, 0.0f, 0.01f);

        drawBox(1.12f, 1.18f, 0.22f, 0.78f, -14.0f, 0.02f);
        drawBox(1.26f, 1.56f, 0.16f, 0.42f, -32.0f, 0.02f);
        drawCircle(1.36f, 1.72f, 0.11f, 0.09f, 0.02f);
        drawBox(1.32f, 0.58f, 0.62f, 0.10f, -26.0f, 0.01f);

        drawBox(-0.08f, 1.38f, 2.05f, 0.09f, 0.0f, 0.015f);
        for (int i = 0; i < 6; ++i)
        {
            float px = -0.96f + i * 0.36f;
            drawBox(px, 1.14f, 0.075f, 0.46f, 0.0f, 0.012f);
        }
        drawBox(-1.26f, 1.16f, 0.18f, 0.72f, 12.0f, 0.015f);

        const float pillarXs[4] = { -0.96f, -0.34f, 0.32f, 0.92f };
        for (int i = 0; i < 4; ++i)
        {
            float thick = (i == 0 || i == 3) ? 0.11f : 0.075f;
            drawBox(pillarXs[i], 1.76f, thick, 1.38f, 0.0f, 0.005f);
            drawBox(pillarXs[i], 2.40f, thick * 2.1f, 0.10f, 0.0f, 0.008f);
        }

        drawBox(-0.02f, 2.48f, 2.52f, 0.12f, 0.0f, 0.012f);
        drawBox(-1.28f, 2.54f, 0.28f, 0.08f, -24.0f, 0.012f);
        drawBox(1.24f,  2.54f, 0.28f, 0.08f, 24.0f, 0.012f);
        drawBox(-0.02f, 2.62f, 2.10f, 0.16f, 0.0f, 0.012f);
        drawCircle(-0.02f, 2.68f, 0.92f, 0.52f, 0.012f);
        drawCircle(-0.02f, 3.16f, 0.22f, 0.16f, 0.012f);
        drawBox(-0.02f, 3.36f, 0.09f, 0.34f, 0.0f, 0.012f);
        drawBox(-0.02f, 3.58f, 0.045f, 0.22f, 0.0f, 0.012f);

        float poleX = 0.94f;
        drawBox(poleX, 2.58f, 0.06f, 3.45f, 0.0f, 0.018f);
        drawBox(poleX, 4.38f, 0.09f, 0.24f, 0.0f, 0.018f);

        float windPhase = timeSeconds * 4.8f + (facingDir > 0 ? 0.0f : 2.1f);
        float prevX = poleX;
        float prevY = 4.02f;
        const int flagSegs = 7;
        for (int s = 0; s < flagSegs; ++s)
        {
            float t0 = static_cast<float>(s) / static_cast<float>(flagSegs);
            float segLen = 0.28f;
            float waveY = std::sin(windPhase - s * 0.65f) * (0.07f + t0 * 0.14f);
            float nextX = prevX - segLen;
            float nextY = prevY + waveY - 0.03f;

            float midX = (prevX + nextX) * 0.5f;
            float midY = (prevY + nextY) * 0.5f;
            float dx = nextX - prevX;
            float dy = nextY - prevY;
            float angleDeg = glm::degrees(std::atan2(dy, dx));
            float thickness = glm::mix(0.38f, 0.08f, t0);

            drawBox(midX, midY, std::sqrt(dx * dx + dy * dy) + 0.04f, thickness, angleDeg, 0.016f);

            if (s >= 4)
            {
                drawBox(midX, midY - 0.14f, std::sqrt(dx * dx + dy * dy) + 0.03f, thickness * 0.65f, angleDeg - 12.0f, 0.015f);
            }

            prevX = nextX;
            prevY = nextY;
        }
    }

    void Renderer::DrawChapterBackdrop()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        float tSec = static_cast<float>(SDL_GetTicks()) * 0.001f;

        if (m_HasKurukshetraBg)
        {
            float zoomNorm = glm::clamp((m_CamZ - 5.10f) / 10.70f, 0.0f, 1.0f);
            float bgScale = glm::mix(1.24f, 1.06f, zoomNorm);
            float bgW = w * bgScale;
            float bgH = h * bgScale;

            float parallaxX = -m_CamX * (w * 0.012f);
            float bgX = glm::clamp((w - bgW) * 0.5f + parallaxX, w - bgW, 0.0f);
            float bgY = glm::clamp((h - bgH) * 0.5f, h - bgH, 0.0f);

            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            m_SpriteRenderer.DrawTexture(m_KurukshetraBg, bgX, bgY, bgW, bgH);
            m_SpriteRenderer.End();

            m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
            float groundY = h * 0.84f;
            for (int i = 0; i < 18; ++i)
            {
                float driftX = std::fmod((i * 113.0f + tSec * (16.0f + (i % 4) * 5.0f) - m_CamX * 22.0f + w * 8.0f), w);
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

    void Renderer::DrawJaggedGround(const glm::mat4& viewProj)
    {
        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        glm::vec4 inkBlack(0.01f, 0.01f, 0.012f, 1.0f);

        auto projectWorld = [&](const glm::vec3& worldPos) -> glm::vec2 {
            glm::vec4 clip = viewProj * glm::vec4(worldPos, 1.0f);
            if (std::abs(clip.w) < 0.0001f) return glm::vec2(-1000.0f, h);
            float ndcX = clip.x / clip.w;
            float ndcY = clip.y / clip.w;
            return glm::vec2((ndcX + 1.0f) * 0.5f * w, (1.0f - ndcY) * 0.5f * h);
        };

        float groundY = projectWorld(glm::vec3(m_CamX, -1.32f, 0.0f)).y;
        float zoomScale = glm::clamp(5.60f / m_CamZ, 0.36f, 1.15f);

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
        m_Hud.DrawRect(0.0f, groundY, w, std::max(0.0f, h - groundY + 40.0f), inkBlack);

        for (int i = -74; i <= 74; ++i)
        {
            float worldX = i * 0.30f;
            glm::vec2 sp = projectWorld(glm::vec3(worldX, -1.32f, 0.0f));
            if (sp.x < -80.0f || sp.x > w + 80.0f) continue;

            int hIdx = std::abs(i * 17 + 31);
            float halfRockW = (18.0f + static_cast<float>(hIdx % 12)) * zoomScale;
            float rockH = (4.0f + static_cast<float>(hIdx % 8)) * zoomScale;

            m_Hud.DrawTriangle(
                glm::vec2(sp.x - halfRockW, groundY + 2.0f),
                glm::vec2(sp.x, groundY - rockH),
                glm::vec2(sp.x + halfRockW, groundY + 2.0f),
                inkBlack);

            bool nearChariot = (std::abs(worldX) >= 7.6f && std::abs(worldX) <= 11.2f);
            if (nearChariot || (hIdx % 4 == 0))
            {
                float bladeH = (nearChariot ? (22.0f + (hIdx % 4) * 6.0f) : (12.0f + (hIdx % 3) * 5.0f)) * zoomScale;
                float lean = ((i % 2) == 0 ? 9.0f : -9.0f) * zoomScale;
                m_Hud.DrawTriangle(
                    glm::vec2(sp.x - 3.0f * zoomScale, groundY + 1.0f),
                    glm::vec2(sp.x + lean, groundY - bladeH),
                    glm::vec2(sp.x + 4.0f * zoomScale, groundY + 1.0f),
                    inkBlack);
            }
        }

        m_Hud.End();
    }

    void Renderer::DrawFallbackKurukshetraBackdrop(float w, float h, float tSec)
    {
        float groundY = h * 0.85f;
        m_Hud.DrawRect(0.0f, 0.0f, w, groundY, glm::vec4(0.92f, 0.72f, 0.36f, 1.0f));
        m_Hud.DrawRect(0.0f, groundY, w, h - groundY, glm::vec4(0.01f, 0.01f, 0.012f, 1.0f));
        (void)tSec;
    }

    void Renderer::Draw(const Camera& /*camera*/)
    {
        if (!m_Initialized) return;

        float currentTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        float deltaTime = glm::clamp(currentTime - m_LastFrameTime, 0.0001f, 0.05f);
        m_LastFrameTime = currentTime;

        Update(deltaTime);

        DrawChapterBackdrop();

        float shakeScale = m_CamZ / 5.5f;
        float shakeX = std::sin(currentTime * 68.0f) * m_CameraShake * shakeScale;
        float shakeY = std::cos(currentTime * 54.0f) * m_CameraShake * 0.7f * shakeScale;

        glm::vec3 camPos(m_CamX + shakeX, m_CamY + shakeY, m_CamZ);
        glm::vec3 camTarget(m_CamX, m_CamY, 0.0f);
        glm::mat4 view = glm::lookAt(camPos, camTarget, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(38.0f), m_AspectRatio, 0.1f, 100.0f);
        glm::mat4 viewProj = projection * view;

        m_SpriteSilShader.Bind();
        m_SpriteSilShader.SetMat4("uView", view);
        m_SpriteSilShader.SetMat4("uProjection", projection);

        m_SilhouetteShader.Bind();
        m_SilhouetteShader.SetMat4("uView", view);
        m_SilhouetteShader.SetMat4("uProjection", projection);
        m_SilhouetteShader.SetVec3("uViewPos", camPos);

        DrawChariotWall(-9.55f,  1, currentTime);
        DrawChariotWall( 9.55f, -1, currentTime);

        m_Arjuna.DrawSilhouette(m_SilhouetteShader, m_ShadowAnatomy, &m_ArjunaSprites.Set);
        m_Opponent.DrawSilhouette(m_SilhouetteShader, m_ShadowAnatomy, &m_KarnaSprites.Set);

        m_SilhouetteShader.Bind();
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

        for (const auto& b : m_BloodDrops)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), b.Pos);
            if (b.Landed)
            {
                m = glm::scale(m, glm::vec3(b.Size * 1.9f, b.Size * 0.35f, 1.0f));
                m_SilhouetteShader.SetVec3("uEmissiveColor", glm::vec3(0.36f, 0.01f, 0.01f));
            }
            else
            {
                m = glm::scale(m, glm::vec3(b.Size * 0.65f, b.Size * 1.55f, 1.0f));
                m_SilhouetteShader.SetVec3("uEmissiveColor", glm::vec3(0.62f, 0.02f, 0.02f));
            }
            m_SilhouetteShader.SetMat4("uModel", m);
            m_JointCircleMesh.Draw();
        }

        DrawSuryaLightBeam(viewProj);
        DrawJaggedGround(viewProj);
        DrawDuelHUD();
    }

    void Renderer::DrawDuelHUD()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        float centerX = w * 0.5f;

        float barW = w * 0.27f;
        float barH = 15.0f;
        float barY = 48.0f;
        float gapFromCenter = 56.0f;
        float slant = 14.0f;

        float leftBarX = centerX - gapFromCenter - barW;
        float rightBarX = centerX + gapFromCenter;

        float portSize   = 96.0f;
        float portY      = 12.0f;
        float leftPortX  = leftBarX - portSize - 10.0f;
        float rightPortX = rightBarX + barW + 10.0f;

        glm::vec4 obsidian(0.04f, 0.03f, 0.03f, 0.94f);
        glm::vec4 goldTrim(0.86f, 0.68f, 0.30f, 0.95f);
        glm::vec4 goldText(0.98f, 0.90f, 0.66f, 1.0f);
        glm::vec4 trackDark(0.11f, 0.05f, 0.04f, 0.92f);
        glm::vec4 drainGhost(0.98f, 0.88f, 0.55f, 0.95f);
        glm::vec4 hpDeep(0.78f, 0.12f, 0.05f, 1.0f);
        glm::vec4 hpBright(0.98f, 0.38f, 0.10f, 0.92f);
        glm::vec4 energyCyan(0.28f, 0.85f, 1.0f, 0.95f);
        glm::vec4 wrathGold(1.0f, 0.80f, 0.20f, 1.0f);

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        // ============================================================
        // 1. LARGE SLEEK SQUARE PORTRAIT FRAMES (Obsidian + Gold Trim)
        // ============================================================
        auto drawPortraitFrame = [&](float px, float py, const glm::vec4& trimCol) {
            m_Hud.DrawRect(px - 5.0f, py - 5.0f, portSize + 10.0f, portSize + 10.0f, obsidian);
            m_Hud.DrawRect(px - 3.0f, py - 3.0f, portSize + 6.0f,  portSize + 6.0f,  trimCol);
            m_Hud.DrawRect(px - 1.0f, py - 1.0f, portSize + 2.0f,  portSize + 2.0f,  obsidian);
        };

        drawPortraitFrame(leftPortX,  portY, goldTrim);
        drawPortraitFrame(rightPortX, portY, m_Opponent.IsWrathActive() ? wrathGold : goldTrim);

        // ============================================================
        // 2. ARJUNA HUD (Left — 2 Win Pips for Best-of-3)
        // ============================================================
        float p1Ratio = glm::clamp(m_Arjuna.GetHealth() / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
        float p1Ghost = glm::clamp(m_ArjunaDisplayHealth / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
        float p1Energy = glm::clamp(m_Arjuna.GetAstraEnergy() / 100.0f, 0.0f, 1.0f);

        m_Hud.DrawText("ARJUNA", leftBarX + 12.0f, 18.0f, 20.0f, goldText, false);
        m_Hud.DrawSlantedBar(leftBarX - 4.0f, barY - 3.0f, barW + 8.0f, barH + 6.0f, slant, slant, goldTrim);
        m_Hud.DrawSlantedBar(leftBarX - 2.0f, barY - 1.5f, barW + 4.0f, barH + 3.0f, slant, slant, obsidian);
        m_Hud.DrawSlantedBar(leftBarX, barY, barW, barH, slant, slant, trackDark);

        if (p1Ghost > 0.001f)
            m_Hud.DrawSlantedBar(leftBarX, barY, barW * p1Ghost, barH, slant, slant, drainGhost);
        if (p1Ratio > 0.001f)
        {
            m_Hud.DrawSlantedBar(leftBarX, barY, barW * p1Ratio, barH, slant, slant, hpDeep);
            m_Hud.DrawSlantedBar(leftBarX + 2.0f, barY + 1.0f, std::max(0.0f, barW * p1Ratio - 4.0f), barH * 0.42f, slant * 0.5f, slant * 0.5f, hpBright);
        }

        float subW = barW * 0.66f;
        float subY = barY + barH + 5.0f;
        m_Hud.DrawSlantedBar(leftBarX + 12.0f, subY - 1.0f, subW + 2.0f, 7.0f, 8.0f, 8.0f, obsidian);
        if (p1Energy > 0.001f)
            m_Hud.DrawSlantedBar(leftBarX + 13.0f, subY, subW * p1Energy, 5.0f, 7.0f, 7.0f, energyCyan);

        float pipY = subY + 13.0f;
        for (int i = 0; i < 2; ++i)
        {
            float px = (leftBarX + barW) - 28.0f - i * 30.0f;
            bool won = (i < m_ArjunaWins);
            m_Hud.DrawSlantedBar(px - 2.0f, pipY - 1.5f, 24.0f, 9.0f, 6.0f, 6.0f, goldTrim);
            m_Hud.DrawSlantedBar(px, pipY, 20.0f, 6.0f, 5.0f, 5.0f, won ? energyCyan : obsidian);
        }

        if (!m_Arjuna.HasWeapon() && !m_RoundOver && m_SuryaPhase == SuryaCinematicPhase::None)
        {
            if (std::abs(m_Arjuna.GetPosition().x - m_Arjuna.GetDroppedWeaponPos().x) < 1.15f)
            {
                m_Hud.DrawText("PRESS E TO PICK UP SWORD", centerX, h * 0.76f, 16.0f, goldText, true);
            }
        }

        // ============================================================
        // 3. KARNA HUD (Right — 2 Win Pips + 15s Draining Golden Health Bar)
        // ============================================================
        float p2Ratio = glm::clamp(m_Opponent.GetHealth() / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);
        float p2Ghost = glm::clamp(m_KarnaDisplayHealth / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);

        m_Hud.DrawText("KARNA", rightBarX + barW - 96.0f, 18.0f, 20.0f, m_Opponent.IsWrathActive() ? wrathGold : goldText, false);
        m_Hud.DrawSlantedBar(rightBarX - 4.0f, barY - 3.0f, barW + 8.0f, barH + 6.0f, -slant, -slant, m_Opponent.IsWrathActive() ? wrathGold : goldTrim);
        m_Hud.DrawSlantedBar(rightBarX - 2.0f, barY - 1.5f, barW + 4.0f, barH + 3.0f, -slant, -slant, obsidian);
        m_Hud.DrawSlantedBar(rightBarX, barY, barW, barH, -slant, -slant, trackDark);

        float p2GhostW = barW * p2Ghost;
        float p2FillW = barW * p2Ratio;
        if (p2Ghost > 0.001f)
            m_Hud.DrawSlantedBar(rightBarX + (barW - p2GhostW), barY, p2GhostW, barH, -slant, -slant, drainGhost);
        if (p2Ratio > 0.001f)
        {
            m_Hud.DrawSlantedBar(rightBarX + (barW - p2FillW), barY, p2FillW, barH, -slant, -slant, m_Opponent.IsWrathActive() ? wrathGold : hpDeep);
            m_Hud.DrawSlantedBar(rightBarX + (barW - p2FillW) + 2.0f, barY + 1.0f, std::max(0.0f, p2FillW - 4.0f), barH * 0.42f, -slant * 0.5f, -slant * 0.5f, m_Opponent.IsWrathActive() ? goldText : hpBright);
        }

        m_Hud.DrawSlantedBar(rightBarX + (barW - subW) - 14.0f, subY - 1.0f, subW + 2.0f, 7.0f, -8.0f, -8.0f, obsidian);
        if (m_Opponent.IsWrathActive())
        {
            int wrathSecs = static_cast<int>(std::ceil(m_Opponent.GetWrathTimer()));
            m_Hud.DrawText("SURVIVE " + std::to_string(wrathSecs), rightBarX + 8.0f, subY + 12.0f, 14.0f, wrathGold, false);
        }

        for (int i = 0; i < 2; ++i)
        {
            float px = rightBarX + 6.0f + i * 30.0f;
            bool won = (i < m_KarnaWins);
            m_Hud.DrawSlantedBar(px - 2.0f, pipY - 1.5f, 24.0f, 9.0f, -6.0f, -6.0f, goldTrim);
            m_Hud.DrawSlantedBar(px, pipY, 20.0f, 6.0f, -5.0f, -5.0f, won ? hpBright : obsidian);
        }

        // ============================================================
        // 4. CENTER BEVELED TIMER MEDALLION
        // ============================================================
        float medW = 86.0f;
        float medH = 54.0f;
        float medX = centerX - medW * 0.5f;
        float medY = 16.0f;
        m_Hud.DrawSlantedBar(medX - 2.0f, medY - 2.0f, medW + 4.0f, medH + 4.0f, 10.0f, -10.0f, goldTrim);
        m_Hud.DrawSlantedBar(medX, medY, medW, medH, 9.0f, -9.0f, obsidian);

        int secs = static_cast<int>(std::ceil(m_RoundTimer));
        std::string timerStr = (secs < 10 ? "0" : "") + std::to_string(secs);
        m_Hud.DrawText(timerStr, centerX, 24.0f, 36.0f, goldText, true);

        // ============================================================
        // 5. COMBO COUNTERS
        // ============================================================
        auto drawComboWidget = [&](int hits, float timer, bool leftSide, const glm::vec4& accent) {
            if (hits < 2 || timer <= 0.0f) return;
            float cx = leftSide ? 68.0f : (w - 230.0f);
            float cy = 128.0f;
            float decay = glm::clamp(timer / 2.15f, 0.0f, 1.0f);

            std::string rank = "STRIKE";
            if (hits >= 5)      rank = "DIVINE";
            else if (hits >= 4) rank = "SAVAGE";
            else if (hits >= 3) rank = "BRUTAL";

            m_Hud.DrawSlantedBar(cx - 14.0f, cy - 8.0f, 178.0f, 62.0f, 12.0f, 12.0f, glm::vec4(0.04f, 0.03f, 0.03f, 0.78f));
            m_Hud.DrawSlantedBar(cx - 14.0f, cy + 50.0f, 178.0f * decay, 4.0f, 6.0f, 6.0f, accent);
            m_Hud.DrawText(std::to_string(hits) + " HITS", cx, cy, 28.0f, goldText, false);
            m_Hud.DrawText(rank, cx + 4.0f, cy + 31.0f, 14.0f, accent, false);
        };

        drawComboWidget(m_ArjunaCombo, m_ArjunaComboTimer, true, energyCyan);
        drawComboWidget(m_KarnaCombo,  m_KarnaComboTimer,  false, wrathGold);

        // ============================================================
        // 6. CINEMATIC BANNERS & TYPEWRITER WARNING
        // ============================================================
        if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory)
        {
            float bannerY = h * 0.36f;
            m_Hud.DrawRect(0.0f, bannerY - 4.0f, w, 2.0f, goldTrim);
            m_Hud.DrawRect(0.0f, bannerY - 2.0f, w, 72.0f, glm::vec4(0.03f, 0.02f, 0.02f, 0.72f));
            m_Hud.DrawRect(0.0f, bannerY + 70.0f, w, 2.0f, goldTrim);
            m_Hud.DrawText("YOU WON!", centerX, bannerY + 16.0f, 36.0f, goldText, true);
        }
        else if (m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
        {
            const std::string line1 = "THE SUN DOES NOT SET ON A TRUE WARRIOR";
            const std::string line2 = "THE FIGHT IS NOT OVER!";

            size_t chars1 = std::min(line1.size(), static_cast<size_t>(m_SuryaPhaseTimer * 18.0f));
            size_t chars2 = (m_SuryaPhaseTimer > 2.4f)
                ? std::min(line2.size(), static_cast<size_t>((m_SuryaPhaseTimer - 2.4f) * 18.0f))
                : 0;

            float bannerY = h * 0.34f;
            m_Hud.DrawRect(0.0f, bannerY - 4.0f, w, 2.0f, goldTrim);
            m_Hud.DrawRect(0.0f, bannerY - 2.0f, w, 92.0f, glm::vec4(0.02f, 0.01f, 0.01f, 0.82f));
            m_Hud.DrawRect(0.0f, bannerY + 90.0f, w, 2.0f, goldTrim);

            m_Hud.DrawText(line1.substr(0, chars1), centerX, bannerY + 14.0f, 22.0f, goldText, true);
            if (chars2 > 0)
            {
                m_Hud.DrawText(line2.substr(0, chars2), centerX, bannerY + 48.0f, 26.0f, wrathGold, true);
            }
        }
        else if (m_RoundIntroTimer > 0.0f || m_RoundOver)
        {
            float bannerY = h * 0.36f;
            m_Hud.DrawRect(0.0f, bannerY - 4.0f, w, 2.0f, goldTrim);
            m_Hud.DrawRect(0.0f, bannerY - 2.0f, w, 72.0f, glm::vec4(0.03f, 0.02f, 0.02f, 0.72f));
            m_Hud.DrawRect(0.0f, bannerY + 70.0f, w, 2.0f, goldTrim);
            m_Hud.DrawText(m_BannerText, centerX, bannerY + 14.0f, 34.0f, goldText, true);
            if (m_MatchOver)
            {
                m_Hud.DrawText("PRESS R FOR REMATCH", centerX, bannerY + 50.0f, 14.0f, wrathGold, true);
            }
        }

        m_Hud.End();

        // ============================================================
        // 7. DRAW LARGE CHARACTER PORTRAITS INSIDE THE FRAMES
        // ============================================================
        m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
        if (m_ArjunaSprites.HasPortrait)
            m_SpriteRenderer.DrawTexture(m_ArjunaSprites.Portrait, leftPortX, portY, portSize, portSize);
        else if (m_ArjunaSprites.Set.Head)
            m_SpriteRenderer.DrawTexture(m_ArjunaSprites.Head, leftPortX, portY, portSize, portSize);

        if (m_KarnaSprites.HasPortrait)
            m_SpriteRenderer.DrawTexture(m_KarnaSprites.Portrait, rightPortX, portY, portSize, portSize);
        else if (m_KarnaSprites.Set.Head)
            m_SpriteRenderer.DrawTexture(m_KarnaSprites.Head, rightPortX, portY, portSize, portSize);
        m_SpriteRenderer.End();
    }

    void Renderer::EndFrame()
    {
    }

    void Renderer::Shutdown()
    {
        if (!m_Initialized) return;

        m_Hud.Shutdown();
        m_SpriteRenderer.Shutdown();
        m_KurukshetraBg.Destroy();

        m_ArjunaSprites.DestroyAll();
        m_KarnaSprites.DestroyAll();

        if (m_SpriteQuadVBO != 0) glDeleteBuffers(1, &m_SpriteQuadVBO);
        if (m_SpriteQuadVAO != 0) glDeleteVertexArrays(1, &m_SpriteQuadVAO);
        m_SpriteQuadVBO = 0;
        m_SpriteQuadVAO = 0;

        m_ArjunaBladeMesh.Destroy();
        m_KarnaBladeMesh.Destroy();
        m_HeadProfileMesh.Destroy();
        m_Torso2DMesh.Destroy();
        m_Dhoti2DMesh.Destroy();
        m_UpperArm2DMesh.Destroy();
        m_Forearm2DMesh.Destroy();
        m_Thigh2DMesh.Destroy();
        m_Calf2DMesh.Destroy();
        m_Foot2DMesh.Destroy();
        m_JointCircleMesh.Destroy();
        m_CubeMesh.Destroy();

        m_LitShader.Destroy();
        m_SilhouetteShader.Destroy();
        m_SpriteSilShader.Destroy();

        m_Initialized = false;
    }
}