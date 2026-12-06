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
    namespace
    {
        constexpr float kFixedTimestep = 1.0f / 60.0f;
    }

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

        m_Sound.Initialize();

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
        m_SimAccumulator = 0.0f;
        m_SimTimeSeconds = 0.0f;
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
        m_IsPaused = false;
        m_BloodDrops.clear();
        m_Sound.RestartBgm();
        StartRound();
    }

    void Renderer::StartRound()
    {
        m_Sound.StopKarnaTheme();
        m_Sound.StopArjunaTheme(false);
        m_Sound.SetMixState(AudioMixState::NormalCombat);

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

        m_SuryaPhase = SuryaCinematicPhase::None;
        m_SuryaPhaseTimer = 0.0f;

        m_PashupataPhase = PashupataPhase::None;
        m_PashupataTimer = 0.0f;
        m_PashupataStrikesDone = 0;
        m_LightningFlashTimer = 0.0f;
        m_NextBoltTimer = 0.0f;

        m_FinisherPhase = FinisherPhase::None;
        m_FinisherTimer = 0.0f;
        m_FinisherPiercePlayed = false;
        m_CrimsonFlashTimer = 0.0f;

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

    void Renderer::StartMatchFinisher(bool arjunaWon)
    {
        m_Sound.StopKarnaTheme();
        m_Sound.StopArjunaTheme(false);
        m_Sound.SetMixState(AudioMixState::FinisherCutscene);

        m_ArjunaWonMatch = arjunaWon;
        m_FinisherPhase = FinisherPhase::KneelDialogue;
        m_FinisherTimer = 0.0f;
        m_FinisherPiercePlayed = false;
        m_RoundOver = false;
        m_MatchOver = false;

        Fighter& winner = arjunaWon ? m_Arjuna : m_Opponent;
        Fighter& loser  = arjunaWon ? m_Opponent : m_Arjuna;

        loser.TriggerKneelDefeat();
        winner.ForceUnsheatheIdle();
        winner.SetFacing(loser.GetPosition().x >= winner.GetPosition().x ? 1 : -1);
        loser.SetFacing(winner.GetPosition().x >= loser.GetPosition().x ? 1 : -1);
    }

    void Renderer::PollInputs(float deltaTime)
    {
        const bool* keys = SDL_GetKeyboardState(nullptr);

        bool curPause = keys[SDL_SCANCODE_P] || keys[SDL_SCANCODE_ESCAPE];
        if (curPause && !m_PrevPauseKey)
        {
            m_IsPaused = !m_IsPaused;
            m_Sound.UpdateMusic(deltaTime, m_IsPaused);
        }
        m_PrevPauseKey = curPause;

        m_Sound.UpdateMusic(deltaTime, m_IsPaused);

        bool curMute    = keys[SDL_SCANCODE_M];
        bool curMusDown = keys[SDL_SCANCODE_LEFTBRACKET];
        bool curMusUp   = keys[SDL_SCANCODE_RIGHTBRACKET];
        bool curSfxDown = keys[SDL_SCANCODE_COMMA];
        bool curSfxUp   = keys[SDL_SCANCODE_PERIOD];

        if (curMute && !m_PrevMuteKey)
        {
            m_Sound.ToggleMusicMute();
            m_AudioToastText = m_Sound.IsMusicMuted() ? "MUSIC MUTED" : "MUSIC ON";
            m_AudioToastTimer = 1.6f;
        }
        if (curMusDown && !m_PrevMusDown)
        {
            m_Sound.AdjustMusicVolume(-0.10f);
            m_AudioToastText = "MUSIC VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetMusicVolume() * 100.0f)));
            m_AudioToastTimer = 1.6f;
        }
        if (curMusUp && !m_PrevMusUp)
        {
            m_Sound.AdjustMusicVolume(0.10f);
            m_AudioToastText = "MUSIC VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetMusicVolume() * 100.0f)));
            m_AudioToastTimer = 1.6f;
        }
        if (curSfxDown && !m_PrevSfxDown)
        {
            m_Sound.AdjustSfxVolume(-0.10f);
            m_AudioToastText = "SFX VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetSfxVolume() * 100.0f)));
            m_AudioToastTimer = 1.6f;
        }
        if (curSfxUp && !m_PrevSfxUp)
        {
            m_Sound.AdjustSfxVolume(0.10f);
            m_AudioToastText = "SFX VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetSfxVolume() * 100.0f)));
            m_AudioToastTimer = 1.6f;
        }

        m_PrevMuteKey = curMute;
        m_PrevMusDown = curMusDown;
        m_PrevMusUp   = curMusUp;
        m_PrevSfxDown = curSfxDown;
        m_PrevSfxUp   = curSfxUp;

        if (m_AudioToastTimer > 0.0f)
            m_AudioToastTimer = std::max(0.0f, m_AudioToastTimer - deltaTime);

        if (keys[SDL_SCANCODE_R])
        {
            ResetMatch();
            return;
        }

        if (m_IsPaused) return;

        bool curJ     = keys[SDL_SCANCODE_J];
        bool curK     = keys[SDL_SCANCODE_K];
        bool curI     = keys[SDL_SCANCODE_I];
        bool curU     = keys[SDL_SCANCODE_U];
        bool curQ     = keys[SDL_SCANCODE_Q];
        bool curE     = keys[SDL_SCANCODE_E];
        bool curSpace = keys[SDL_SCANCODE_SPACE];
        bool curUp    = (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);

        if (curJ && !m_PrevJ)         m_PendingJ = true;
        if (curK && !m_PrevK)         m_PendingK = true;
        if (curI && !m_PrevI)         m_PendingI = true;
        if (curU && !m_PrevU)         m_PendingU = true;
        if (curQ && !m_PrevQ)         m_PendingQ = true;
        if (curE && !m_PrevE)         m_PendingE = true;
        if (curSpace && !m_PrevSpace) m_PendingSpace = true;
        if (curUp && !m_PrevUp)       m_PendingUp = true;

        m_PrevJ = curJ;
        m_PrevK = curK;
        m_PrevI = curI;
        m_PrevU = curU;
        m_PrevQ = curQ;
        m_PrevE = curE;
        m_PrevSpace = curSpace;
        m_PrevUp = curUp;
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

        if (m_PashupataPhase == PashupataPhase::Meditate)
        {
            midX = p1.x;
            targetZ = (m_PashupataTimer < 3.0f) ? 4.30f : 6.00f;
        }
        else if (m_PashupataPhase == PashupataPhase::LightningStrike)
        {
            midX = glm::mix(p2.x, (p1.x + p2.x) * 0.5f, 0.35f);
            targetZ = 7.20f;
        }
        else if (m_FinisherPhase != FinisherPhase::None)
        {
            midX = (p1.x + p2.x) * 0.5f;
            targetZ = (m_FinisherPhase == FinisherPhase::KneelDialogue) ? 4.30f : 3.95f;
        }
        else if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory || m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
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

        float smoothRate = (m_SuryaPhase != SuryaCinematicPhase::None ||
                            m_FinisherPhase != FinisherPhase::None ||
                            m_PashupataPhase != PashupataPhase::None) ? 3.8f : 7.5f;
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
                if (m_Opponent.TryPickupWeapon())
                    m_Sound.Play(SoundId::SwordWrap, 0.80f);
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
                if (counterRoll == 0)      { m_Opponent.TriggerPunch(false); m_Sound.Play(SoundId::SwingLight, 0.70f); }
                else if (counterRoll == 1) { m_Opponent.TriggerKick(true);   m_Sound.Play(SoundId::SwingLight, 0.70f); }
                else                       { m_Opponent.TriggerKick(false);  m_Sound.Play(SoundId::SwingLight, 0.70f); }
                m_AIMode = 0;
                m_AIDecisionTimer = 0.42f;
                return;
            }
        }

        if (m_AIDecisionTimer <= 0.0f)
        {
            int roll = std::rand() % 100;
            bool wrath = m_Opponent.IsWrathActive();

            if (absDist < 1.55f)
            {
                m_Opponent.SetBlocking(false);
                if (roll < 48)
                {
                    m_Opponent.TriggerPunch(false);
                    m_Sound.Play(SoundId::SwingLight, 0.70f);
                    m_AIMode = 0;
                    m_AIDecisionTimer = wrath ? 0.18f : 0.36f;
                }
                else if (roll < 78)
                {
                    m_Opponent.TriggerKick(false);
                    m_Sound.Play(SoundId::SwingLight, 0.70f);
                    m_AIMode = 0;
                    m_AIDecisionTimer = wrath ? 0.20f : 0.42f;
                }
                else
                {
                    m_Opponent.TriggerKick(true);
                    m_Sound.Play(SoundId::SwingHeavy, 0.75f);
                    m_AIMode = 0;
                    m_AIDecisionTimer = wrath ? 0.24f : 0.38f;
                }
            }
            else if (absDist < 2.65f)
            {
                if (roll < (wrath ? 48 : 26))
                {
                    m_Opponent.SetBlocking(false);
                    m_Opponent.TriggerFrontFlipSlam();
                    m_Sound.Play(SoundId::SwingHeavy, 0.85f);
                    m_AIMode = 0;
                    m_AIDecisionTimer = wrath ? 0.36f : 0.48f;
                }
                else
                {
                    m_AIMode = 1;
                    m_AIDecisionTimer = wrath ? 0.14f : 0.26f;
                }
            }
            else
            {
                m_AIMode = 1;
                m_AIDecisionTimer = wrath ? 0.14f : (0.32f + (std::rand() % 18) * 0.01f);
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

        bool hadWeaponBefore = defender.HasWeapon();
        int nextCombo = isPlayerAttack ? (m_ArjunaCombo + 1) : (m_KarnaCombo + 1);
        HitOutcome outcome = defender.TakeHit(strike, static_cast<float>(attacker.GetFacing()), nextCombo);
        if (outcome == HitOutcome::None) return;

        attacker.MarkAttackLanded();

        if (hadWeaponBefore && !defender.HasWeapon())
        {
            m_Sound.Play(SoundId::SwordDrop, 0.88f);
        }

        if (defender.ConsumeFirstDefeat())
        {
            m_SuryaPhase = SuryaCinematicPhase::FakeVictory;
            m_SuryaPhaseTimer = 0.0f;
            m_SlowMoTimer = 0.65f;
            m_HitStopTimer = 0.12f;
            m_CameraShake = 0.32f;
            m_Arjuna.TriggerVictory();
            m_Sound.Play(SoundId::HitHeavy, 0.95f);
            return;
        }

        if (outcome == HitOutcome::Parried)
        {
            attacker.ApplyParryStagger(-static_cast<float>(attacker.GetFacing()));
            m_HitStopTimer = 0.08f;
            m_SlowMoTimer = 0.16f;
            m_CameraShake = 0.22f;
            m_Sound.Play(SoundId::ParryRing, 1.0f);
            glm::vec3 clashPoint = (attacker.GetPosition() + defender.GetPosition()) * 0.5f + glm::vec3(0.0f, 1.0f, 0.06f);
            SpawnHitSparks(clashPoint, glm::vec3(1.0f, 0.96f, 0.60f), 32, 1.55f);
            return;
        }

        if (outcome == HitOutcome::Blocked)
        {
            m_HitStopTimer = 0.025f;
            m_CameraShake = 0.08f;
            m_Sound.Play(SoundId::SwordClash, 0.88f);
            glm::vec3 clashPoint = (attacker.GetPosition() + defender.GetPosition()) * 0.5f + glm::vec3(0.0f, 0.98f, 0.06f);
            SpawnHitSparks(clashPoint, glm::vec3(1.0f, 0.88f, 0.45f), 16, 1.05f);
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

        m_HitStopTimer = strike.IsHeavy ? 0.060f : 0.030f;
        m_CameraShake = strike.IsHeavy ? 0.28f : 0.12f;

        SpawnHitSparks(strike.WorldPos, sparkColor, strike.IsHeavy ? 26 : 15, strike.IsHeavy ? 1.35f : 1.0f);

        FighterState atkState = attacker.GetState();
        bool isKick = (atkState == FighterState::KickCombo || atkState == FighterState::LowSweep || atkState == FighterState::JumpKick);

        if (isKick)
        {
            m_Sound.Play(SoundId::Kick, 0.90f);
        }
        else if (!attacker.HasWeapon())
        {
            m_Sound.Play((activeCombo % 2 == 0 || strike.IsHeavy) ? SoundId::Punch2 : SoundId::Punch, 0.92f);
        }
        else if (strike.IsHeavy)
        {
            m_Sound.Play(SoundId::HitHeavy, 0.95f);
        }
        else
        {
            m_Sound.Play(m_Sound.HasCustomSound(SoundId::HitFlesh) ? SoundId::HitFlesh : SoundId::SwordClash, 0.85f);
        }

        if (activeCombo >= 2)
        {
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
            float life = 0.20f + (static_cast<float>(std::rand() % 100) / 360.0f);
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
            float rx = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 2.6f;
            float ry = (static_cast<float>(std::rand() % 200) / 100.0f) * 1.6f + 0.35f;
            float life = 0.22f + (static_cast<float>(std::rand() % 100) / 400.0f);
            m_Particles.push_back({ origin, glm::vec3(rx, ry, 0.0f), glm::vec3(0.24f, 0.16f, 0.09f), life, life, 0.075f });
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
        if (m_IsPaused) return;

        if (m_CameraShake > 0.0f)
            m_CameraShake = std::max(0.0f, m_CameraShake - deltaTime * 2.8f);
        if (m_CrimsonFlashTimer > 0.0f)
            m_CrimsonFlashTimer = std::max(0.0f, m_CrimsonFlashTimer - deltaTime);
        if (m_LightningFlashTimer > 0.0f)
            m_LightningFlashTimer = std::max(0.0f, m_LightningFlashTimer - deltaTime);

        float drainRate = 38.0f * deltaTime;
        if (m_ArjunaDisplayHealth > m_Arjuna.GetHealth())
            m_ArjunaDisplayHealth = std::max(m_Arjuna.GetHealth(), m_ArjunaDisplayHealth - drainRate);
        else
            m_ArjunaDisplayHealth = m_Arjuna.GetHealth();

        if (m_Opponent.IsWrathActive())
            m_KarnaDisplayHealth = m_Opponent.GetHealth();
        else if (m_KarnaDisplayHealth > m_Opponent.GetHealth())
            m_KarnaDisplayHealth = std::max(m_Opponent.GetHealth(), m_KarnaDisplayHealth - drainRate);
        else
            m_KarnaDisplayHealth = m_Opponent.GetHealth();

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

        // Only award Arjuna the win if the round/finisher isn't already over
        if (!m_RoundOver && m_FinisherPhase == FinisherPhase::None && m_Opponent.ConsumeSuryaExpired())
        {
            m_Sound.StopKarnaTheme();
            m_ArjunaWins++;
            if (m_ArjunaWins >= 2)
            {
                StartMatchFinisher(true);
            }
            else
            {
                m_RoundOver = true;
                m_SlowMoTimer = 1.25f;
                m_HitStopTimer = 0.14f;
                m_CameraShake = 0.40f;
                m_Arjuna.TriggerVictory();
                m_RoundEndTimer = 3.20f;
                m_BannerText = "ARJUNA WINS ROUND " + std::to_string(m_CurrentRound);
            }
        }

        if (m_Arjuna.ConsumeAstraWrathExpired())
            m_Sound.StopArjunaTheme(m_Opponent.IsWrathActive());

        if (m_Arjuna.IsAstraWrathActive() && m_Opponent.IsWrathActive() && m_PashupataPhase == PashupataPhase::None)
            m_Sound.SetMixState(AudioMixState::BothWrath);

        float simDt = deltaTime;
        if (m_SlowMoTimer > 0.0f)
        {
            m_SlowMoTimer = std::max(0.0f, m_SlowMoTimer - deltaTime);
            simDt = deltaTime * 0.28f;
        }

        m_SimTimeSeconds += simDt;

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

        // ============================================================
        // ARJUNA'S PASHUPATASTRA: 6s PADMASANA + 2.5s SKY LIGHTNING + 11.5s WRATH
        // ============================================================
        if (m_PashupataPhase != PashupataPhase::None)
        {
            m_PashupataTimer += deltaTime;

            float dx = m_Opponent.GetPosition().x - m_Arjuna.GetPosition().x;
            float pushDir = (dx >= 0.0f) ? 1.0f : -1.0f;
            if (std::abs(dx) < 4.2f)
            {
                m_Opponent.SetPositionX(m_Opponent.GetPosition().x + pushDir * 6.5f * deltaTime);
            }

            if (m_PashupataPhase == PashupataPhase::Meditate)
            {
                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime * 0.15f, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                m_NextBoltTimer -= deltaTime;
                if (m_NextBoltTimer <= 0.0f)
                {
                    m_NextBoltTimer = 0.55f + (std::rand() % 20) * 0.01f;
                    m_BoltSeed = std::rand() + 1;
                    m_LightningFlashTimer = 0.22f;
                    m_CameraShake = 0.18f;
                    SpawnHitSparks(m_Arjuna.GetPosition() + glm::vec3(0.0f, 0.95f, 0.05f), glm::vec3(0.45f, 0.95f, 1.0f), 14, 1.15f);
                    SpawnDustPuff(glm::vec3(m_Arjuna.GetPosition().x, -1.26f, 0.04f), 6);
                }

                if (m_PashupataTimer >= 6.00f)
                {
                    m_PashupataPhase = PashupataPhase::LightningStrike;
                    m_PashupataTimer = 0.0f;
                    m_PashupataStrikesDone = 0;
                }
            }
            else if (m_PashupataPhase == PashupataPhase::LightningStrike)
            {
                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                float nextStrikeTime = 0.20f + m_PashupataStrikesDone * 0.75f;
                if (m_PashupataStrikesDone < 3 && m_PashupataTimer >= nextStrikeTime)
                {
                    m_PashupataStrikesDone++;
                    m_BoltSeed = std::rand() + 1;
                    m_LightningFlashTimer = 0.36f;
                    m_CameraShake = 0.58f;
                    m_HitStopTimer = 0.12f;
                    m_Sound.Play(SoundId::HitHeavy, 1.0f);
                    m_Sound.Play(SoundId::HitFlesh, 0.90f);
                    SpawnHitSparks(m_Opponent.GetPosition() + glm::vec3(0.0f, 0.95f, 0.05f), glm::vec3(0.40f, 0.95f, 1.0f), 40, 1.75f);

                    if (m_Opponent.IsWrathActive())
                    {
                        m_Opponent.ReduceWrathTimer(2.0f);
                    }
                    else
                    {
                        bool isFinalBolt = (m_PashupataStrikesDone == 3);
                        StrikeInfo bolt{ m_Opponent.GetPosition(), 2.5f, 15.0f, 5.5f, isFinalBolt, false, false, true };
                        m_Opponent.TakeHit(bolt, pushDir, 3);
                        if (m_Opponent.ConsumeFirstDefeat())
                        {
                            m_PashupataPhase = PashupataPhase::None;
                            m_Arjuna.StartAstraWrath(11.5f);
                            m_SuryaPhase = SuryaCinematicPhase::FakeVictory;
                            m_SuryaPhaseTimer = 0.0f;
                            m_Arjuna.TriggerVictory();
                            return;
                        }
                    }
                }

                if (m_PashupataTimer >= 2.50f)
                {
                    m_PashupataPhase = PashupataPhase::None;
                    m_Arjuna.StartAstraWrath(11.5f);
                    if (m_Opponent.IsWrathActive())
                        m_Sound.SetMixState(AudioMixState::BothWrath);
                }
            }

            UpdateDynamicCamera(deltaTime);
            return;
        }

        // ============================================================
        // MATCH-ENDING KNEELING EXECUTION CUTSCENE
        // ============================================================
        if (m_FinisherPhase != FinisherPhase::None)
        {
            m_FinisherTimer += deltaTime;
            Fighter& winner = m_ArjunaWonMatch ? m_Arjuna : m_Opponent;
            Fighter& loser  = m_ArjunaWonMatch ? m_Opponent : m_Arjuna;

            if (m_FinisherPhase == FinisherPhase::KneelDialogue)
            {
                winner.Update(deltaTime, m_SimTimeSeconds, loser.GetPosition().x);
                loser.Update(deltaTime, m_SimTimeSeconds, winner.GetPosition().x);
                if (m_FinisherTimer >= 3.20f)
                {
                    m_FinisherPhase = FinisherPhase::WalkAndPierce;
                    m_FinisherTimer = 0.0f;
                }
            }
            else if (m_FinisherPhase == FinisherPhase::WalkAndPierce)
            {
                float dx = loser.GetPosition().x - winner.GetPosition().x;
                float dir = (dx >= 0.0f) ? 1.0f : -1.0f;

                if (winner.GetState() != FighterState::ExecuteFinisher)
                {
                    if (std::abs(dx) > 1.15f)
                    {
                        winner.Move(dir * 0.85f, deltaTime);
                    }
                    else
                    {
                        winner.Move(0.0f, deltaTime);
                        winner.TriggerExecuteFinisher();
                        m_FinisherTimer = 0.0f;
                        m_Sound.Play(SoundId::SwingHeavy, 0.90f);
                    }
                }
                else
                {
                    if (!m_FinisherPiercePlayed && m_FinisherTimer >= 0.55f)
                    {
                        m_FinisherPiercePlayed = true;
                        m_Sound.Play(SoundId::FinisherPierce, 1.0f);
                        m_Sound.Play(SoundId::HitHeavy, 0.95f);
                        m_Sound.Play(SoundId::HitFlesh, 0.90f);
                        m_CameraShake = 0.55f;
                        m_HitStopTimer = 0.16f;
                        m_CrimsonFlashTimer = 0.35f;

                        glm::vec3 impactPos = loser.GetPosition() + glm::vec3(0.0f, 0.65f, 0.06f);
                        SpawnHitSparks(impactPos, glm::vec3(1.0f, 0.25f, 0.12f), 36, 1.45f);
                        SpawnBloodDrops(impactPos, dir, 24);
                    }

                    if (m_FinisherTimer >= 1.55f)
                    {
                        m_FinisherPhase = FinisherPhase::HoldImpact;
                        m_FinisherTimer = 0.0f;
                        m_RoundOver = true;
                        m_MatchOver = true;
                        m_BannerText = m_ArjunaWonMatch ? "ARJUNA CONQUERS KURUKSHETRA" : "KARNA PREVAILS";
                    }
                }

                winner.Update(deltaTime, m_SimTimeSeconds, loser.GetPosition().x);
                loser.Update(deltaTime, m_SimTimeSeconds, winner.GetPosition().x);
            }
            else if (m_FinisherPhase == FinisherPhase::HoldImpact)
            {
                winner.Update(deltaTime, m_SimTimeSeconds, loser.GetPosition().x);
                loser.Update(deltaTime, m_SimTimeSeconds, winner.GetPosition().x);
            }

            UpdateDynamicCamera(deltaTime);
            return;
        }

        // ============================================================
        // 3-STAGE SURYA RESURRECTION CINEMATIC
        // ============================================================
        if (m_SuryaPhase != SuryaCinematicPhase::None)
        {
            m_SuryaPhaseTimer += deltaTime;

            if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory)
            {
                m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);
                if (m_Arjuna.ConsumeSheatheSound()) m_Sound.Play(SoundId::SwordWrap, 0.90f);

                if (m_SuryaPhaseTimer >= 2.80f)
                {
                    m_SuryaPhase = SuryaCinematicPhase::TypingWarning;
                    m_SuryaPhaseTimer = 0.0f;
                    m_Arjuna.ForceUnsheatheIdle();
                    m_Sound.SetMixState(AudioMixState::ResurrectionSilence);
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
            {
                float awayDir = (m_Arjuna.GetPosition().x <= m_Opponent.GetPosition().x) ? -1.0f : 1.0f;
                float lookTargetX = m_Opponent.GetPosition().x;

                if (m_SuryaPhaseTimer < 1.60f)
                {
                    m_Arjuna.SetFacing(awayDir > 0.0f ? 1 : -1);
                    m_Arjuna.Move(awayDir * 0.45f, deltaTime);
                    lookTargetX = m_Arjuna.GetPosition().x + awayDir * 5.0f;
                }
                else
                {
                    m_Arjuna.Move(0.0f, deltaTime);
                    m_Arjuna.SetFacing(awayDir > 0.0f ? -1 : 1);
                }

                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, lookTargetX);
                m_Opponent.Update(deltaTime, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                if (m_SuryaPhaseTimer >= 4.80f)
                {
                    m_SuryaPhase = SuryaCinematicPhase::LightBeamAscension;
                    m_SuryaPhaseTimer = 0.0f;
                    m_Opponent.TriggerSuryaAscension();
                    m_Sound.StartKarnaTheme();
                    m_Sound.Play(SoundId::SuryaBeam, 1.0f);
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::LightBeamAscension)
            {
                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                glm::vec3 dustPos;
                if (m_Opponent.ConsumeLandingDust(dustPos))
                {
                    SpawnDustPuff(dustPos, 18);
                    m_Sound.Play(SoundId::FootstepDust, 0.80f);
                }

                if (!m_Opponent.IsAwakening())
                {
                    m_SuryaPhase = SuryaCinematicPhase::None;
                    m_CameraShake = 0.35f;
                    m_Sound.SetMixState(m_Arjuna.IsAstraWrathActive() ? AudioMixState::BothWrath : AudioMixState::KarnaWrath);
                }
            }

            UpdateDynamicCamera(deltaTime);
            return;
        }

        if (m_RoundIntroTimer > 0.0f)
        {
            m_RoundIntroTimer = std::max(0.0f, m_RoundIntroTimer - deltaTime);
            if (m_RoundIntroTimer < 0.55f) m_BannerText = "FIGHT!";
            m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
            m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);
            UpdateDynamicCamera(deltaTime);
            return;
        }

        if (m_RoundOver)
        {
            m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
            m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

            if (m_Arjuna.ConsumeSheatheSound() || m_Opponent.ConsumeSheatheSound())
                m_Sound.Play(SoundId::SwordWrap, 0.90f);

            glm::vec3 dustPos;
            if (m_Arjuna.ConsumeLandingDust(dustPos))   { SpawnDustPuff(dustPos, 14); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
            if (m_Opponent.ConsumeLandingDust(dustPos)) { SpawnDustPuff(dustPos, 14); m_Sound.Play(SoundId::FootstepDust, 0.65f); }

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
            bool arjunaAhead = (m_Arjuna.GetHealth() >= m_Opponent.GetHealth());
            if (arjunaAhead)
            {
                m_ArjunaWins++;
                if (m_ArjunaWins >= 2)
                {
                    StartMatchFinisher(true);
                }
                else
                {
                    m_RoundOver = true;
                    m_Arjuna.TriggerVictory();
                    m_RoundEndTimer = 3.20f;
                    m_BannerText = "TIME OVER - ARJUNA WINS ROUND";
                }
            }
            else
            {
                m_KarnaWins++;
                if (m_KarnaWins >= 2)
                {
                    StartMatchFinisher(false);
                }
                else
                {
                    m_RoundOver = true;
                    m_Opponent.TriggerVictory();
                    m_RoundEndTimer = 3.20f;
                    m_BannerText = "TIME OVER - KARNA WINS ROUND";
                }
            }
            return;
        }

        const bool* keys = SDL_GetKeyboardState(nullptr);
        float moveDir = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]  || keys[SDL_SCANCODE_A]) moveDir -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) moveDir += 1.0f;
        bool holdingDown = (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]);
        bool holdingForward = (moveDir * static_cast<float>(m_Arjuna.GetFacing()) > 0.5f);

        m_Arjuna.SetBlocking(keys[SDL_SCANCODE_L]);
        m_Arjuna.SetCrouching(holdingDown);
        m_Arjuna.Move(moveDir, simDt);

        if (m_PendingQ && m_Arjuna.GetAstraEnergy() >= 100.0f)
        {
            m_Arjuna.ConsumeFullEnergy();
            m_PashupataPhase = PashupataPhase::Meditate;
            m_PashupataTimer = 0.0f;
            m_PashupataStrikesDone = 0;
            m_NextBoltTimer = 0.35f;
            m_Arjuna.TriggerPashupataMeditate();
            m_Sound.StartArjunaTheme();
            m_PendingQ = false;
            return;
        }

        if (m_PendingE)
        {
            if (m_Arjuna.TryPickupWeapon()) m_Sound.Play(SoundId::SwordWrap, 0.85f);
        }
        if (m_PendingUp)    m_Arjuna.TriggerJump(moveDir);
        if (m_PendingU)     { m_Arjuna.TriggerFrontFlipSlam(); m_Sound.Play(SoundId::SwingHeavy, 0.85f); }
        if (m_PendingSpace)
        {
            if (holdingForward) { m_Arjuna.TriggerFrontFlipSlam(); m_Sound.Play(SoundId::SwingHeavy, 0.85f); }
            else                { m_Arjuna.TriggerBackflip();      m_Sound.Play(SoundId::SwingLight, 0.65f); }
        }
        if (m_PendingJ) { m_Arjuna.TriggerPunch(holdingDown); m_Sound.Play(SoundId::SwingLight, 0.72f); }
        if (m_PendingK) { m_Arjuna.TriggerKick(holdingDown);  m_Sound.Play(SoundId::SwingLight, 0.72f); }
        if (m_PendingI) { m_Arjuna.TriggerAstralDash();       m_Sound.Play(SoundId::SwingHeavy, 0.90f); }

        m_PendingJ = m_PendingK = m_PendingI = m_PendingU = m_PendingQ = false;
        m_PendingE = m_PendingSpace = m_PendingUp = false;

        UpdateKarnaAI(simDt);

        m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
        m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

        if (!m_Arjuna.IsAirborne() && !m_Opponent.IsAirborne() &&
            m_Arjuna.GetState() != FighterState::Defeated &&
            m_Opponent.GetState() != FighterState::Defeated)
        {
            float x1 = m_Arjuna.GetPosition().x;
            float x2 = m_Opponent.GetPosition().x;
            float dx = x2 - x1;
            const float minSep = 0.82f;
            if (std::abs(dx) < minSep)
            {
                float dir = (dx >= 0.0f) ? 1.0f : -1.0f;
                float push = (minSep - std::abs(dx)) * 0.5f;
                float newX1 = x1 - dir * push;
                float newX2 = x2 + dir * push;

                if (newX1 < -7.80f)      { newX1 = -7.80f; newX2 = -7.80f + minSep; }
                else if (newX1 > 7.80f)  { newX1 =  7.80f; newX2 =  7.80f - minSep; }
                if (newX2 < -7.80f)      { newX2 = -7.80f; newX1 = -7.80f + minSep; }
                else if (newX2 > 7.80f)  { newX2 =  7.80f; newX1 =  7.80f - minSep; }

                m_Arjuna.SetPositionX(newX1);
                m_Opponent.SetPositionX(newX2);
            }
        }

        glm::vec3 dustPos;
        if (m_Arjuna.ConsumeLandingDust(dustPos))   { SpawnDustPuff(dustPos, 10); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
        if (m_Opponent.ConsumeLandingDust(dustPos)) { SpawnDustPuff(dustPos, 10); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
        if (m_Arjuna.ConsumeStepDust(dustPos))      { SpawnDustPuff(dustPos, 4); }
        if (m_Opponent.ConsumeStepDust(dustPos))    { SpawnDustPuff(dustPos, 4); }
        if (m_Arjuna.ConsumeSheatheSound() || m_Opponent.ConsumeSheatheSound())
            m_Sound.Play(SoundId::SwordWrap, 0.90f);

        ResolveStrike(m_Arjuna, m_Opponent, glm::vec3(0.45f, 0.95f, 1.0f), true);
        ResolveStrike(m_Opponent, m_Arjuna, glm::vec3(1.0f, 0.88f, 0.42f), false);

        if (m_Arjuna.GetHealth() <= 0.0f)
        {
            m_KarnaWins++;
            if (m_KarnaWins >= 2)
            {
                StartMatchFinisher(false);
            }
            else
            {
                m_RoundOver = true;
                m_SlowMoTimer = 0.85f;
                m_HitStopTimer = 0.14f;
                m_CameraShake = 0.36f;
                m_Opponent.TriggerVictory();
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

    void Renderer::DrawPashupataLightning(const glm::mat4& viewProj)
    {
        if (m_PashupataPhase == PashupataPhase::None) return;

        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);

        const Fighter& target = (m_PashupataPhase == PashupataPhase::LightningStrike) ? m_Opponent : m_Arjuna;
        glm::vec4 clip = viewProj * glm::vec4(target.GetPosition().x, target.GetPosition().y + 0.85f, 0.0f, 1.0f);
        if (std::abs(clip.w) < 0.0001f) return;

        float targetX = (clip.x / clip.w + 1.0f) * 0.5f * w;
        float targetY = (1.0f - clip.y / clip.w) * 0.5f * h;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        if (m_PashupataPhase == PashupataPhase::Meditate)
        {
            float pulse = 0.55f + 0.45f * std::sin(m_PashupataTimer * 10.0f);
            m_Hud.DrawQuad(
                glm::vec2(targetX - 75.0f, 0.0f),
                glm::vec2(targetX + 75.0f, 0.0f),
                glm::vec2(targetX + 125.0f, h),
                glm::vec2(targetX - 125.0f, h),
                glm::vec4(0.18f, 0.78f, 1.0f, 0.14f * pulse));
        }

        if (m_LightningFlashTimer > 0.0f)
        {
            float intensity = glm::clamp(m_LightningFlashTimer / 0.22f, 0.0f, 1.0f);
            const int segs = 10;
            float prevX = targetX + static_cast<float>((m_BoltSeed % 90) - 45);
            float prevY = 0.0f;

            for (int i = 1; i <= segs; ++i)
            {
                float frac = static_cast<float>(i) / static_cast<float>(segs);
                int hash = (m_BoltSeed * 1103515245 + i * 12345) & 0x7FFF;
                float jitter = (i == segs) ? 0.0f : (static_cast<float>(hash % 110) - 55.0f);
                float nextX = glm::mix(prevX, targetX, frac) + jitter * (1.0f - frac * 0.5f);
                float nextY = targetY * frac;

                m_Hud.DrawQuad(
                    glm::vec2(prevX - 14.0f, prevY),
                    glm::vec2(prevX + 14.0f, prevY),
                    glm::vec2(nextX + 14.0f, nextY),
                    glm::vec2(nextX - 14.0f, nextY),
                    glm::vec4(0.22f, 0.85f, 1.0f, 0.48f * intensity));

                m_Hud.DrawQuad(
                    glm::vec2(prevX - 4.5f, prevY),
                    glm::vec2(prevX + 4.5f, prevY),
                    glm::vec2(nextX + 4.5f, nextY),
                    glm::vec2(nextX - 4.5f, nextY),
                    glm::vec4(0.92f, 0.99f, 1.0f, 0.95f * intensity));

                prevX = nextX;
                prevY = nextY;
            }
        }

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
        float tSec = m_SimTimeSeconds;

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
        float frameDt = glm::clamp(currentTime - m_LastFrameTime, 0.0001f, 0.05f);
        m_LastFrameTime = currentTime;

        PollInputs(frameDt);

        if (!m_IsPaused)
        {
            m_SimAccumulator += frameDt;
            int maxSteps = 4;
            while (m_SimAccumulator >= kFixedTimestep && maxSteps-- > 0)
            {
                Update(kFixedTimestep);
                m_SimAccumulator -= kFixedTimestep;
            }
        }

        DrawChapterBackdrop();

        float shakeScale = m_CamZ / 5.5f;
        float shakeX = std::sin(m_SimTimeSeconds * 68.0f) * m_CameraShake * shakeScale;
        float shakeY = std::cos(m_SimTimeSeconds * 54.0f) * m_CameraShake * 0.7f * shakeScale;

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

        DrawChariotWall(-9.55f,  1, m_SimTimeSeconds);
        DrawChariotWall( 9.55f, -1, m_SimTimeSeconds);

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
        DrawPashupataLightning(viewProj);
        DrawJaggedGround(viewProj);
        DrawDuelHUD();
    }

    void Renderer::DrawDuelHUD()
    {
        float w = static_cast<float>(m_ScreenWidth);
        float h = static_cast<float>(m_ScreenHeight);
        float centerX = w * 0.5f;

        float barW = w * 0.24f;
        float barH = 15.0f;
        float barY = 58.0f;
        float gapFromCenter = 56.0f;
        float slant = 14.0f;

        float leftBarX = centerX - gapFromCenter - barW;
        float rightBarX = centerX + gapFromCenter;

        float portSize   = 136.0f;
        float portY      = 10.0f;
        float leftPortX  = leftBarX - portSize - 14.0f;
        float rightPortX = rightBarX + barW + 14.0f;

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

        if (m_FinisherPhase == FinisherPhase::None)
        {
            auto drawPortraitFrame = [&](float px, float py, const glm::vec4& trimCol) {
                m_Hud.DrawRect(px - 6.0f, py - 6.0f, portSize + 12.0f, portSize + 12.0f, obsidian);
                m_Hud.DrawRect(px - 3.0f, py - 3.0f, portSize + 6.0f,  portSize + 6.0f,  trimCol);
                m_Hud.DrawRect(px - 1.0f, py - 1.0f, portSize + 2.0f,  portSize + 2.0f,  obsidian);
            };

            drawPortraitFrame(leftPortX,  portY, (m_Arjuna.GetAstraEnergy() >= 100.0f || m_Arjuna.IsAstraWrathActive()) ? energyCyan : goldTrim);
            drawPortraitFrame(rightPortX, portY, m_Opponent.IsWrathActive() ? wrathGold : goldTrim);

            float p1Ratio = glm::clamp(m_Arjuna.GetHealth() / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
            float p1Ghost = glm::clamp(m_ArjunaDisplayHealth / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
            float p1Energy = glm::clamp(m_Arjuna.GetAstraEnergy() / 100.0f, 0.0f, 1.0f);

            m_Hud.DrawText("ARJUNA", leftBarX + 12.0f, 26.0f, 20.0f, m_Arjuna.IsAstraWrathActive() ? energyCyan : goldText, false);
            m_Hud.DrawSlantedBar(leftBarX - 4.0f, barY - 3.0f, barW + 8.0f, barH + 6.0f, slant, slant, m_Arjuna.IsAstraWrathActive() ? energyCyan : goldTrim);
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

            if (m_Arjuna.IsAstraWrathActive())
            {
                int astraSecs = static_cast<int>(std::ceil(m_Arjuna.GetAstraWrathTimer()));
                m_Hud.DrawText("ASTRA WRATH " + std::to_string(astraSecs), leftBarX + 12.0f, subY + 12.0f, 13.0f, energyCyan, false);
            }
            else if (p1Energy >= 0.99f && m_PashupataPhase == PashupataPhase::None)
            {
                m_Hud.DrawText("PRESS Q PASHUPATASTRA", leftBarX + 12.0f, subY + 12.0f, 13.0f, energyCyan, false);
            }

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

            float p2Ratio = glm::clamp(m_Opponent.GetHealth() / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);
            float p2Ghost = glm::clamp(m_KarnaDisplayHealth / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);

            m_Hud.DrawText("KARNA", rightBarX + barW - 96.0f, 26.0f, 20.0f, m_Opponent.IsWrathActive() ? wrathGold : goldText, false);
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

            float medW = 86.0f;
            float medH = 54.0f;
            float medX = centerX - medW * 0.5f;
            float medY = 24.0f;
            m_Hud.DrawSlantedBar(medX - 2.0f, medY - 2.0f, medW + 4.0f, medH + 4.0f, 10.0f, -10.0f, goldTrim);
            m_Hud.DrawSlantedBar(medX, medY, medW, medH, 9.0f, -9.0f, obsidian);

            int secs = static_cast<int>(std::ceil(m_RoundTimer));
            std::string timerStr = (secs < 10 ? "0" : "") + std::to_string(secs);
            m_Hud.DrawText(timerStr, centerX, 32.0f, 36.0f, goldText, true);

            auto drawComboWidget = [&](int hits, float timer, bool leftSide, const glm::vec4& accent) {
                if (hits < 2 || timer <= 0.0f) return;
                float cx = leftSide ? 68.0f : (w - 230.0f);
                float cy = 166.0f;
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
        }

        if (m_PashupataPhase == PashupataPhase::Meditate)
        {
            float barHeight = h * 0.10f;
            float flashAlpha = glm::clamp(m_LightningFlashTimer / 0.22f, 0.0f, 1.0f) * 0.28f;
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.02f, 0.08f, 0.18f, 0.42f));
            if (flashAlpha > 0.01f)
                m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.55f, 0.94f, 1.0f, flashAlpha));
            m_Hud.DrawRect(0.0f, 0.0f, w, barHeight, obsidian);
            m_Hud.DrawRect(0.0f, h - barHeight, w, barHeight, obsidian);

            const std::string line1 = "OM NAMAH SHIVAYA...";
            const std::string line2 = "PASHUPATASTRA AWAKENS!";
            size_t c1 = std::min(line1.size(), static_cast<size_t>(m_PashupataTimer * 14.0f));
            size_t c2 = (m_PashupataTimer > 2.2f) ? std::min(line2.size(), static_cast<size_t>((m_PashupataTimer - 2.2f) * 18.0f)) : 0;

            m_Hud.DrawText(line1.substr(0, c1), centerX, h - barHeight + 12.0f, 16.0f, goldText, true);
            if (c2 > 0)
                m_Hud.DrawText(line2.substr(0, c2), centerX, h - barHeight + 36.0f, 24.0f, energyCyan, true);
        }
        else if (m_PashupataPhase == PashupataPhase::LightningStrike && m_LightningFlashTimer > 0.0f)
        {
            float flashAlpha = glm::clamp(m_LightningFlashTimer / 0.36f, 0.0f, 1.0f) * 0.55f;
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.65f, 0.96f, 1.0f, flashAlpha));
        }

        if (m_CrimsonFlashTimer > 0.0f)
        {
            float alpha = glm::clamp(m_CrimsonFlashTimer / 0.35f, 0.0f, 1.0f) * 0.42f;
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.75f, 0.04f, 0.02f, alpha));
        }

        if (m_FinisherPhase != FinisherPhase::None)
        {
            float barHeight = h * 0.11f;
            m_Hud.DrawRect(0.0f, 0.0f, w, barHeight, obsidian);
            m_Hud.DrawRect(0.0f, h - barHeight, w, barHeight, obsidian);

            if (m_FinisherPhase == FinisherPhase::KneelDialogue)
            {
                const std::string speaker = m_ArjunaWonMatch ? "ARJUNA" : "KARNA";
                const std::string line = m_ArjunaWonMatch
                    ? "YOUR DESTINY ENDS HERE, RADHEYA."
                    : "FALL, PARTHA. THE SUN REIGNS SUPREME.";

                size_t chars = std::min(line.size(), static_cast<size_t>(m_FinisherTimer * 18.0f));
                glm::vec4 spCol = m_ArjunaWonMatch ? energyCyan : wrathGold;

                m_Hud.DrawText(speaker, centerX, h - barHeight + 12.0f, 14.0f, spCol, true);
                m_Hud.DrawText(line.substr(0, chars), centerX, h - barHeight + 34.0f, 20.0f, goldText, true);
            }
        }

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

        if (m_AudioToastTimer > 0.0f)
        {
            float toastW = 240.0f;
            float toastX = centerX - toastW * 0.5f;
            float toastY = h - 56.0f;
            m_Hud.DrawRect(toastX - 2.0f, toastY - 2.0f, toastW + 4.0f, 34.0f, goldTrim);
            m_Hud.DrawRect(toastX, toastY, toastW, 30.0f, obsidian);
            m_Hud.DrawText(m_AudioToastText, centerX, toastY + 7.0f, 15.0f, goldText, true);
        }

        m_Hud.End();

        if (m_FinisherPhase == FinisherPhase::None)
        {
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

        if (m_IsPaused)
        {
            m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.02f, 0.01f, 0.01f, 0.62f));

            float boxW = 460.0f;
            float boxH = 196.0f;
            float boxX = centerX - boxW * 0.5f;
            float boxY = h * 0.5f - boxH * 0.5f;

            m_Hud.DrawRect(boxX - 4.0f, boxY - 4.0f, boxW + 8.0f, boxH + 8.0f, goldTrim);
            m_Hud.DrawRect(boxX, boxY, boxW, boxH, obsidian);

            m_Hud.DrawText("PAUSED", centerX, boxY + 22.0f, 38.0f, goldText, true);
            m_Hud.DrawText("PRESS P OR ESC TO RESUME", centerX, boxY + 82.0f, 15.0f, energyCyan, true);
            m_Hud.DrawText("PRESS R TO RESTART MATCH", centerX, boxY + 114.0f, 15.0f, wrathGold, true);
            m_Hud.DrawText("M MUTE  [ ] MUSIC  , . SFX", centerX, boxY + 148.0f, 13.0f, goldText, true);
            m_Hud.End();
        }
    }

    void Renderer::EndFrame()
    {
    }

    void Renderer::Shutdown()
    {
        if (!m_Initialized) return;

        m_Hud.Shutdown();
        m_SpriteRenderer.Shutdown();
        m_Sound.Shutdown();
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