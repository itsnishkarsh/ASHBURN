#include "Renderer/Renderer.h"

#include <glad/gl.h>
#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace Ashburn
{
    namespace
    {
        constexpr float kFixedTimestep = 1.0f / 60.0f;
        bool ConsumeMenuTap(float& outNX, float& outNY)
        {
#ifdef __EMSCRIPTEN__
            int pending = EM_ASM_INT({ return window.ASHBURN_TAP_PENDING || 0; });
            if (!pending) return false;
            outNX = static_cast<float>(EM_ASM_DOUBLE({ return window.ASHBURN_TAP_X || 0.0; }));
            outNY = static_cast<float>(EM_ASM_DOUBLE({ return window.ASHBURN_TAP_Y || 0.0; }));
            EM_ASM({ window.ASHBURN_TAP_PENDING = 0; });
            return true;
#else
            (void)outNX; (void)outNY;
            return false;
#endif
        }

        int GetMobileTouchMask()
        {
#ifdef __EMSCRIPTEN__
            return EM_ASM_INT({ return window.ASHBURN_TOUCH_MASK || 0; });
#else
            return 0;
#endif
        }
    }

    std::string GetPlayerUsername()
        {
#ifdef __EMSCRIPTEN__
            char buf[32] = {};
            EM_ASM({
                var s = (window.MAHARATHI_PLAYER_NAME || "WARRIOR").toUpperCase().slice(0, 16);
                for (var i = 0; i < s.length; i++) HEAPU8[$0 + i] = s.charCodeAt(i);
                HEAPU8[$0 + s.length] = 0;
            }, buf);
            if (buf[0] != '\0') return std::string(buf);
#endif
            return "WARRIOR";
        }

    void CharacterTextures::DestroyAll()
    {
        Head.Destroy(); Torso.Destroy(); Coat.Destroy(); UpperArm.Destroy();
        Forearm.Destroy(); Thigh.Destroy(); Calf.Destroy(); Foot.Destroy();
        Weapon.Destroy(); Portrait.Destroy();
        HasPortrait = false;
        Set = {};
    }

    Renderer::~Renderer() { Shutdown(); }

    void Renderer::InitSpriteQuad()
    {
        float quadVerts[] = {
            0.0f, 0.0f, 0.0f, 0.0f,   1.0f, 0.0f, 1.0f, 0.0f,   1.0f, 1.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 0.0f, 0.0f,   1.0f, 1.0f, 1.0f, 1.0f,   0.0f, 1.0f, 0.0f, 1.0f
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
            if (t.LoadFromFile(folder + "/" + file)) slot = &t;
        };

        tryLoad(outTex.Head,   "head.png",   outTex.Set.Head);
        tryLoad(outTex.Torso,  "torso.png",  outTex.Set.Torso);
        tryLoad(outTex.Coat,   "coat.png",   outTex.Set.Coat);
        tryLoad(outTex.Weapon, "weapon.png", outTex.Set.Weapon);

        outTex.HasPortrait = outTex.Portrait.LoadFromFile(folder + "/portrait.png") ||
                             outTex.Portrait.LoadFromFile(folder + "/portrait.jpg") ||
                             outTex.Portrait.LoadFromFile(folder + "/portrait.jpeg");
    }

    bool Renderer::Initialize()
    {
        if (gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress)) == 0)
        {
            std::cerr << "[Renderer] Failed to initialize GLAD!\n";
            return false;
        }

        glEnable(GL_DEPTH_TEST);

        if (!m_LitShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/basic.frag")) return false;
        if (!m_SilhouetteShader.LoadFromFiles("Assets/Shaders/basic.vert", "Assets/Shaders/silhouette.frag")) return false;
        if (!m_SpriteSilShader.LoadFromFiles("Assets/Shaders/sprite_silhouette.vert", "Assets/Shaders/sprite_silhouette.frag")) return false;
        if (!m_Hud.Initialize()) return false;
        if (!m_SpriteRenderer.Initialize()) return false;

        m_Sound.Initialize();
        InitSpriteQuad();

        auto loadAnyExt = [](Texture& tex, const std::string& basePath) -> bool {
            return tex.LoadFromFile(basePath + ".jpg") || tex.LoadFromFile(basePath + ".jpeg") || tex.LoadFromFile(basePath + ".png");
        };
        m_HasKurukshetraBg = loadAnyExt(m_KurukshetraBg, "Assets/Textures/Arenas/kurukshetra_bg");
        m_HasRangabhoomiBg = loadAnyExt(m_RangabhoomiBg, "Assets/Textures/Arenas/rangabhoomi_bg");
        for (int i = 0; i < 8; ++i)
        {
            std::string p = "Assets/Textures/Story/ch1_p" + std::to_string(i + 1) + ".png";
            m_HasStoryPanel[i] = m_StoryPanels[i].LoadFromFile(p, true);
        }
        m_HasHastinapurAerialTex = m_HastinapurAerialTex.LoadFromFile("Assets/Textures/Story/ch1_hastinapur_aerial.png", true);
        m_HasArjunChantTex = m_ArjunChantTex.LoadFromFile("Assets/Textures/Story/ch1_arjun_chant.png", true);

        LoadCharacterSprites(m_ArjunaSprites, "Assets/Textures/Characters/Arjuna");
        LoadCharacterSprites(m_KarnaSprites,  "Assets/Textures/Characters/Karna");

        m_CubeMesh = Mesh::CreateCube(glm::vec3(1.0f));
        m_HeadProfileMesh = Mesh::Create2DAnatomyPart({ {-0.02f,-0.048f,0.048f},{0.04f,-0.050f,0.055f},{0.07f,-0.068f,0.095f},{0.12f,-0.088f,0.105f},{0.17f,-0.092f,0.095f},{0.22f,-0.082f,0.072f},{0.25f,-0.048f,0.036f} });
        m_Torso2DMesh     = Mesh::Create2DAnatomyPart({ {0.00f,-0.095f,0.092f},{0.14f,-0.102f,0.100f},{0.30f,-0.138f,0.148f},{0.46f,-0.168f,0.162f},{0.54f,-0.105f,0.095f},{0.58f,-0.052f,0.052f} });
        m_Dhoti2DMesh     = Mesh::Create2DAnatomyPart({ {0.04f,-0.095f,0.095f},{-0.12f,-0.125f,0.115f},{-0.32f,-0.145f,0.095f},{-0.48f,-0.090f,0.025f} });
        m_UpperArm2DMesh  = Mesh::Create2DAnatomyPart({ {0.02f,-0.074f,0.074f},{-0.05f,-0.088f,0.092f},{-0.14f,-0.092f,0.104f},{-0.23f,-0.070f,0.078f},{-0.30f,-0.054f,0.054f} });
        m_Forearm2DMesh   = Mesh::Create2DAnatomyPart({ {0.01f,-0.056f,0.058f},{-0.07f,-0.072f,0.082f},{-0.16f,-0.058f,0.066f},{-0.24f,-0.038f,0.042f},{-0.28f,-0.050f,0.058f},{-0.34f,-0.042f,0.046f} });
        m_Thigh2DMesh     = Mesh::Create2DAnatomyPart({ {0.02f,-0.122f,0.122f},{-0.11f,-0.120f,0.142f},{-0.24f,-0.106f,0.132f},{-0.34f,-0.084f,0.098f},{-0.42f,-0.068f,0.068f} });
        m_Calf2DMesh      = Mesh::Create2DAnatomyPart({ {0.01f,-0.070f,0.070f},{-0.11f,-0.110f,0.068f},{-0.22f,-0.094f,0.060f},{-0.32f,-0.056f,0.046f},{-0.42f,-0.038f,0.038f} });
        m_Foot2DMesh      = Mesh::Create2DAnatomyPart({ {0.02f,-0.040f,0.040f},{-0.03f,-0.058f,0.112f},{-0.06f,-0.060f,0.172f} });
        m_JointCircleMesh = Mesh::Create2DCircle(1.0f, 16);
        m_ArjunaBladeMesh = Mesh::CreateSword(1.26f, glm::vec3(1.0f));
        m_KarnaBladeMesh  = Mesh::CreateSword(1.34f, glm::vec3(1.0f));

        m_ShadowAnatomy = {
            &m_HeadProfileMesh, &m_Torso2DMesh, &m_Dhoti2DMesh, &m_UpperArm2DMesh,
            &m_Forearm2DMesh, &m_Thigh2DMesh, &m_Calf2DMesh, &m_Foot2DMesh, &m_JointCircleMesh, &m_CubeMesh
        };

        SetChapter(ArenaChapter::Chapter1_Kurukshetra_Karna);
        m_Screen = GameScreen::TitleMenu;

        m_LastFrameTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        m_SimAccumulator = 0.0f;
        m_SimTimeSeconds = 0.0f;
        m_Initialized = true;
#ifdef __EMSCRIPTEN__
        OnResize(1280, 720);
#endif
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

        m_Arjuna.Initialize("Arjuna", CharacterArchetype::Arjuna, glm::vec3(-1.85f, -1.30f, 0.0f), 1, glm::vec3(0.28f, 0.78f, 1.0f), glm::vec3(0.35f, 0.88f, 1.0f));
        m_Arjuna.EquipWeapon(&m_ArjunaBladeMesh, 1.26f, 1.40f);

        m_Opponent.Initialize("Karna", CharacterArchetype::RivalWarrior, glm::vec3(1.85f, -1.30f, 0.0f), -1, glm::vec3(1.0f, 0.72f, 0.22f), glm::vec3(1.0f, 0.76f, 0.22f));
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

        m_ArjunaCombo = m_KarnaCombo = 0;
        m_ArjunaComboTimer = m_KarnaComboTimer = 0.0f;

        m_SuryaPhase = SuryaCinematicPhase::None; m_SuryaPhaseTimer = 0.0f;
        m_PashupataPhase = PashupataPhase::None; m_PashupataTimer = 0.0f; m_PashupataStrikesDone = 0;
        m_LightningFlashTimer = m_NextBoltTimer = 0.0f;
        m_FinisherPhase = FinisherPhase::None; m_FinisherTimer = 0.0f; m_FinisherPiercePlayed = false; m_CrimsonFlashTimer = 0.0f;

        m_Particles.clear();
        m_RoundOver = false;
        m_RoundIntroTimer = 1.60f;
        m_RoundEndTimer = 0.0f;
        m_HitStopTimer = m_SlowMoTimer = m_CameraShake = 0.0f;

        if (m_ArjunaWins == m_RoundsToWin - 1 && m_KarnaWins == m_RoundsToWin - 1)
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

    void Renderer::PollMenuInputs()
    {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        bool up      = keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W] || (GetMobileTouchMask() & 4);
        bool down    = keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S] || (GetMobileTouchMask() & 8);
        bool left    = keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A] || (GetMobileTouchMask() & 1);
        bool right   = keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D] || (GetMobileTouchMask() & 2);
        bool confirm = keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_SPACE] || (GetMobileTouchMask() & 256);
        bool back    = keys[SDL_SCANCODE_ESCAPE] || keys[SDL_SCANCODE_BACKSPACE];

        bool pUp = up && !m_PrevMenuUp, pDown = down && !m_PrevMenuDown;
        bool pLeft = left && !m_PrevMenuLeft, pRight = right && !m_PrevMenuRight;
        bool pConfirm = confirm && !m_PrevConfirm, pBack = back && !m_PrevBack;

        m_PrevMenuUp = up; m_PrevMenuDown = down; m_PrevMenuLeft = left; m_PrevMenuRight = right;
                m_PrevConfirm = confirm; m_PrevBack = back;

        float tapNX = 0.0f, tapNY = 0.0f;
        bool hasTap = ConsumeMenuTap(tapNX, tapNY);
        float tapX = tapNX * static_cast<float>(m_ScreenWidth);
        float tapY = tapNY * static_cast<float>(m_ScreenHeight);
        if (hasTap)
        {
            float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight), cx = w * 0.5f;
            if (m_Screen == GameScreen::TitleMenu)
            {
                for (int i = 0; i < 5; ++i)
                {
                    float bw = 320.0f, bh = 42.0f, bx = cx - bw * 0.5f, by = h * 0.38f + i * 52.0f;
                    if (tapX >= bx - 16.0f && tapX <= bx + bw + 16.0f && tapY >= by - 6.0f && tapY <= by + bh + 6.0f)
                    { m_MenuCursor = i; pConfirm = true; break; }
                }
            }
            else if (m_Screen == GameScreen::StoryCutscene)
            {
                if (tapX >= w - 170.0f && tapY <= 64.0f) pBack = true;
                else pConfirm = true;
            }
            else if (m_Screen == GameScreen::PreFightSetup)
            {
                for (int i = 0; i < 4; ++i)
                {
                    float bw = 420.0f, bh = 38.0f, bx = cx - bw * 0.5f, by = h * 0.54f + i * 50.0f;
                    if (tapX >= bx - 16.0f && tapX <= bx + bw + 16.0f && tapY >= by - 6.0f && tapY <= by + bh + 6.0f)
                    {
                        m_SetupCursor = i;
                        if (i == 3) pConfirm = true;
                        else if (tapX < cx) pLeft = true;
                        else pRight = true;
                        break;
                    }
                }
            }
            else if (m_Screen == GameScreen::ControlsOverlay)
            {
                pBack = true;
            }
            else if (m_Screen == GameScreen::AudioSettings)
            {
                float by = h * 0.5f - 175.0f;
                if (tapY >= by + 68.0f && tapY <= by + 124.0f)      { m_AudioCursor = 0; if (tapX < cx) pLeft = true; else pRight = true; }
                else if (tapY >= by + 128.0f && tapY <= by + 184.0f) { m_AudioCursor = 1; if (tapX < cx) pLeft = true; else pRight = true; }
                else if (tapY >= by + 194.0f && tapY <= by + 236.0f) { m_AudioCursor = 2; pConfirm = true; }
                else if (tapY >= by + 244.0f && tapY <= by + 290.0f) { m_AudioCursor = 3; pConfirm = true; }
            }
        }

        if (m_Screen == GameScreen::TitleMenu)
        {
            if (pUp)   { m_MenuCursor = (m_MenuCursor + 4) % 5; m_Sound.Play(SoundId::SwingLight, 0.50f); }
            if (pDown) { m_MenuCursor = (m_MenuCursor + 1) % 5; m_Sound.Play(SoundId::SwingLight, 0.50f); }
            if (pConfirm)
            {
                m_Sound.Play(SoundId::SwordWrap, 0.80f);
                if (m_MenuCursor == 0)      { StartStoryChapter(1); }
                else if (m_MenuCursor == 1) { m_IsStoryMode = false; m_Screen = GameScreen::PreFightSetup; m_SetupCursor = 0; }
                else if (m_MenuCursor == 2) { m_Screen = GameScreen::ControlsOverlay; }
                else if (m_MenuCursor == 3) { m_Screen = GameScreen::AudioSettings; m_AudioCursor = 0; }
                else if (m_MenuCursor == 4)
                {
                    SDL_Event quitEvent{};
                    quitEvent.type = SDL_EVENT_QUIT;
                    SDL_PushEvent(&quitEvent);
                }
            }
        }
        else if (m_Screen == GameScreen::StoryCutscene)
        {
            if (pBack)
            {
                m_Sound.StopVoice();
                m_Sound.StopStoryCrowd();
                m_Sound.SetStoryMuteBgm(false);
                m_Screen = GameScreen::PreFightSetup;
                m_SetupCursor = 0;
            }
            else if (pConfirm)
            {
                AdvanceStoryPanel(false);
            }
        }
        else if (m_Screen == GameScreen::PreFightSetup)
        {
            if (pUp)   { m_SetupCursor = (m_SetupCursor + 3) % 4; m_Sound.Play(SoundId::SwingLight, 0.50f); }
            if (pDown) { m_SetupCursor = (m_SetupCursor + 1) % 4; m_Sound.Play(SoundId::SwingLight, 0.50f); }

            if (m_SetupCursor == 0 && (pLeft || pRight))
            {
                m_PlayerIsArjuna = !m_PlayerIsArjuna;
                m_Sound.Play(SoundId::SwingLight, 0.55f);
            }
            else if (m_SetupCursor == 1)
            {
                if (pLeft)  { m_AIDifficulty = (m_AIDifficulty + 2) % 3; m_Sound.Play(SoundId::SwingLight, 0.50f); }
                if (pRight) { m_AIDifficulty = (m_AIDifficulty + 1) % 3; m_Sound.Play(SoundId::SwingLight, 0.50f); }
            }
            else if (m_SetupCursor == 2 && (pLeft || pRight))
            {
                m_RoundsToWin = (m_RoundsToWin == 2) ? 3 : 2;
                m_Sound.Play(SoundId::SwingLight, 0.50f);
            }

            if (pConfirm && m_SetupCursor == 3)
            {
                m_Sound.Play(SoundId::SwordClash, 0.85f);
                m_Screen = GameScreen::InMatch;
                ResetMatch();
            }
            else if (pBack)
            {
                m_Screen = GameScreen::TitleMenu;
            }
        }
        else if (m_Screen == GameScreen::ControlsOverlay)
        {
            if (pBack || pConfirm) m_Screen = GameScreen::TitleMenu;
        }
        else if (m_Screen == GameScreen::AudioSettings)
        {
            if (pUp)   { m_AudioCursor = (m_AudioCursor + 3) % 4; m_Sound.Play(SoundId::SwingLight, 0.50f); }
            if (pDown) { m_AudioCursor = (m_AudioCursor + 1) % 4; m_Sound.Play(SoundId::SwingLight, 0.50f); }

            if (m_AudioCursor == 0)
            {
                if (pLeft)  m_Sound.AdjustMusicVolume(-0.10f);
                if (pRight) m_Sound.AdjustMusicVolume(0.10f);
            }
            else if (m_AudioCursor == 1)
            {
                if (pLeft)  { m_Sound.AdjustSfxVolume(-0.10f); m_Sound.Play(SoundId::SwordClash, 0.70f); }
                if (pRight) { m_Sound.AdjustSfxVolume(0.10f);  m_Sound.Play(SoundId::SwordClash, 0.70f); }
            }
            else if (m_AudioCursor == 2 && (pLeft || pRight || pConfirm))
            {
                m_Sound.ToggleMusicMute();
            }
            else if (m_AudioCursor == 3 && pConfirm)
            {
                m_Screen = GameScreen::TitleMenu;
            }

            if (pBack) m_Screen = GameScreen::TitleMenu;
        }
    }

    void Renderer::PollInputs(float deltaTime)
    {
        m_Sound.UpdateMusic(deltaTime, m_IsPaused);

        if (m_Screen != GameScreen::InMatch)
        {
            PollMenuInputs();
            return;
        }

        const bool* keys = SDL_GetKeyboardState(nullptr);

        bool curPause = keys[SDL_SCANCODE_P] || keys[SDL_SCANCODE_ESCAPE] || (GetMobileTouchMask() & 512);
        if (curPause && !m_PrevPauseKey)
        {
            m_IsPaused = !m_IsPaused;
            m_Sound.UpdateMusic(deltaTime, m_IsPaused);
        }
        m_PrevPauseKey = curPause;

        bool curMute    = keys[SDL_SCANCODE_M];
        bool curMusDown = keys[SDL_SCANCODE_LEFTBRACKET];
        bool curMusUp   = keys[SDL_SCANCODE_RIGHTBRACKET];
        bool curSfxDown = keys[SDL_SCANCODE_COMMA];
        bool curSfxUp   = keys[SDL_SCANCODE_PERIOD];

        if (curMute && !m_PrevMuteKey)      { m_Sound.ToggleMusicMute(); m_AudioToastText = m_Sound.IsMusicMuted() ? "MUSIC MUTED" : "MUSIC ON"; m_AudioToastTimer = 1.6f; }
        if (curMusDown && !m_PrevMusDown)   { m_Sound.AdjustMusicVolume(-0.10f); m_AudioToastText = "MUSIC VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetRawMusicVolume() * 100.0f))); m_AudioToastTimer = 1.6f; }
        if (curMusUp && !m_PrevMusUp)       { m_Sound.AdjustMusicVolume(0.10f);  m_AudioToastText = "MUSIC VOL " + std::to_string(static_cast<int>(std::round(m_Sound.GetRawMusicVolume() * 100.0f))); m_AudioToastTimer = 1.6f; }
        if (curSfxDown && !m_PrevSfxDown)   { m_Sound.AdjustSfxVolume(-0.10f);   m_AudioToastText = "SFX VOL "   + std::to_string(static_cast<int>(std::round(m_Sound.GetSfxVolume() * 100.0f)));      m_AudioToastTimer = 1.6f; }
        if (curSfxUp && !m_PrevSfxUp)       { m_Sound.AdjustSfxVolume(0.10f);    m_AudioToastText = "SFX VOL "   + std::to_string(static_cast<int>(std::round(m_Sound.GetSfxVolume() * 100.0f)));      m_AudioToastTimer = 1.6f; }

        m_PrevMuteKey = curMute; m_PrevMusDown = curMusDown; m_PrevMusUp = curMusUp; m_PrevSfxDown = curSfxDown; m_PrevSfxUp = curSfxUp;
        if (m_AudioToastTimer > 0.0f) m_AudioToastTimer = std::max(0.0f, m_AudioToastTimer - deltaTime);

        if ((m_IsPaused || m_MatchOver) && (keys[SDL_SCANCODE_BACKSPACE] || (GetMobileTouchMask() & 2048)))
        {
            m_IsPaused = false;
            m_Screen = GameScreen::TitleMenu;
            ResetMatch();
            return;
        }

        if (keys[SDL_SCANCODE_R] || (GetMobileTouchMask() & 1024)) { ResetMatch(); return; }
        if (m_IsPaused) return;

        int tm = GetMobileTouchMask(); bool curJ = keys[SDL_SCANCODE_J] || (tm & 16), curK = keys[SDL_SCANCODE_K] || (tm & 32), curI = keys[SDL_SCANCODE_I] || (tm & 4096), curU = keys[SDL_SCANCODE_U] || (tm & 128), curQ = keys[SDL_SCANCODE_Q] || (tm & 4096);
        bool curE = keys[SDL_SCANCODE_E] || (tm & 4096), curSpace = keys[SDL_SCANCODE_SPACE], curUp = (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W] || (tm & 4));

        if (curJ && !m_PrevJ) m_PendingJ = true;
        if (curK && !m_PrevK) m_PendingK = true;
        if (curI && !m_PrevI) m_PendingI = true;
        if (curU && !m_PrevU) m_PendingU = true;
        if (curQ && !m_PrevQ) m_PendingQ = true;
        if (curE && !m_PrevE) m_PendingE = true;
        if (curSpace && !m_PrevSpace) m_PendingSpace = true;
        if (curUp && !m_PrevUp) m_PendingUp = true;

        m_PrevJ = curJ; m_PrevK = curK; m_PrevI = curI; m_PrevU = curU; m_PrevQ = curQ;
        m_PrevE = curE; m_PrevSpace = curSpace; m_PrevUp = curUp;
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
        float targetZ = glm::clamp((desiredHalfWidth / aspect) / tanHalfFov + maxAirHeight * 0.45f, 5.10f, 15.80f);

        if (m_PashupataPhase == PashupataPhase::Meditate)             { midX = p1.x; targetZ = (m_PashupataTimer < 3.0f) ? 4.30f : 6.00f; }
        else if (m_PashupataPhase == PashupataPhase::LightningStrike) { midX = glm::mix(p2.x, (p1.x + p2.x) * 0.5f, 0.35f); targetZ = 7.20f; }
        else if (m_FinisherPhase != FinisherPhase::None)              { midX = (p1.x + p2.x) * 0.5f; targetZ = (m_FinisherPhase == FinisherPhase::KneelDialogue) ? 4.30f : 3.95f; }
        else if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory || m_SuryaPhase == SuryaCinematicPhase::TypingWarning) { midX = p1.x; targetZ = 4.35f; }
        else if (m_SuryaPhase == SuryaCinematicPhase::LightBeamAscension) { midX = glm::mix(p2.x, (p1.x + p2.x) * 0.5f, 0.25f); targetZ = 7.40f; }

        float halfHeightAtZ = targetZ * tanHalfFov;
        float targetY = -1.32f + 0.68f * halfHeightAtZ + maxAirHeight * 0.28f;
        float maxPanX = std::max(0.0f, 10.60f - halfHeightAtZ * aspect * 0.72f);
        float targetX = glm::clamp(midX, -maxPanX, maxPanX);

        float smoothRate = (m_SuryaPhase != SuryaCinematicPhase::None || m_FinisherPhase != FinisherPhase::None || m_PashupataPhase != PashupataPhase::None) ? 3.8f : 7.5f;
        float smooth = 1.0f - std::exp(-smoothRate * deltaTime);
        m_CamX = glm::mix(m_CamX, targetX, smooth);
        m_CamY = glm::mix(m_CamY, targetY, smooth);
        m_CamZ = glm::mix(m_CamZ, targetZ, smooth);
    }

    void Renderer::UpdateAI(float deltaTime)
    {
        Fighter& ai     = m_PlayerIsArjuna ? m_Opponent : m_Arjuna;
        Fighter& target = m_PlayerIsArjuna ? m_Arjuna : m_Opponent;

        if (ai.IsAwakening()) { ai.Move(0.0f, deltaTime); return; }

        float diffDelayMul = (m_AIDifficulty == 0) ? 1.45f : ((m_AIDifficulty == 2) ? 0.72f : 1.0f);

        if (!m_PlayerIsArjuna && ai.GetAstraEnergy() >= 100.0f && m_PashupataPhase == PashupataPhase::None)
        {
            ai.ConsumeFullEnergy();
            m_PashupataPhase = PashupataPhase::Meditate; m_PashupataTimer = 0.0f; m_PashupataStrikesDone = 0; m_NextBoltTimer = 0.35f;
            ai.TriggerPashupataMeditate();
            m_Sound.StartArjunaTheme();
            return;
        }

        if (!ai.HasWeapon() && !ai.IsWrathActive())
        {
            float dxSword = ai.GetDroppedWeaponPos().x - ai.GetPosition().x;
            if (std::abs(dxSword) < 0.75f)
            {
                if (ai.TryPickupWeapon()) m_Sound.Play(SoundId::SwordWrap, 0.80f);
                return;
            }
            else if (std::abs(dxSword) < 4.0f)
            {
                ai.SetBlocking(false);
                ai.Move(dxSword > 0.0f ? 1.0f : -1.0f, deltaTime);
                return;
            }
        }

        float dist = target.GetPosition().x - ai.GetPosition().x;
        float absDist = std::abs(dist);
        float dirToTarget = (dist >= 0.0f) ? 1.0f : -1.0f;

        m_AIDecisionTimer -= deltaTime;
        bool targetAttacking = target.IsAttacking();

        if (targetAttacking && absDist < 1.95f && m_AIMode != 3 && !ai.IsWrathActive())
        {
            int react = std::rand() % 100;
            int blockThreshold = (m_AIDifficulty == 0) ? 40 : ((m_AIDifficulty == 2) ? 80 : 66);
            if (react < 22)
            {
                ai.SetBlocking(false); ai.TriggerBackflip(); m_AIMode = 0; m_AIDecisionTimer = 0.50f * diffDelayMul; return;
            }
            else if (react < blockThreshold)
            {
                m_AIMode = 3; m_AIQueuedCounter = true; m_AIDecisionTimer = 0.28f;
            }
        }

        if (m_AIQueuedCounter && !targetAttacking && m_AIDecisionTimer <= 0.0f)
        {
            m_AIQueuedCounter = false; ai.SetBlocking(false);
            if (absDist < 1.65f)
            {
                int counterRoll = std::rand() % 3;
                if (counterRoll == 0)      { ai.TriggerPunch(false); m_Sound.Play(SoundId::SwingLight, 0.70f); }
                else if (counterRoll == 1) { ai.TriggerKick(true);   m_Sound.Play(SoundId::SwingLight, 0.70f); }
                else                       { ai.TriggerKick(false);  m_Sound.Play(SoundId::SwingLight, 0.70f); }
                m_AIMode = 0; m_AIDecisionTimer = 0.42f * diffDelayMul; return;
            }
        }

        if (m_AIDecisionTimer <= 0.0f)
        {
            int roll = std::rand() % 100;
            bool wrath = ai.IsWrathActive() || ai.IsAstraWrathActive();

            if (absDist < 1.55f)
            {
                ai.SetBlocking(false);
                if (roll < 48)      { ai.TriggerPunch(false); m_Sound.Play(SoundId::SwingLight, 0.70f); m_AIMode = 0; m_AIDecisionTimer = (wrath ? 0.18f : 0.36f) * diffDelayMul; }
                else if (roll < 78) { ai.TriggerKick(false);  m_Sound.Play(SoundId::SwingLight, 0.70f); m_AIMode = 0; m_AIDecisionTimer = (wrath ? 0.20f : 0.42f) * diffDelayMul; }
                else                { ai.TriggerKick(true);   m_Sound.Play(SoundId::SwingHeavy, 0.75f); m_AIMode = 0; m_AIDecisionTimer = (wrath ? 0.24f : 0.38f) * diffDelayMul; }
            }
            else if (absDist < 2.65f)
            {
                if (roll < (wrath ? 48 : 26)) { ai.SetBlocking(false); ai.TriggerFrontFlipSlam(); m_Sound.Play(SoundId::SwingHeavy, 0.85f); m_AIMode = 0; m_AIDecisionTimer = (wrath ? 0.36f : 0.48f) * diffDelayMul; }
                else                          { m_AIMode = 1; m_AIDecisionTimer = (wrath ? 0.14f : 0.26f) * diffDelayMul; }
            }
            else
            {
                m_AIMode = 1;
                m_AIDecisionTimer = (wrath ? 0.14f : (0.32f + (std::rand() % 18) * 0.01f)) * diffDelayMul;
            }
        }

        if (m_AIMode == 3) { ai.SetBlocking(true); ai.Move(0.0f, deltaTime); }
        else
        {
            ai.SetBlocking(false);
            float speedMul = (ai.IsWrathActive() || ai.IsAstraWrathActive()) ? 1.25f : 0.96f;
            if (m_AIMode == 1)      ai.Move(dirToTarget * speedMul, deltaTime);
            else if (m_AIMode == 2) ai.Move(-dirToTarget * 0.72f, deltaTime);
            else                    ai.Move(0.0f, deltaTime);
        }
    }

    void Renderer::ResolveStrike(Fighter& attacker, Fighter& defender, const glm::vec3& sparkColor, bool isArjunaAttack)
    {
        if (!attacker.IsStrikeActive()) return;

        StrikeInfo strike = attacker.GetStrikeInfo();
        glm::vec3 targetCenter = defender.GetPosition() + glm::vec3(0.0f, 0.92f, 0.0f);
        if (glm::distance(strike.WorldPos, targetCenter) >= strike.Radius) return;

        bool hadWeaponBefore = defender.HasWeapon();
        int nextCombo = isArjunaAttack ? (m_ArjunaCombo + 1) : (m_KarnaCombo + 1);
        HitOutcome outcome = defender.TakeHit(strike, static_cast<float>(attacker.GetFacing()), nextCombo);
        if (outcome == HitOutcome::None) return;

        attacker.MarkAttackLanded();

        if (hadWeaponBefore && !defender.HasWeapon()) m_Sound.Play(SoundId::SwordDrop, 0.88f);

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
            m_HitStopTimer = 0.08f; m_SlowMoTimer = 0.16f; m_CameraShake = 0.22f;
            m_Sound.Play(SoundId::ParryRing, 1.0f);
            SpawnHitSparks((attacker.GetPosition() + defender.GetPosition()) * 0.5f + glm::vec3(0.0f, 1.0f, 0.06f), glm::vec3(1.0f, 0.96f, 0.60f), 32, 1.55f);
            return;
        }

        if (outcome == HitOutcome::Blocked)
        {
            m_HitStopTimer = 0.025f; m_CameraShake = 0.08f;
            m_Sound.Play(SoundId::SwordClash, 0.88f);
            SpawnHitSparks((attacker.GetPosition() + defender.GetPosition()) * 0.5f + glm::vec3(0.0f, 0.98f, 0.06f), glm::vec3(1.0f, 0.88f, 0.45f), 16, 1.05f);
            return;
        }

        int activeCombo = 1;
        if (isArjunaAttack) { m_ArjunaCombo++; m_ArjunaComboTimer = 2.15f; m_KarnaCombo = 0; m_KarnaComboTimer = 0.0f; activeCombo = m_ArjunaCombo; }
        else                { m_KarnaCombo++;  m_KarnaComboTimer  = 2.15f; m_ArjunaCombo = 0; m_ArjunaComboTimer = 0.0f; activeCombo = m_KarnaCombo; }

        if (isArjunaAttack && attacker.GetState() != FighterState::AstralDash)
            attacker.GainEnergy(strike.IsHeavy ? 24.0f : 16.0f);

        m_HitStopTimer = strike.IsHeavy ? 0.060f : 0.030f;
        m_CameraShake  = strike.IsHeavy ? 0.28f  : 0.12f;

        SpawnHitSparks(strike.WorldPos, sparkColor, strike.IsHeavy ? 26 : 15, strike.IsHeavy ? 1.35f : 1.0f);

        FighterState atkState = attacker.GetState();
        bool isKick = (atkState == FighterState::KickCombo || atkState == FighterState::LowSweep || atkState == FighterState::JumpKick);

        if (isKick)                     m_Sound.Play(SoundId::Kick, 0.90f);
        else if (!attacker.HasWeapon()) m_Sound.Play((activeCombo % 2 == 0 || strike.IsHeavy) ? SoundId::Punch2 : SoundId::Punch, 0.92f);
        else if (strike.IsHeavy)        m_Sound.Play(SoundId::HitHeavy, 0.95f);
        else                            m_Sound.Play(m_Sound.HasCustomSound(SoundId::HitFlesh) ? SoundId::HitFlesh : SoundId::SwordClash, 0.85f);

        if (activeCombo >= 2)
            SpawnBloodDrops(strike.WorldPos, static_cast<float>(attacker.GetFacing()), std::min(12, 4 + activeCombo * 2));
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
            float vx = hitDir * (1.4f + (static_cast<float>(std::rand() % 100) / 100.0f) * 3.0f) + ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.6f;
            float vy = 1.0f + (static_cast<float>(std::rand() % 100) / 100.0f) * 2.4f;
            float sz = 0.013f + (static_cast<float>(std::rand() % 100) / 100.0f) * 0.014f;
            m_BloodDrops.push_back({ origin + glm::vec3(0.0f, 0.0f, 0.06f), glm::vec3(vx, vy, 0.0f), sz, false, 18.0f });
        }
        while (m_BloodDrops.size() > 110) m_BloodDrops.erase(m_BloodDrops.begin());
    }

    void Renderer::SpawnDustPuff(const glm::vec3& origin, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float rx = (static_cast<float>(std::rand() % 200) / 100.0f - 1.0f) * 2.6f;
            float ry = (static_cast<float>(std::rand() % 100) / 100.0f) * 1.6f + 0.35f;
            float life = 0.22f + (static_cast<float>(std::rand() % 100) / 400.0f);
            m_Particles.push_back({ origin, glm::vec3(rx, ry, 0.0f), glm::vec3(0.24f, 0.16f, 0.09f), life, life, 0.075f });
        }
    }

    void Renderer::OnResize(int width, int height)
    {
        if (width <= 0 || height <= 0) return;
        m_ScreenWidth = width; m_ScreenHeight = height;
        glViewport(0, 0, width, height);
        m_AspectRatio = static_cast<float>(width) / static_cast<float>(height);
    }

    void Renderer::BeginFrame()
    {
#ifdef __EMSCRIPTEN__
        m_ScreenWidth = 1280;
        m_ScreenHeight = 720;
        EM_ASM({
            var c = document.getElementById('canvas');
            if (c && (c.width !== 1280 || c.height !== 720)) { c.width = 1280; c.height = 720; }
        });
        glViewport(0, 0, 1280, 720);
#endif
        glClearColor(0.92f, 0.68f, 0.32f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void Renderer::Update(float deltaTime)
    {
        if (m_IsPaused) return;

        if (m_CameraShake > 0.0f)         m_CameraShake = std::max(0.0f, m_CameraShake - deltaTime * 2.8f);
        if (m_CrimsonFlashTimer > 0.0f)   m_CrimsonFlashTimer = std::max(0.0f, m_CrimsonFlashTimer - deltaTime);
        if (m_LightningFlashTimer > 0.0f) m_LightningFlashTimer = std::max(0.0f, m_LightningFlashTimer - deltaTime);

        float drainRate = 38.0f * deltaTime;
        m_ArjunaDisplayHealth = (m_ArjunaDisplayHealth > m_Arjuna.GetHealth()) ? std::max(m_Arjuna.GetHealth(), m_ArjunaDisplayHealth - drainRate) : m_Arjuna.GetHealth();
        if (m_Opponent.IsWrathActive()) m_KarnaDisplayHealth = m_Opponent.GetHealth();
        else m_KarnaDisplayHealth = (m_KarnaDisplayHealth > m_Opponent.GetHealth()) ? std::max(m_Opponent.GetHealth(), m_KarnaDisplayHealth - drainRate) : m_Opponent.GetHealth();

        if (m_ArjunaComboTimer > 0.0f) { m_ArjunaComboTimer = std::max(0.0f, m_ArjunaComboTimer - deltaTime); if (m_ArjunaComboTimer <= 0.0f) m_ArjunaCombo = 0; }
        if (m_KarnaComboTimer > 0.0f)  { m_KarnaComboTimer  = std::max(0.0f, m_KarnaComboTimer  - deltaTime); if (m_KarnaComboTimer  <= 0.0f) m_KarnaCombo  = 0; }

        if (!m_RoundOver && m_FinisherPhase == FinisherPhase::None && m_Opponent.ConsumeSuryaExpired())
        {
            m_Sound.StopKarnaTheme();
            m_ArjunaWins++;
            if (m_ArjunaWins >= m_RoundsToWin) StartMatchFinisher(true);
            else
            {
                m_RoundOver = true; m_SlowMoTimer = 1.25f; m_HitStopTimer = 0.14f; m_CameraShake = 0.40f;
                m_Arjuna.TriggerVictory(); m_RoundEndTimer = 3.20f;
                m_BannerText = "ARJUNA WINS ROUND " + std::to_string(m_CurrentRound);
            }
        }

        if (m_Arjuna.ConsumeAstraWrathExpired())
            m_Sound.StopArjunaTheme(m_Opponent.IsWrathActive());

        if (m_Arjuna.IsAstraWrathActive() && m_Opponent.IsWrathActive() && m_PashupataPhase == PashupataPhase::None)
            m_Sound.SetMixState(AudioMixState::BothWrath);

        float simDt = deltaTime;
        if (m_SlowMoTimer > 0.0f) { m_SlowMoTimer = std::max(0.0f, m_SlowMoTimer - deltaTime); simDt = deltaTime * 0.28f; }
        m_SimTimeSeconds += simDt;

        for (size_t i = 0; i < m_Particles.size();)
        {
            m_Particles[i].Pos += m_Particles[i].Vel * simDt;
            m_Particles[i].Vel.y -= 7.5f * simDt;
            m_Particles[i].Life -= simDt;
            if (m_Particles[i].Life <= 0.0f) { m_Particles[i] = m_Particles.back(); m_Particles.pop_back(); }
            else ++i;
        }

        for (size_t i = 0; i < m_BloodDrops.size();)
        {
            auto& b = m_BloodDrops[i];
            if (!b.Landed)
            {
                b.Vel.y -= 18.0f * simDt; b.Pos += b.Vel * simDt;
                if (b.Pos.y <= -1.29f) { b.Pos.y = -1.29f; b.Vel = glm::vec3(0.0f); b.Landed = true; }
            }
            b.Life -= deltaTime;
            if (b.Life <= 0.0f) { m_BloodDrops[i] = m_BloodDrops.back(); m_BloodDrops.pop_back(); }
            else ++i;
        }

        if (m_HitStopTimer > 0.0f) { m_HitStopTimer = std::max(0.0f, m_HitStopTimer - deltaTime); UpdateDynamicCamera(deltaTime); return; }

        if (m_PashupataPhase != PashupataPhase::None)
        {
            m_PashupataTimer += deltaTime;
            float dx = m_Opponent.GetPosition().x - m_Arjuna.GetPosition().x;
            float pushDir = (dx >= 0.0f) ? 1.0f : -1.0f;
            if (std::abs(dx) < 4.2f) m_Opponent.SetPositionX(m_Opponent.GetPosition().x + pushDir * 6.5f * deltaTime);

            if (m_PashupataPhase == PashupataPhase::Meditate)
            {
                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime * 0.15f, m_SimTimeSeconds, m_Arjuna.GetPosition().x);
                m_NextBoltTimer -= deltaTime;
                if (m_NextBoltTimer <= 0.0f)
                {
                    m_NextBoltTimer = 0.55f + (std::rand() % 20) * 0.01f;
                    m_BoltSeed = std::rand() + 1; m_LightningFlashTimer = 0.22f; m_CameraShake = 0.18f;
                    SpawnHitSparks(m_Arjuna.GetPosition() + glm::vec3(0.0f, 0.95f, 0.05f), glm::vec3(0.45f, 0.95f, 1.0f), 14, 1.15f);
                    SpawnDustPuff(glm::vec3(m_Arjuna.GetPosition().x, -1.26f, 0.04f), 6);
                }
                if (m_PashupataTimer >= 6.00f) { m_PashupataPhase = PashupataPhase::LightningStrike; m_PashupataTimer = 0.0f; m_PashupataStrikesDone = 0; }
            }
            else if (m_PashupataPhase == PashupataPhase::LightningStrike)
            {
                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(deltaTime, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                float nextStrikeTime = 0.20f + m_PashupataStrikesDone * 0.75f;
                if (m_PashupataStrikesDone < 3 && m_PashupataTimer >= nextStrikeTime)
                {
                    m_PashupataStrikesDone++;
                    m_BoltSeed = std::rand() + 1; m_LightningFlashTimer = 0.36f; m_CameraShake = 0.58f; m_HitStopTimer = 0.12f;
                    m_Sound.Play(SoundId::HitHeavy, 1.0f); m_Sound.Play(SoundId::HitFlesh, 0.90f);
                    SpawnHitSparks(m_Opponent.GetPosition() + glm::vec3(0.0f, 0.95f, 0.05f), glm::vec3(0.40f, 0.95f, 1.0f), 40, 1.75f);

                    if (m_Opponent.IsWrathActive()) m_Opponent.ReduceWrathTimer(2.0f);
                    else
                    {
                        StrikeInfo bolt{ m_Opponent.GetPosition(), 2.5f, 15.0f, 5.5f, (m_PashupataStrikesDone == 3), false, false, true };
                        m_Opponent.TakeHit(bolt, pushDir, 3);
                        if (m_Opponent.ConsumeFirstDefeat())
                        {
                            m_PashupataPhase = PashupataPhase::None; m_Arjuna.StartAstraWrath(11.5f);
                            m_SuryaPhase = SuryaCinematicPhase::FakeVictory; m_SuryaPhaseTimer = 0.0f; m_Arjuna.TriggerVictory();
                            return;
                        }
                    }
                }
                if (m_PashupataTimer >= 2.50f)
                {
                    m_PashupataPhase = PashupataPhase::None; m_Arjuna.StartAstraWrath(11.5f);
                    if (m_Opponent.IsWrathActive()) m_Sound.SetMixState(AudioMixState::BothWrath);
                }
            }
            UpdateDynamicCamera(deltaTime);
            return;
        }

        if (m_FinisherPhase != FinisherPhase::None)
        {
            m_FinisherTimer += deltaTime;
            Fighter& winner = m_ArjunaWonMatch ? m_Arjuna : m_Opponent;
            Fighter& loser  = m_ArjunaWonMatch ? m_Opponent : m_Arjuna;

            if (m_FinisherPhase == FinisherPhase::KneelDialogue)
            {
                winner.Update(deltaTime, m_SimTimeSeconds, loser.GetPosition().x);
                loser.Update(deltaTime, m_SimTimeSeconds, winner.GetPosition().x);
                if (m_FinisherTimer >= 3.20f) { m_FinisherPhase = FinisherPhase::WalkAndPierce; m_FinisherTimer = 0.0f; }
            }
            else if (m_FinisherPhase == FinisherPhase::WalkAndPierce)
            {
                float dx = loser.GetPosition().x - winner.GetPosition().x;
                float dir = (dx >= 0.0f) ? 1.0f : -1.0f;

                if (winner.GetState() != FighterState::ExecuteFinisher)
                {
                    if (std::abs(dx) > 1.15f) winner.Move(dir * 0.85f, deltaTime);
                    else { winner.Move(0.0f, deltaTime); winner.TriggerExecuteFinisher(); m_FinisherTimer = 0.0f; m_Sound.Play(SoundId::SwingHeavy, 0.90f); }
                }
                else
                {
                    if (!m_FinisherPiercePlayed && m_FinisherTimer >= 0.55f)
                    {
                        m_FinisherPiercePlayed = true;
                        m_Sound.Play(SoundId::FinisherPierce, 1.0f); m_Sound.Play(SoundId::HitHeavy, 0.95f); m_Sound.Play(SoundId::HitFlesh, 0.90f);
                        m_CameraShake = 0.55f; m_HitStopTimer = 0.16f; m_CrimsonFlashTimer = 0.35f;
                        glm::vec3 impactPos = loser.GetPosition() + glm::vec3(0.0f, 0.65f, 0.06f);
                        SpawnHitSparks(impactPos, glm::vec3(1.0f, 0.25f, 0.12f), 36, 1.45f);
                        SpawnBloodDrops(impactPos, dir, 24);
                    }
                    if (m_FinisherTimer >= 1.55f)
                    {
                        m_FinisherPhase = FinisherPhase::HoldImpact; m_FinisherTimer = 0.0f;
                        m_RoundOver = true; m_MatchOver = true;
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
                    m_Sound.StartKarnaTheme();
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
            {
                float awayDir = (m_Arjuna.GetPosition().x <= m_Opponent.GetPosition().x) ? -1.0f : 1.0f;
                float lookTargetX = m_Opponent.GetPosition().x;
                if (m_SuryaPhaseTimer < 1.60f) { m_Arjuna.SetFacing(awayDir > 0.0f ? 1 : -1); m_Arjuna.Move(awayDir * 0.45f, deltaTime); lookTargetX = m_Arjuna.GetPosition().x + awayDir * 5.0f; }
                else                           { m_Arjuna.Move(0.0f, deltaTime); m_Arjuna.SetFacing(awayDir > 0.0f ? -1 : 1); }

                m_Arjuna.Update(deltaTime, m_SimTimeSeconds, lookTargetX);
                m_Opponent.Update(deltaTime, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                if (m_SuryaPhaseTimer >= 4.80f)
                {
                    m_SuryaPhase = SuryaCinematicPhase::LightBeamAscension;
                    m_SuryaPhaseTimer = 0.0f;
                    m_Opponent.TriggerSuryaAscension();
                    m_Sound.Play(SoundId::SuryaBeam, 1.0f);
                }
            }
            else if (m_SuryaPhase == SuryaCinematicPhase::LightBeamAscension)
            {
                m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
                m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

                glm::vec3 dustPos;
                if (m_Opponent.ConsumeLandingDust(dustPos)) { SpawnDustPuff(dustPos, 18); m_Sound.Play(SoundId::FootstepDust, 0.80f); }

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
            if (m_Arjuna.ConsumeSheatheSound() || m_Opponent.ConsumeSheatheSound()) m_Sound.Play(SoundId::SwordWrap, 0.90f);

            glm::vec3 dustPos;
            if (m_Arjuna.ConsumeLandingDust(dustPos))   { SpawnDustPuff(dustPos, 14); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
            if (m_Opponent.ConsumeLandingDust(dustPos)) { SpawnDustPuff(dustPos, 14); m_Sound.Play(SoundId::FootstepDust, 0.65f); }

            if (!m_MatchOver)
            {
                m_RoundEndTimer -= deltaTime;
                if (m_RoundEndTimer <= 0.0f) { m_CurrentRound++; StartRound(); }
            }
            UpdateDynamicCamera(deltaTime);
            return;
        }

        m_RoundTimer = std::max(0.0f, m_RoundTimer - simDt);
        if (m_RoundTimer <= 0.0f)
        {
            if (m_Arjuna.GetHealth() >= m_Opponent.GetHealth())
            {
                m_ArjunaWins++;
                if (m_ArjunaWins >= m_RoundsToWin) StartMatchFinisher(true);
                else { m_RoundOver = true; m_Arjuna.TriggerVictory(); m_RoundEndTimer = 3.20f; m_BannerText = "TIME OVER - ARJUNA WINS ROUND"; }
            }
            else
            {
                m_KarnaWins++;
                if (m_KarnaWins >= m_RoundsToWin) StartMatchFinisher(false);
                else { m_RoundOver = true; m_Opponent.TriggerVictory(); m_RoundEndTimer = 3.20f; m_BannerText = "TIME OVER - KARNA WINS ROUND"; }
            }
            return;
        }

        Fighter& player = m_PlayerIsArjuna ? m_Arjuna : m_Opponent;

        const bool* keys = SDL_GetKeyboardState(nullptr);
        float moveDir = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]  || keys[SDL_SCANCODE_A] || (GetMobileTouchMask() & 1)) moveDir -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D] || (GetMobileTouchMask() & 2)) moveDir += 1.0f;
        bool holdingDown = (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S] || (GetMobileTouchMask() & 8));
        bool holdingForward = (moveDir * static_cast<float>(player.GetFacing()) > 0.5f);

        player.SetBlocking(keys[SDL_SCANCODE_L] || (GetMobileTouchMask() & 64));
        player.SetCrouching(holdingDown);
        player.Move(holdingDown ? 0.0f : moveDir, simDt);

        if (m_PlayerIsArjuna && m_PendingQ && m_Arjuna.GetAstraEnergy() >= 100.0f)
        {
            m_Arjuna.ConsumeFullEnergy();
            m_PashupataPhase = PashupataPhase::Meditate; m_PashupataTimer = 0.0f; m_PashupataStrikesDone = 0; m_NextBoltTimer = 0.35f;
            m_Arjuna.TriggerPashupataMeditate();
            m_Sound.StartArjunaTheme();
            m_PendingQ = false;
            return;
        }

        if (m_PendingE && player.TryPickupWeapon()) m_Sound.Play(SoundId::SwordWrap, 0.85f);
        if (m_PendingUp) player.TriggerJump(moveDir);
        if (m_PendingU)  { player.TriggerFrontFlipSlam(); m_Sound.Play(SoundId::SwingHeavy, 0.85f); }
        if (m_PendingSpace)
        {
            if (holdingForward) { player.TriggerFrontFlipSlam(); m_Sound.Play(SoundId::SwingHeavy, 0.85f); }
            else                { player.TriggerBackflip();      m_Sound.Play(SoundId::SwingLight, 0.65f); }
        }
        if (m_PendingJ) { player.TriggerPunch(holdingDown); m_Sound.Play(SoundId::SwingLight, 0.72f); }
        if (m_PendingK) { player.TriggerKick(holdingDown);  m_Sound.Play(SoundId::SwingLight, 0.72f); }
        if (m_PendingI) { player.TriggerAstralDash();       m_Sound.Play(SoundId::SwingHeavy, 0.90f); }

        m_PendingJ = m_PendingK = m_PendingI = m_PendingU = m_PendingQ = m_PendingE = m_PendingSpace = m_PendingUp = false;

        UpdateAI(simDt);
        m_Arjuna.Update(simDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
        m_Opponent.Update(simDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);

        if (!m_Arjuna.IsAirborne() && !m_Opponent.IsAirborne() && m_Arjuna.GetState() != FighterState::Defeated && m_Opponent.GetState() != FighterState::Defeated)
        {
            float x1 = m_Arjuna.GetPosition().x, x2 = m_Opponent.GetPosition().x, dx = x2 - x1;
            const float minSep = 0.82f;
            if (std::abs(dx) < minSep)
            {
                float dir = (dx >= 0.0f) ? 1.0f : -1.0f, push = (minSep - std::abs(dx)) * 0.5f;
                float newX1 = x1 - dir * push, newX2 = x2 + dir * push;
                if (newX1 < -7.80f) { newX1 = -7.80f; newX2 = -7.80f + minSep; } else if (newX1 > 7.80f) { newX1 = 7.80f; newX2 = 7.80f - minSep; }
                if (newX2 < -7.80f) { newX2 = -7.80f; newX1 = -7.80f + minSep; } else if (newX2 > 7.80f) { newX2 = 7.80f; newX1 = 7.80f - minSep; }
                m_Arjuna.SetPositionX(newX1); m_Opponent.SetPositionX(newX2);
            }
        }

        glm::vec3 dustPos;
        if (m_Arjuna.ConsumeLandingDust(dustPos))   { SpawnDustPuff(dustPos, 10); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
        if (m_Opponent.ConsumeLandingDust(dustPos)) { SpawnDustPuff(dustPos, 10); m_Sound.Play(SoundId::FootstepDust, 0.65f); }
        if (m_Arjuna.ConsumeStepDust(dustPos))      SpawnDustPuff(dustPos, 4);
        if (m_Opponent.ConsumeStepDust(dustPos))    SpawnDustPuff(dustPos, 4);
        if (m_Arjuna.ConsumeSheatheSound() || m_Opponent.ConsumeSheatheSound()) m_Sound.Play(SoundId::SwordWrap, 0.90f);

        ResolveStrike(m_Arjuna, m_Opponent, glm::vec3(0.45f, 0.95f, 1.0f), true);
        ResolveStrike(m_Opponent, m_Arjuna, glm::vec3(1.0f, 0.88f, 0.42f), false);

        if (m_Arjuna.GetHealth() <= 0.0f)
        {
            m_KarnaWins++;
            if (m_KarnaWins >= m_RoundsToWin) StartMatchFinisher(false);
            else
            {
                m_RoundOver = true; m_SlowMoTimer = 0.85f; m_HitStopTimer = 0.14f; m_CameraShake = 0.36f;
                m_Opponent.TriggerVictory(); m_RoundEndTimer = 3.20f;
                m_BannerText = "KARNA WINS ROUND " + std::to_string(m_CurrentRound);
            }
        }

        UpdateDynamicCamera(deltaTime);
    }

    void Renderer::DrawSuryaLightBeam(const glm::mat4& viewProj)
    {
        if (m_SuryaPhase != SuryaCinematicPhase::LightBeamAscension) return;
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight);
        float intensity = glm::clamp(std::sin(m_Opponent.GetSuryaAscensionProgress() * 3.14159f) * 1.35f, 0.0f, 1.0f);
        glm::vec4 clip = viewProj * glm::vec4(m_Opponent.GetPosition().x, -1.32f, 0.0f, 1.0f);
        if (std::abs(clip.w) < 0.0001f) return;
        float targetX = (clip.x / clip.w + 1.0f) * 0.5f * w, groundY = (1.0f - clip.y / clip.w) * 0.5f * h, topX = targetX + 110.0f;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
        m_Hud.DrawQuad({topX-95.0f,0.0f},{topX+95.0f,0.0f},{targetX+195.0f,groundY+18.0f},{targetX-195.0f,groundY+18.0f},glm::vec4(1.0f,0.82f,0.25f,0.18f*intensity));
        m_Hud.DrawQuad({topX-52.0f,0.0f},{topX+52.0f,0.0f},{targetX+112.0f,groundY+10.0f},{targetX-112.0f,groundY+10.0f},glm::vec4(1.0f,0.90f,0.45f,0.28f*intensity));
        m_Hud.DrawQuad({topX-20.0f,0.0f},{topX+20.0f,0.0f},{targetX+46.0f,groundY+4.0f},{targetX-46.0f,groundY+4.0f},glm::vec4(1.0f,0.98f,0.82f,0.36f*intensity));
        m_Hud.End();
    }

    void Renderer::DrawPashupataLightning(const glm::mat4& viewProj)
    {
        if (m_PashupataPhase == PashupataPhase::None) return;
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight);
        const Fighter& target = (m_PashupataPhase == PashupataPhase::LightningStrike) ? m_Opponent : m_Arjuna;
        glm::vec4 clip = viewProj * glm::vec4(target.GetPosition().x, target.GetPosition().y + 0.85f, 0.0f, 1.0f);
        if (std::abs(clip.w) < 0.0001f) return;
        float targetX = (clip.x / clip.w + 1.0f) * 0.5f * w, targetY = (1.0f - clip.y / clip.w) * 0.5f * h;

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
        if (m_PashupataPhase == PashupataPhase::Meditate)
        {
            float pulse = 0.55f + 0.45f * std::sin(m_PashupataTimer * 10.0f);
            m_Hud.DrawQuad({targetX-75.0f,0.0f},{targetX+75.0f,0.0f},{targetX+125.0f,h},{targetX-125.0f,h},glm::vec4(0.18f,0.78f,1.0f,0.14f*pulse));
        }
        if (m_LightningFlashTimer > 0.0f)
        {
            float intensity = glm::clamp(m_LightningFlashTimer / 0.22f, 0.0f, 1.0f);
            float prevX = targetX + static_cast<float>((m_BoltSeed % 90) - 45), prevY = 0.0f;
            for (int i = 1; i <= 10; ++i)
            {
                float frac = static_cast<float>(i) / 10.0f;
                int hash = (m_BoltSeed * 1103515245 + i * 12345) & 0x7FFF;
                float jitter = (i == 10) ? 0.0f : (static_cast<float>(hash % 110) - 55.0f);
                float nextX = glm::mix(prevX, targetX, frac) + jitter * (1.0f - frac * 0.5f), nextY = targetY * frac;
                m_Hud.DrawQuad({prevX-14.0f,prevY},{prevX+14.0f,prevY},{nextX+14.0f,nextY},{nextX-14.0f,nextY},glm::vec4(0.22f,0.85f,1.0f,0.48f*intensity));
                m_Hud.DrawQuad({prevX-4.5f,prevY},{prevX+4.5f,prevY},{nextX+4.5f,nextY},{nextX-4.5f,nextY},glm::vec4(0.92f,0.99f,1.0f,0.95f*intensity));
                prevX = nextX; prevY = nextY;
            }
        }
        m_Hud.End();
    }

    void Renderer::DrawChariotWall(float worldX, int facingDir, float timeSeconds)
    {
        m_SilhouetteShader.SetVec3("uBodyColor", glm::vec3(0.01f, 0.01f, 0.012f));
        m_SilhouetteShader.SetFloat("uEmissiveMix", 0.0f);
        glm::mat4 root = glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(worldX, -1.32f, -0.14f)), glm::vec3(static_cast<float>(facingDir), 1.0f, 1.0f));

        auto drawBox = [&](float cx, float cy, float w, float h, float rotDeg = 0.0f, float zOff = 0.0f) {
            glm::mat4 m = glm::translate(root, glm::vec3(cx, cy, zOff));
            if (std::abs(rotDeg) > 0.001f) m = glm::rotate(m, glm::radians(rotDeg), glm::vec3(0.0f, 0.0f, 1.0f));
            m_SilhouetteShader.SetMat4("uModel", glm::scale(m, glm::vec3(w, h, 0.04f)));
            m_CubeMesh.Draw();
        };
        auto drawCircle = [&](float cx, float cy, float rx, float ry, float zOff = 0.0f) {
            m_SilhouetteShader.SetMat4("uModel", glm::scale(glm::translate(root, glm::vec3(cx, cy, zOff)), glm::vec3(rx, ry, 1.0f)));
            m_JointCircleMesh.Draw();
        };
        auto drawSpokedWheel = [&](float wx, float wy, float radius, float rimThick, int spokes, float zOff) {
            const float pi = 3.14159265f;
            float segLen = 2.0f * radius * std::tan(pi / 24.0f) + 0.03f;
            for (int i = 0; i < 24; ++i) { float a = (i / 24.0f) * 2.0f * pi; drawBox(wx + std::cos(a) * radius, wy + std::sin(a) * radius, rimThick, segLen, glm::degrees(a), zOff); }
            for (int i = 0; i < spokes; ++i) drawBox(wx, wy, 0.042f, radius * 1.94f, (i / static_cast<float>(spokes)) * 180.0f, zOff);
            drawCircle(wx, wy, radius * 0.24f, radius * 0.24f, zOff + 0.005f);
        };

        drawSpokedWheel(0.02f, 0.74f, 0.74f, 0.095f, 8, 0.03f);
        drawSpokedWheel(-0.98f, 0.56f, 0.56f, 0.075f, 6, -0.02f);
        drawBox(-0.18f, 0.80f, 2.55f, 0.16f, 0.0f, 0.01f); drawBox(-0.12f, 0.94f, 2.25f, 0.18f, 0.0f, 0.01f);
        drawBox(1.12f, 1.18f, 0.22f, 0.78f, -14.0f, 0.02f); drawBox(1.26f, 1.56f, 0.16f, 0.42f, -32.0f, 0.02f);
        drawCircle(1.36f, 1.72f, 0.11f, 0.09f, 0.02f); drawBox(1.32f, 0.58f, 0.62f, 0.10f, -26.0f, 0.01f);
        drawBox(-0.08f, 1.38f, 2.05f, 0.09f, 0.0f, 0.015f);
        for (int i = 0; i < 6; ++i) drawBox(-0.96f + i * 0.36f, 1.14f, 0.075f, 0.46f, 0.0f, 0.012f);
        drawBox(-1.26f, 1.16f, 0.18f, 0.72f, 12.0f, 0.015f);
        const float pillarXs[4] = { -0.96f, -0.34f, 0.32f, 0.92f };
        for (int i = 0; i < 4; ++i) { float thick = (i == 0 || i == 3) ? 0.11f : 0.075f; drawBox(pillarXs[i], 1.76f, thick, 1.38f, 0.0f, 0.005f); drawBox(pillarXs[i], 2.40f, thick * 2.1f, 0.10f, 0.0f, 0.008f); }
        drawBox(-0.02f, 2.48f, 2.52f, 0.12f, 0.0f, 0.012f); drawBox(-1.28f, 2.54f, 0.28f, 0.08f, -24.0f, 0.012f); drawBox(1.24f, 2.54f, 0.28f, 0.08f, 24.0f, 0.012f);
        drawBox(-0.02f, 2.62f, 2.10f, 0.16f, 0.0f, 0.012f); drawCircle(-0.02f, 2.68f, 0.92f, 0.52f, 0.012f); drawCircle(-0.02f, 3.16f, 0.22f, 0.16f, 0.012f);
        drawBox(-0.02f, 3.36f, 0.09f, 0.34f, 0.0f, 0.012f); drawBox(-0.02f, 3.58f, 0.045f, 0.22f, 0.0f, 0.012f);

        float poleX = 0.94f; drawBox(poleX, 2.58f, 0.06f, 3.45f, 0.0f, 0.018f); drawBox(poleX, 4.38f, 0.09f, 0.24f, 0.0f, 0.018f);
        float windPhase = timeSeconds * 4.8f + (facingDir > 0 ? 0.0f : 2.1f), prevX = poleX, prevY = 4.02f;
        for (int s = 0; s < 7; ++s)
        {
            float t0 = s / 7.0f, nextX = prevX - 0.28f, nextY = prevY + std::sin(windPhase - s * 0.65f) * (0.07f + t0 * 0.14f) - 0.03f;
            float dx = nextX - prevX, dy = nextY - prevY, angleDeg = glm::degrees(std::atan2(dy, dx)), thickness = glm::mix(0.38f, 0.08f, t0);
            drawBox((prevX + nextX) * 0.5f, (prevY + nextY) * 0.5f, std::sqrt(dx * dx + dy * dy) + 0.04f, thickness, angleDeg, 0.016f);
            if (s >= 4) drawBox((prevX + nextX) * 0.5f, (prevY + nextY) * 0.5f - 0.14f, std::sqrt(dx * dx + dy * dy) + 0.03f, thickness * 0.65f, angleDeg - 12.0f, 0.015f);
            prevX = nextX; prevY = nextY;
        }
    }

    void Renderer::DrawChapterBackdrop()
    {
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight), tSec = m_SimTimeSeconds;
        const bool useRangabhoomi = (m_IsStoryMode && m_StoryChapter == 1 && m_HasRangabhoomiBg);
        const Texture& activeArenaBg = useRangabhoomi ? m_RangabhoomiBg : m_KurukshetraBg;
        if (useRangabhoomi || m_HasKurukshetraBg)
        {
            float zoomNorm = glm::clamp((m_CamZ - 5.10f) / 10.70f, 0.0f, 1.0f);
            float bgScale = glm::mix(1.24f, 1.06f, zoomNorm), bgW = w * bgScale, bgH = h * bgScale;
            float bgX = glm::clamp((w - bgW) * 0.5f - m_CamX * (w * 0.012f), w - bgW, 0.0f);
            float bgY = glm::clamp((h - bgH) * 0.5f, h - bgH, 0.0f);
            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            m_SpriteRenderer.DrawTexture(activeArenaBg, bgX, bgY, bgW, bgH);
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
        else { m_Hud.Begin(m_ScreenWidth, m_ScreenHeight); DrawFallbackKurukshetraBackdrop(w, h, tSec); m_Hud.End(); }
    }

    void Renderer::DrawJaggedGround(const glm::mat4& viewProj)
    {
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight);
        glm::vec4 inkBlack(0.01f, 0.01f, 0.012f, 1.0f);
        auto projectWorld = [&](const glm::vec3& worldPos) -> glm::vec2 {
            glm::vec4 clip = viewProj * glm::vec4(worldPos, 1.0f);
            if (std::abs(clip.w) < 0.0001f) return { -1000.0f, h };
            return { (clip.x / clip.w + 1.0f) * 0.5f * w, (1.0f - clip.y / clip.w) * 0.5f * h };
        };
        float groundY = projectWorld({ m_CamX, -1.32f, 0.0f }).y;
        float zoomScale = glm::clamp(5.60f / m_CamZ, 0.36f, 1.15f);

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
        m_Hud.DrawRect(0.0f, groundY, w, std::max(0.0f, h - groundY + 40.0f), inkBlack);
        for (int i = -74; i <= 74; ++i)
        {
            float worldX = i * 0.30f;
            glm::vec2 sp = projectWorld({ worldX, -1.32f, 0.0f });
            if (sp.x < -80.0f || sp.x > w + 80.0f) continue;
            int hIdx = std::abs(i * 17 + 31);
            float halfRockW = (18.0f + (hIdx % 12)) * zoomScale, rockH = (4.0f + (hIdx % 8)) * zoomScale;
            m_Hud.DrawTriangle({ sp.x - halfRockW, groundY + 2.0f }, { sp.x, groundY - rockH }, { sp.x + halfRockW, groundY + 2.0f }, inkBlack);
            bool nearChariot = (std::abs(worldX) >= 7.6f && std::abs(worldX) <= 11.2f);
            if (nearChariot || (hIdx % 4 == 0))
            {
                float bladeH = (nearChariot ? (22.0f + (hIdx % 4) * 6.0f) : (12.0f + (hIdx % 3) * 5.0f)) * zoomScale;
                float lean = ((i % 2) == 0 ? 9.0f : -9.0f) * zoomScale;
                m_Hud.DrawTriangle({ sp.x - 3.0f * zoomScale, groundY + 1.0f }, { sp.x + lean, groundY - bladeH }, { sp.x + 4.0f * zoomScale, groundY + 1.0f }, inkBlack);
            }
        }
        m_Hud.End();
    }

    void Renderer::DrawFallbackKurukshetraBackdrop(float w, float h, float)
    {
        float groundY = h * 0.85f;
        m_Hud.DrawRect(0.0f, 0.0f, w, groundY, glm::vec4(0.92f, 0.72f, 0.36f, 1.0f));
        m_Hud.DrawRect(0.0f, groundY, w, h - groundY, glm::vec4(0.01f, 0.01f, 0.012f, 1.0f));
    }

    void Renderer::Draw(const Camera&)
    {
        if (!m_Initialized) return;

        float currentTime = static_cast<float>(SDL_GetTicks()) * 0.001f;
        float frameDt = glm::clamp(currentTime - m_LastFrameTime, 0.0001f, 0.05f);
        m_LastFrameTime = currentTime;

        PollInputs(frameDt);

        if (m_Screen == GameScreen::InMatch)
        {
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
        }
        else
        {
            m_SimTimeSeconds += frameDt;
            m_Arjuna.Update(frameDt, m_SimTimeSeconds, m_Opponent.GetPosition().x);
            m_Opponent.Update(frameDt, m_SimTimeSeconds, m_Arjuna.GetPosition().x);
        }

        DrawChapterBackdrop();

        float shakeScale = m_CamZ / 5.5f;
        float shakeX = std::sin(m_SimTimeSeconds * 68.0f) * m_CameraShake * shakeScale;
        float shakeY = std::cos(m_SimTimeSeconds * 54.0f) * m_CameraShake * 0.7f * shakeScale;

        glm::vec3 camPos(m_CamX + shakeX, m_CamY + shakeY, m_CamZ);
        glm::mat4 view = glm::lookAt(camPos, glm::vec3(m_CamX, m_CamY, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(38.0f), m_AspectRatio, 0.1f, 100.0f);
        glm::mat4 viewProj = projection * view;

        m_SpriteSilShader.Bind(); m_SpriteSilShader.SetMat4("uView", view); m_SpriteSilShader.SetMat4("uProjection", projection);
        m_SilhouetteShader.Bind(); m_SilhouetteShader.SetMat4("uView", view); m_SilhouetteShader.SetMat4("uProjection", projection); m_SilhouetteShader.SetVec3("uViewPos", camPos);

        DrawChariotWall(-9.55f,  1, m_SimTimeSeconds);
        DrawChariotWall( 9.55f, -1, m_SimTimeSeconds);
        m_Arjuna.DrawSilhouette(m_SilhouetteShader, m_ShadowAnatomy, &m_ArjunaSprites.Set);
        m_Opponent.DrawSilhouette(m_SilhouetteShader, m_ShadowAnatomy, &m_KarnaSprites.Set);

        if (m_Screen == GameScreen::InMatch)
        {
            m_SilhouetteShader.Bind();
            m_SilhouetteShader.SetFloat("uEmissiveMix", 1.0f);
            for (const auto& p : m_Particles)
            {
                float alpha = glm::clamp(p.Life / p.MaxLife, 0.0f, 1.0f);
                m_SilhouetteShader.SetVec3("uEmissiveColor", p.Color);
                m_SilhouetteShader.SetMat4("uModel", glm::scale(glm::translate(glm::mat4(1.0f), p.Pos), glm::vec3(p.Size * alpha)));
                m_CubeMesh.Draw();
            }
            for (const auto& b : m_BloodDrops)
            {
                glm::mat4 m = glm::translate(glm::mat4(1.0f), b.Pos);
                m_SilhouetteShader.SetVec3("uEmissiveColor", b.Landed ? glm::vec3(0.36f, 0.01f, 0.01f) : glm::vec3(0.62f, 0.02f, 0.02f));
                m_SilhouetteShader.SetMat4("uModel", glm::scale(m, b.Landed ? glm::vec3(b.Size * 1.9f, b.Size * 0.35f, 1.0f) : glm::vec3(b.Size * 0.65f, b.Size * 1.55f, 1.0f)));
                m_JointCircleMesh.Draw();
            }
            DrawSuryaLightBeam(viewProj);
            DrawPashupataLightning(viewProj);
            DrawJaggedGround(viewProj);
            DrawDuelHUD();
#ifdef __EMSCRIPTEN__
            EM_ASM({ if (window.setMobileOverlayState) window.setMobileOverlayState(1, $0, $1); }, m_IsPaused ? 1 : 0, m_MatchOver ? 1 : 0);
#endif
        }
        else
        {
#ifdef __EMSCRIPTEN__
            EM_ASM({ if (window.setMobileOverlayState) window.setMobileOverlayState(0, 0, 0); });
#endif
            if (m_Screen == GameScreen::StoryCutscene)
            {
                DrawStoryCutsceneUI();
            }
            else
            {
                DrawJaggedGround(viewProj);
                DrawMenuUI();
            }
        }
    
    }

    void Renderer::DrawMenuUI()     
    {
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight), cx = w * 0.5f;
        glm::vec4 obsidian(0.04f, 0.03f, 0.03f, 0.92f), goldTrim(0.86f, 0.68f, 0.30f, 0.95f), goldText(0.98f, 0.90f, 0.66f, 1.0f);
        glm::vec4 energyCyan(0.28f, 0.85f, 1.0f, 1.0f), wrathGold(1.0f, 0.80f, 0.20f, 1.0f), trackDark(0.14f, 0.08f, 0.06f, 0.95f);

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
        m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.02f, 0.01f, 0.01f, 0.52f));

        if (m_Screen == GameScreen::TitleMenu)
        {
            m_Hud.DrawText("MAHARATHI", cx, h * 0.15f, 64.0f, wrathGold, true);
            m_Hud.DrawText("KURUKSHETRA DUEL  -  POWERED BY ASHBURN", cx, h * 0.26f, 15.0f, goldText, true);

            const char* items[5] = { "PLAY CAMPAIGN", "START DUEL", "CONTROLS", "AUDIO SETTINGS", "EXIT" };
            for (int i = 0; i < 5; ++i)
            {
                bool sel = (i == m_MenuCursor);
                float bw = 320.0f, bh = 42.0f, bx = cx - bw * 0.5f, by = h * 0.38f + i * 52.0f;
                m_Hud.DrawSlantedBar(bx - 3.0f, by - 2.0f, bw + 6.0f, bh + 4.0f, 12.0f, 12.0f, sel ? energyCyan : goldTrim);
                m_Hud.DrawSlantedBar(bx, by, bw, bh, 12.0f, 12.0f, obsidian);
                m_Hud.DrawText(items[i], cx, by + 11.0f, 20.0f, sel ? energyCyan : goldText, true);
            }
            m_Hud.DrawText("W/S NAVIGATE   ENTER SELECT", cx, h - 46.0f, 14.0f, goldText, true);
        }
        else if (m_Screen == GameScreen::PreFightSetup)
        {
            m_Hud.DrawText("CHOOSE YOUR WARRIOR", cx, h * 0.08f, 30.0f, wrathGold, true);

            float pSize = 176.0f, py = h * 0.19f;
            float leftPx = w * 0.22f - pSize * 0.5f, rightPx = w * 0.78f - pSize * 0.5f;
            m_Hud.DrawRect(leftPx - 5.0f,  py - 5.0f, pSize + 10.0f, pSize + 10.0f, m_PlayerIsArjuna ? energyCyan : goldTrim);
            m_Hud.DrawRect(rightPx - 5.0f, py - 5.0f, pSize + 10.0f, pSize + 10.0f, !m_PlayerIsArjuna ? wrathGold : goldTrim);

            m_Hud.DrawText(m_PlayerIsArjuna ? "ARJUNA (YOU)" : "ARJUNA (AI)", w * 0.22f, h * 0.47f, 20.0f, m_PlayerIsArjuna ? energyCyan : goldText, true);
            m_Hud.DrawText("VS", cx, h * 0.31f, 44.0f, wrathGold, true);
            m_Hud.DrawText(!m_PlayerIsArjuna ? "KARNA (YOU)" : "KARNA (AI)", w * 0.78f, h * 0.47f, 20.0f, !m_PlayerIsArjuna ? wrathGold : goldText, true);

            const char* diffNames[3] = { "APPRENTICE", "WARRIOR", "MAHARATHI" };
            std::string rows[4] = {
                std::string("PLAY AS: < ") + (m_PlayerIsArjuna ? "ARJUNA" : "KARNA") + " >",
                std::string("AI LEVEL: < ") + diffNames[m_AIDifficulty] + " >",
                std::string("MATCH: < ") + (m_RoundsToWin == 2 ? "BEST OF 3" : "BEST OF 5") + " >",
                "ENTER ARENA"
            };
            for (int i = 0; i < 4; ++i)
            {
                bool sel = (i == m_SetupCursor);
                float bw = 420.0f, bh = 38.0f, bx = cx - bw * 0.5f, by = h * 0.54f + i * 50.0f;
                m_Hud.DrawSlantedBar(bx - 3.0f, by - 2.0f, bw + 6.0f, bh + 4.0f, 12.0f, 12.0f, sel ? energyCyan : goldTrim);
                m_Hud.DrawSlantedBar(bx, by, bw, bh, 12.0f, 12.0f, obsidian);
                m_Hud.DrawText(rows[i], cx, by + 9.0f, 18.0f, sel ? (i == 3 ? wrathGold : energyCyan) : goldText, true);
            }
            m_Hud.DrawText("A/D CHANGE   ENTER FIGHT   ESC BACK", cx, h - 38.0f, 14.0f, goldText, true);
        }
        else if (m_Screen == GameScreen::ControlsOverlay)
        {
            float bw = 640.0f, bh = 420.0f, bx = cx - bw * 0.5f, by = h * 0.5f - bh * 0.5f;
            m_Hud.DrawRect(bx - 4.0f, by - 4.0f, bw + 8.0f, bh + 8.0f, goldTrim);
            m_Hud.DrawRect(bx, by, bw, bh, obsidian);
            m_Hud.DrawText("COMBAT CONTROLS", cx, by + 20.0f, 28.0f, wrathGold, true);

            const char* lines[9] = {
                "A / D or ARROWS       MOVE",
                "W / S                 JUMP / CROUCH",
                "J (x3) / S+J          SWORD COMBO / LOW SLASH",
                "K (x2) / S+K          KICK COMBO / SWEEP",
                "SPACE / U             BACKFLIP / FRONT FLIP SLAM",
                "L (TAP)               BLOCK / PERFECT PARRY",
                "I / Q (100% BAR)      ASTRAL DASH / PASHUPATASTRA",
                "E                     PICK UP DROPPED SWORD",
                "P / R / M             PAUSE / RESTART / MUTE"
            };
            for (int i = 0; i < 9; ++i)
                m_Hud.DrawText(lines[i], bx + 46.0f, by + 76.0f + i * 32.0f, 15.0f, goldText, false);

            m_Hud.DrawText("PRESS ESC OR ENTER TO RETURN", cx, by + bh - 34.0f, 14.0f, energyCyan, true);
        }
        else if (m_Screen == GameScreen::AudioSettings)
        {
            float bw = 520.0f, bh = 350.0f, bx = cx - bw * 0.5f, by = h * 0.5f - bh * 0.5f;
            m_Hud.DrawRect(bx - 4.0f, by - 4.0f, bw + 8.0f, bh + 8.0f, goldTrim);
            m_Hud.DrawRect(bx, by, bw, bh, obsidian);
            m_Hud.DrawText("AUDIO SETTINGS", cx, by + 22.0f, 28.0f, wrathGold, true);

            float rawMus = m_Sound.GetRawMusicVolume();
            float sfxVol = m_Sound.GetSfxVolume();
            int musPct = static_cast<int>(std::round(rawMus * 100.0f));
            int sfxPct = static_cast<int>(std::round(sfxVol * 100.0f));

            m_Hud.DrawText("MUSIC VOLUME: " + std::to_string(musPct), cx, by + 76.0f, 17.0f, m_AudioCursor == 0 ? energyCyan : goldText, true);
            m_Hud.DrawRect(cx - 140.0f, by + 102.0f, 280.0f, 10.0f, trackDark);
            m_Hud.DrawRect(cx - 140.0f, by + 102.0f, 280.0f * rawMus, 10.0f, m_Sound.IsMusicMuted() ? goldTrim : energyCyan);

            m_Hud.DrawText("SFX VOLUME: " + std::to_string(sfxPct), cx, by + 136.0f, 17.0f, m_AudioCursor == 1 ? energyCyan : goldText, true);
            m_Hud.DrawRect(cx - 140.0f, by + 162.0f, 280.0f, 10.0f, trackDark);
            m_Hud.DrawRect(cx - 140.0f, by + 162.0f, 280.0f * sfxVol, 10.0f, wrathGold);

            m_Hud.DrawText(std::string("MUSIC MUTE: < ") + (m_Sound.IsMusicMuted() ? "MUTED" : "ON") + " >", cx, by + 204.0f, 18.0f, m_AudioCursor == 2 ? energyCyan : goldText, true);
            m_Hud.DrawText("BACK TO MENU", cx, by + 254.0f, 18.0f, m_AudioCursor == 3 ? wrathGold : goldText, true);
            m_Hud.DrawText("A/D ADJUST   ESC BACK", cx, by + bh - 30.0f, 13.0f, goldText, true);
        }
        m_Hud.End();

        if (m_Screen == GameScreen::PreFightSetup)
        {
            float pSize = 176.0f, py = h * 0.19f;
            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            if (m_ArjunaSprites.HasPortrait) m_SpriteRenderer.DrawTexture(m_ArjunaSprites.Portrait, w * 0.22f - pSize * 0.5f, py, pSize, pSize);
            if (m_KarnaSprites.HasPortrait)  m_SpriteRenderer.DrawTexture(m_KarnaSprites.Portrait,  w * 0.78f - pSize * 0.5f, py, pSize, pSize);
            m_SpriteRenderer.End();
        }
    }

    void Renderer::DrawDuelHUD()
    {
        float w = static_cast<float>(m_ScreenWidth), h = static_cast<float>(m_ScreenHeight), centerX = w * 0.5f;
        float barW = w * 0.24f, barH = 15.0f, barY = 58.0f, gapFromCenter = 56.0f, slant = 14.0f;
        float leftBarX = centerX - gapFromCenter - barW, rightBarX = centerX + gapFromCenter;
        float portSize = 136.0f, portY = 10.0f, leftPortX = leftBarX - portSize - 14.0f, rightPortX = rightBarX + barW + 14.0f;

        glm::vec4 obsidian(0.04f,0.03f,0.03f,0.94f), goldTrim(0.86f,0.68f,0.30f,0.95f), goldText(0.98f,0.90f,0.66f,1.0f);
        glm::vec4 trackDark(0.11f,0.05f,0.04f,0.92f), drainGhost(0.98f,0.88f,0.55f,0.95f), hpDeep(0.78f,0.12f,0.05f,1.0f);
        glm::vec4 hpBright(0.98f,0.38f,0.10f,0.92f), energyCyan(0.28f,0.85f,1.0f,0.95f), wrathGold(1.0f,0.80f,0.20f,1.0f);

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        if (m_FinisherPhase == FinisherPhase::None)
        {
            auto drawPortraitFrame = [&](float px, float py, const glm::vec4& trimCol) {
                m_Hud.DrawRect(px-6.0f,py-6.0f,portSize+12.0f,portSize+12.0f,obsidian);
                m_Hud.DrawRect(px-3.0f,py-3.0f,portSize+6.0f,portSize+6.0f,trimCol);
                m_Hud.DrawRect(px-1.0f,py-1.0f,portSize+2.0f,portSize+2.0f,obsidian);
            };
            drawPortraitFrame(leftPortX,  portY, (m_Arjuna.GetAstraEnergy() >= 100.0f || m_Arjuna.IsAstraWrathActive()) ? energyCyan : goldTrim);
            drawPortraitFrame(rightPortX, portY, m_Opponent.IsWrathActive() ? wrathGold : goldTrim);

            float p1Ratio = glm::clamp(m_Arjuna.GetHealth() / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
            float p1Ghost = glm::clamp(m_ArjunaDisplayHealth / m_Arjuna.GetMaxHealth(), 0.0f, 1.0f);
            float p1Energy = glm::clamp(m_Arjuna.GetAstraEnergy() / 100.0f, 0.0f, 1.0f);

            std::string pName = GetPlayerUsername();
m_Hud.DrawText(m_PlayerIsArjuna ? pName : "ARJUNA", leftBarX + 12.0f, 26.0f, 18.0f, m_Arjuna.IsAstraWrathActive() ? energyCyan : goldText, false);
            m_Hud.DrawSlantedBar(leftBarX-4.0f,barY-3.0f,barW+8.0f,barH+6.0f,slant,slant,m_Arjuna.IsAstraWrathActive()?energyCyan:goldTrim);
            m_Hud.DrawSlantedBar(leftBarX-2.0f,barY-1.5f,barW+4.0f,barH+3.0f,slant,slant,obsidian);
            m_Hud.DrawSlantedBar(leftBarX,barY,barW,barH,slant,slant,trackDark);
            if (p1Ghost > 0.001f) m_Hud.DrawSlantedBar(leftBarX,barY,barW*p1Ghost,barH,slant,slant,drainGhost);
            if (p1Ratio > 0.001f)
            {
                m_Hud.DrawSlantedBar(leftBarX,barY,barW*p1Ratio,barH,slant,slant,hpDeep);
                m_Hud.DrawSlantedBar(leftBarX+2.0f,barY+1.0f,std::max(0.0f,barW*p1Ratio-4.0f),barH*0.42f,slant*0.5f,slant*0.5f,hpBright);
            }

            float subW = barW * 0.66f, subY = barY + barH + 5.0f;
            m_Hud.DrawSlantedBar(leftBarX+12.0f,subY-1.0f,subW+2.0f,7.0f,8.0f,8.0f,obsidian);
            if (p1Energy > 0.001f) m_Hud.DrawSlantedBar(leftBarX+13.0f,subY,subW*p1Energy,5.0f,7.0f,7.0f,energyCyan);

            if (m_Arjuna.IsAstraWrathActive())
                m_Hud.DrawText("ASTRA WRATH " + std::to_string(static_cast<int>(std::ceil(m_Arjuna.GetAstraWrathTimer()))), leftBarX + 12.0f, subY + 12.0f, 13.0f, energyCyan, false);
            else if (m_PlayerIsArjuna && p1Energy >= 0.99f && m_PashupataPhase == PashupataPhase::None)
                m_Hud.DrawText("PRESS Q PASHUPATASTRA", leftBarX + 12.0f, subY + 12.0f, 13.0f, energyCyan, false);

            float pipY = subY + 13.0f;
            for (int i = 0; i < m_RoundsToWin; ++i)
            {
                float px = (leftBarX + barW) - 28.0f - i * 30.0f;
                m_Hud.DrawSlantedBar(px-2.0f,pipY-1.5f,24.0f,9.0f,6.0f,6.0f,goldTrim);
                m_Hud.DrawSlantedBar(px,pipY,20.0f,6.0f,5.0f,5.0f,(i<m_ArjunaWins)?energyCyan:obsidian);
            }

            const Fighter& player = m_PlayerIsArjuna ? m_Arjuna : m_Opponent;
            if (!player.HasWeapon() && !m_RoundOver && m_SuryaPhase == SuryaCinematicPhase::None && std::abs(player.GetPosition().x - player.GetDroppedWeaponPos().x) < 1.15f)
                m_Hud.DrawText("PRESS E TO PICK UP SWORD", centerX, h * 0.76f, 16.0f, goldText, true);

            float p2Ratio = glm::clamp(m_Opponent.GetHealth() / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);
            float p2Ghost = glm::clamp(m_KarnaDisplayHealth / m_Opponent.GetMaxHealth(), 0.0f, 1.0f);

            m_Hud.DrawText(!m_PlayerIsArjuna ? pName : "KARNA", rightBarX + barW - 146.0f, 26.0f, 18.0f, m_Opponent.IsWrathActive() ? wrathGold : goldText, false);
            m_Hud.DrawSlantedBar(rightBarX-4.0f,barY-3.0f,barW+8.0f,barH+6.0f,-slant,-slant,m_Opponent.IsWrathActive()?wrathGold:goldTrim);
            m_Hud.DrawSlantedBar(rightBarX-2.0f,barY-1.5f,barW+4.0f,barH+3.0f,-slant,-slant,obsidian);
            m_Hud.DrawSlantedBar(rightBarX,barY,barW,barH,-slant,-slant,trackDark);

            float p2GhostW = barW * p2Ghost, p2FillW = barW * p2Ratio;
            if (p2Ghost > 0.001f) m_Hud.DrawSlantedBar(rightBarX+(barW-p2GhostW),barY,p2GhostW,barH,-slant,-slant,drainGhost);
            if (p2Ratio > 0.001f)
            {
                m_Hud.DrawSlantedBar(rightBarX+(barW-p2FillW),barY,p2FillW,barH,-slant,-slant,m_Opponent.IsWrathActive()?wrathGold:hpDeep);
                m_Hud.DrawSlantedBar(rightBarX+(barW-p2FillW)+2.0f,barY+1.0f,std::max(0.0f,p2FillW-4.0f),barH*0.42f,-slant*0.5f,-slant*0.5f,m_Opponent.IsWrathActive()?goldText:hpBright);
            }

            m_Hud.DrawSlantedBar(rightBarX+(barW-subW)-14.0f,subY-1.0f,subW+2.0f,7.0f,-8.0f,-8.0f,obsidian);
            if (m_Opponent.IsWrathActive())
            {
                std::string wrathLabel = m_PlayerIsArjuna ? "SURVIVE " : "SURYA WRATH ";
                m_Hud.DrawText(wrathLabel + std::to_string(static_cast<int>(std::ceil(m_Opponent.GetWrathTimer()))), rightBarX + 8.0f, subY + 12.0f, 14.0f, wrathGold, false);
            }

            for (int i = 0; i < m_RoundsToWin; ++i)
            {
                float px = rightBarX + 6.0f + i * 30.0f;
                m_Hud.DrawSlantedBar(px-2.0f,pipY-1.5f,24.0f,9.0f,-6.0f,-6.0f,goldTrim);
                m_Hud.DrawSlantedBar(px,pipY,20.0f,6.0f,-5.0f,-5.0f,(i<m_KarnaWins)?hpBright:obsidian);
            }

            float medW = 86.0f, medH = 54.0f, medX = centerX - medW * 0.5f, medY = 24.0f;
            m_Hud.DrawSlantedBar(medX-2.0f,medY-2.0f,medW+4.0f,medH+4.0f,10.0f,-10.0f,goldTrim);
            m_Hud.DrawSlantedBar(medX,medY,medW,medH,9.0f,-9.0f,obsidian);
            int secs = static_cast<int>(std::ceil(m_RoundTimer));
            m_Hud.DrawText((secs < 10 ? "0" : "") + std::to_string(secs), centerX, 32.0f, 36.0f, goldText, true);

            auto drawComboWidget = [&](int hits, float timer, bool leftSide, const glm::vec4& accent) {
                if (hits < 2 || timer <= 0.0f) return;
                float cx = leftSide ? 68.0f : (w - 230.0f), cy = 166.0f;
                std::string rank = (hits >= 5) ? "DIVINE" : ((hits >= 4) ? "SAVAGE" : ((hits >= 3) ? "BRUTAL" : "STRIKE"));
                m_Hud.DrawSlantedBar(cx-14.0f,cy-8.0f,178.0f,62.0f,12.0f,12.0f,glm::vec4(0.04f,0.03f,0.03f,0.78f));
                m_Hud.DrawSlantedBar(cx-14.0f,cy+50.0f,178.0f*glm::clamp(timer/2.15f,0.0f,1.0f),4.0f,6.0f,6.0f,accent);
                m_Hud.DrawText(std::to_string(hits) + " HITS", cx, cy, 28.0f, goldText, false);
                m_Hud.DrawText(rank, cx + 4.0f, cy + 31.0f, 14.0f, accent, false);
            };
            drawComboWidget(m_ArjunaCombo, m_ArjunaComboTimer, true, energyCyan);
            drawComboWidget(m_KarnaCombo,  m_KarnaComboTimer,  false, wrathGold);
        }

        if (m_PashupataPhase == PashupataPhase::Meditate)
        {
            float barHeight = h * 0.10f, flashAlpha = glm::clamp(m_LightningFlashTimer / 0.22f, 0.0f, 1.0f) * 0.28f;
            m_Hud.DrawRect(0.0f,0.0f,w,h,glm::vec4(0.02f,0.08f,0.18f,0.42f));
            if (flashAlpha > 0.01f) m_Hud.DrawRect(0.0f,0.0f,w,h,glm::vec4(0.55f,0.94f,1.0f,flashAlpha));
            m_Hud.DrawRect(0.0f,0.0f,w,barHeight,obsidian); m_Hud.DrawRect(0.0f,h-barHeight,w,barHeight,obsidian);
            const std::string l1 = "OM NAMAH SHIVAYA...", l2 = "PASHUPATASTRA AWAKENS!";
            size_t c1 = std::min(l1.size(), static_cast<size_t>(m_PashupataTimer * 14.0f));
            size_t c2 = (m_PashupataTimer > 2.2f) ? std::min(l2.size(), static_cast<size_t>((m_PashupataTimer - 2.2f) * 18.0f)) : 0;
            m_Hud.DrawText(l1.substr(0, c1), centerX, h - barHeight + 12.0f, 16.0f, goldText, true);
            if (c2 > 0) m_Hud.DrawText(l2.substr(0, c2), centerX, h - barHeight + 36.0f, 24.0f, energyCyan, true);
        }
        else if (m_PashupataPhase == PashupataPhase::LightningStrike && m_LightningFlashTimer > 0.0f)
            m_Hud.DrawRect(0.0f,0.0f,w,h,glm::vec4(0.65f,0.96f,1.0f,glm::clamp(m_LightningFlashTimer/0.36f,0.0f,1.0f)*0.55f));

        if (m_CrimsonFlashTimer > 0.0f)
            m_Hud.DrawRect(0.0f,0.0f,w,h,glm::vec4(0.75f,0.04f,0.02f,glm::clamp(m_CrimsonFlashTimer/0.35f,0.0f,1.0f)*0.42f));

        if (m_FinisherPhase != FinisherPhase::None)
        {
            float barHeight = h * 0.11f;
            m_Hud.DrawRect(0.0f,0.0f,w,barHeight,obsidian); m_Hud.DrawRect(0.0f,h-barHeight,w,barHeight,obsidian);
            if (m_FinisherPhase == FinisherPhase::KneelDialogue)
            {
                const std::string line = m_ArjunaWonMatch ? "YOUR DESTINY ENDS HERE, RADHEYA." : "FALL, PARTHA. THE SUN REIGNS SUPREME.";
                m_Hud.DrawText(m_ArjunaWonMatch ? "ARJUNA" : "KARNA", centerX, h - barHeight + 12.0f, 14.0f, m_ArjunaWonMatch ? energyCyan : wrathGold, true);
                m_Hud.DrawText(line.substr(0, std::min(line.size(), static_cast<size_t>(m_FinisherTimer * 18.0f))), centerX, h - barHeight + 34.0f, 20.0f, goldText, true);
            }
        }

        if (m_SuryaPhase == SuryaCinematicPhase::FakeVictory)
        {
            float by = h * 0.36f;
            m_Hud.DrawRect(0.0f,by-4.0f,w,2.0f,goldTrim); m_Hud.DrawRect(0.0f,by-2.0f,w,72.0f,glm::vec4(0.03f,0.02f,0.02f,0.72f)); m_Hud.DrawRect(0.0f,by+70.0f,w,2.0f,goldTrim);
            m_Hud.DrawText(m_PlayerIsArjuna ? "YOU WON!" : "DEFEATED...", centerX, by + 16.0f, 36.0f, goldText, true);
        }
        else if (m_SuryaPhase == SuryaCinematicPhase::TypingWarning)
        {
            const std::string l1 = "THE SUN DOES NOT SET ON A TRUE WARRIOR", l2 = "THE FIGHT IS NOT OVER!";
            size_t c1 = std::min(l1.size(), static_cast<size_t>(m_SuryaPhaseTimer * 18.0f));
            size_t c2 = (m_SuryaPhaseTimer > 2.4f) ? std::min(l2.size(), static_cast<size_t>((m_SuryaPhaseTimer - 2.4f) * 18.0f)) : 0;
            float by = h * 0.34f;
            m_Hud.DrawRect(0.0f,by-4.0f,w,2.0f,goldTrim); m_Hud.DrawRect(0.0f,by-2.0f,w,92.0f,glm::vec4(0.02f,0.01f,0.01f,0.82f)); m_Hud.DrawRect(0.0f,by+90.0f,w,2.0f,goldTrim);
            m_Hud.DrawText(l1.substr(0, c1), centerX, by + 14.0f, 22.0f, goldText, true);
            if (c2 > 0) m_Hud.DrawText(l2.substr(0, c2), centerX, by + 48.0f, 26.0f, wrathGold, true);
        }
        else if (m_RoundIntroTimer > 0.0f || m_RoundOver)
        {
            float by = h * 0.36f;
            m_Hud.DrawRect(0.0f,by-4.0f,w,2.0f,goldTrim); m_Hud.DrawRect(0.0f,by-2.0f,w,78.0f,glm::vec4(0.03f,0.02f,0.02f,0.72f)); m_Hud.DrawRect(0.0f,by+76.0f,w,2.0f,goldTrim);
            m_Hud.DrawText(m_BannerText, centerX, by + 14.0f, 34.0f, goldText, true);
            if (m_MatchOver) m_Hud.DrawText("R REMATCH   BACKSPACE MAIN MENU", centerX, by + 52.0f, 14.0f, wrathGold, true);
        }

        if (m_AudioToastTimer > 0.0f)
        {
            float tw = 240.0f, tx = centerX - tw * 0.5f, ty = h - 56.0f;
            m_Hud.DrawRect(tx-2.0f,ty-2.0f,tw+4.0f,34.0f,goldTrim); m_Hud.DrawRect(tx,ty,tw,30.0f,obsidian);
            m_Hud.DrawText(m_AudioToastText, centerX, ty + 7.0f, 15.0f, goldText, true);
        }
        m_Hud.End();

        if (m_FinisherPhase == FinisherPhase::None)
        {
            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            if (m_ArjunaSprites.HasPortrait) m_SpriteRenderer.DrawTexture(m_ArjunaSprites.Portrait, leftPortX, portY, portSize, portSize);
            if (m_KarnaSprites.HasPortrait)  m_SpriteRenderer.DrawTexture(m_KarnaSprites.Portrait, rightPortX, portY, portSize, portSize);
            m_SpriteRenderer.End();
        }

        if (m_IsPaused)
        {
            m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.02f, 0.01f, 0.01f, 0.62f));
            float bw = 460.0f, bh = 228.0f, bx = centerX - bw * 0.5f, by = h * 0.5f - bh * 0.5f;
            m_Hud.DrawRect(bx-4.0f,by-4.0f,bw+8.0f,bh+8.0f,goldTrim); m_Hud.DrawRect(bx,by,bw,bh,obsidian);
            m_Hud.DrawText("PAUSED", centerX, by + 22.0f, 38.0f, goldText, true);
            m_Hud.DrawText("P / ESC  RESUME", centerX, by + 80.0f, 15.0f, energyCyan, true);
            m_Hud.DrawText("R        RESTART MATCH", centerX, by + 110.0f, 15.0f, wrathGold, true);
            m_Hud.DrawText("BACKSPACE MAIN MENU", centerX, by + 140.0f, 15.0f, goldText, true);
            m_Hud.DrawText("M MUTE  [ ] MUSIC  , . SFX", centerX, by + 178.0f, 13.0f, goldText, true);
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
        m_SpriteQuadVBO = m_SpriteQuadVAO = 0;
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

    namespace
    {
        struct StoryBeatDef
        {
            const char* Title;
            const char* Speaker;
            const char* Text;
            const char* VoicePath;
            int ThemeId;
            float DurationSec;
        };

        constexpr StoryBeatDef kChapter1Beats[6] = {
            {
                "HASTINAPUR & THE RANGABHOOMI",
                "SANJAYA",
                "Hastinapur gleams in pride, yet the arena roars for one name alone: Arjuna! Arjuna! Arjuna!",
                "Assets/Audio/Story/ch1_01.wav",
                1,
                16.0f
            },
            {
                "THE CHANT ECHOES",
                "SANJAYA",
                "Every banner in the royal gallery rises as Arjuna steps onto the sands with unmatched poise.",
                "Assets/Audio/Story/ch1_02.wav",
                1,
                11.0f
            },
            {
                "THE UNINVITED RIVAL",
                "SANJAYA",
                "Then the roar falters - Karna enters unannounced, carrying solar fire in his gaze.",
                "Assets/Audio/Story/ch1_03.wav",
                3,
                10.0f
            },
            {
                "WORDS LIKE STEEL",
                "SANJAYA",
                "Challenge and counter-challenge strike harder than iron before a single blade is drawn.",
                "Assets/Audio/Story/ch1_04.wav",
                2,
                19.0f
            },
            {
                "DURYODHANA'S DECREE",
                "SANJAYA",
                "Crowned ruler of Anga in the heat of the moment, Karna stands ready to claim his duel.",
                "Assets/Audio/Story/ch1_05.wav",
                1,
                19.0f
            },
            {
                "FIRST BLOOD AT KURUKSHETRA",
                "SANJAYA",
                "Two destinies lock eyes under the open sky - the Rangabhoomi duel is about to begin.",
                "Assets/Audio/Story/ch1_06.wav",
                3,
                30.0f
            }
        };

        constexpr int kChapter1BeatCount = 6;
        float s_BeatElapsed = 0.0f;
        int s_LastSubShotKey = -999;
        float s_SubShotStartTime = 0.0f;
        Uint64 s_LastStoryTick = 0;

        void DrawFlowerShower(HudRenderer& hud, float w, float h, float timeSec, int count, float alphaScale)
        {
            const glm::vec4 palette[4] = {
                glm::vec4(1.00f, 0.72f, 0.14f, 0.85f * alphaScale), // marigold gold
                glm::vec4(0.98f, 0.42f, 0.12f, 0.82f * alphaScale), // saffron orange
                glm::vec4(0.92f, 0.18f, 0.28f, 0.78f * alphaScale), // rose crimson
                glm::vec4(1.00f, 0.90f, 0.55f, 0.75f * alphaScale)  // soft jasmine
            };

            for (int i = 0; i < count; ++i)
            {
                float seed = static_cast<float>(i) * 1.6180339f;
                float speedY = 65.0f + std::fmod(seed * 47.0f, 75.0f);
                float baseX = std::fmod(seed * 317.0f, w);
                float startOffset = std::fmod(seed * 193.0f, h + 120.0f);
                float py = std::fmod(startOffset + timeSec * speedY, h + 120.0f) - 60.0f;
                float sway = std::sin(timeSec * (1.8f + std::fmod(seed, 1.5f)) + seed * 6.0f) * 34.0f;
                float px = baseX + sway;

                float pw = 9.0f + std::fmod(seed * 11.0f, 7.0f);
                float ph = 5.0f + std::fmod(seed * 7.0f, 5.0f);
                float slant = std::sin(timeSec * 3.0f + seed * 4.0f) * 6.0f;
                hud.DrawSlantedBar(px, py, pw, ph, slant, -slant, palette[i % 4]);
            }
        }

        void DrawEmbers(HudRenderer& hud, float w, float h, float timeSec, int count)
        {
            for (int i = 0; i < count; ++i)
            {
                float seed = static_cast<float>(i) * 2.173f;
                float speedY = 42.0f + std::fmod(seed * 39.0f, 58.0f);
                float baseX = std::fmod(seed * 409.0f, w);
                float startOffset = std::fmod(seed * 251.0f, h + 80.0f);
                float py = h + 40.0f - std::fmod(startOffset + timeSec * speedY, h + 80.0f);
                float px = baseX + std::sin(timeSec * 2.2f + seed * 5.0f) * 24.0f;
                float sz = 3.0f + std::fmod(seed * 5.0f, 4.0f);
                float glow = 0.45f + 0.45f * std::sin(timeSec * 5.0f + seed * 9.0f);
                hud.DrawRect(px, py, sz, sz, glm::vec4(1.0f, 0.58f, 0.14f, glow * 0.78f));
            }
        }

        void DrawThunderEffect(HudRenderer& hud, float w, float h, float timeSec, float cycleSec, float triggerOffset, bool warmGold)
        {
            float local = std::fmod(timeSec + triggerOffset, cycleSec);
            if (local > 0.42f) return;

            // Double-flicker thunder flash
            float flash = 0.0f;
            if (local < 0.09f)                       flash = 1.0f - (local / 0.09f);
            else if (local > 0.14f && local < 0.34f) flash = (1.0f - ((local - 0.14f) / 0.20f)) * 0.75f;

            if (flash <= 0.01f) return;

            glm::vec4 skyTint = warmGold
                ? glm::vec4(1.00f, 0.88f, 0.55f, flash * 0.28f)
                : glm::vec4(0.75f, 0.90f, 1.00f, flash * 0.30f);
            hud.DrawRect(0.0f, 0.0f, w, h, skyTint);

            // Stylized jagged lightning bolt from top sky
            int strikeIdx = static_cast<int>((timeSec + triggerOffset) / cycleSec);
            float boltX = w * (0.20f + std::fmod(static_cast<float>(strikeIdx) * 0.37f, 0.60f));
            float boltY = 52.0f;
            float segH = (h * 0.52f) / 5.0f;
            glm::vec4 coreColor(0.96f, 0.98f, 1.00f, flash * 0.92f);
            glm::vec4 glowColor = warmGold
                ? glm::vec4(1.00f, 0.76f, 0.24f, flash * 0.45f)
                : glm::vec4(0.35f, 0.78f, 1.00f, flash * 0.48f);

            for (int s = 0; s < 5; ++s)
            {
                float dir = ((s + strikeIdx) % 2 == 0) ? 1.0f : -1.0f;
                float slant = dir * (22.0f + s * 6.0f);
                hud.DrawSlantedBar(boltX - 5.0f, boltY, 14.0f - s * 1.5f, segH + 4.0f, slant, slant, glowColor);
                hud.DrawSlantedBar(boltX, boltY, 5.0f - s * 0.5f, segH + 2.0f, slant, slant, coreColor);
                boltX += slant * 0.65f;
                boltY += segH;
            }
        }
    }

    void Renderer::StartStoryChapter(int chapter)
    {
        m_StoryChapter = (chapter > 0) ? chapter : 1;
        m_IsStoryMode = true;
        m_StoryPanelIdx = 0;
        m_StoryTypeTimer = 0.0f;
        m_StoryPanelAnim = 0.0f;
        s_BeatElapsed = 0.0f;
        s_LastSubShotKey = -999;
        s_SubShotStartTime = 0.0f;
        s_LastStoryTick = SDL_GetTicks();

        m_Sound.SetStoryMuteBgm(true);
        m_Sound.StartStoryCrowd("Assets/Audio/Story/arena_crowd.wav", 0.08f);
        m_Sound.PlayVoiceFile(kChapter1Beats[0].VoicePath);
        m_Screen = GameScreen::StoryCutscene;
    }

    void Renderer::AdvanceStoryPanel(bool forceAdvance)
    {
        (void)forceAdvance;
        if (m_StoryChapter != 1)
        {
            m_Sound.StopVoice();
            m_Sound.StopStoryCrowd();
            m_Sound.SetStoryMuteBgm(false);
            m_Screen = GameScreen::PreFightSetup;
            m_SetupCursor = 0;
            return;
        }

        if (m_StoryPanelIdx + 1 < kChapter1BeatCount)
        {
            m_StoryPanelIdx++;
            m_StoryTypeTimer = 0.0f;
            m_StoryPanelAnim = 0.0f;
            s_BeatElapsed = 0.0f;
            s_LastSubShotKey = -999;
            s_SubShotStartTime = 0.0f;
            s_LastStoryTick = SDL_GetTicks();
            m_Sound.PlayVoiceFile(kChapter1Beats[m_StoryPanelIdx].VoicePath);
        }
        else
        {
            m_Sound.StopVoice();
            m_Sound.StopStoryCrowd();
            m_Sound.SetStoryMuteBgm(false);
            m_Screen = GameScreen::PreFightSetup;
            m_SetupCursor = 0;
        }
    }

    void Renderer::DrawStoryCutsceneUI()
    {
        const float w = static_cast<float>(m_ScreenWidth);
        const float h = static_cast<float>(m_ScreenHeight);

        int beatIdx = std::max(0, std::min(m_StoryPanelIdx, kChapter1BeatCount - 1));
        const StoryBeatDef& beat = kChapter1Beats[beatIdx];

        Uint64 nowTick = SDL_GetTicks();
        float dt = (s_LastStoryTick > 0 && nowTick >= s_LastStoryTick)
            ? (static_cast<float>(nowTick - s_LastStoryTick) * 0.001f)
            : (1.0f / 60.0f);
        s_LastStoryTick = nowTick;
        if (dt > 0.05f) dt = 0.05f;

        s_BeatElapsed += dt;
        m_StoryTypeTimer += dt;
        float t = s_BeatElapsed;
        bool voicePlaying = m_Sound.IsVoicePlaying();

        // Auto-advance timed cleanly to each dialogue's exact duration (+0.35s breath)
        if (t >= beat.DurationSec + 0.35f)
        {
            AdvanceStoryPanel(true);
            return;
        }

        int activeImg = std::min(7, beatIdx + 1);
        bool useCustomOpeningTex = false;
        const Texture* customTexPtr = nullptr;
        int subShotKey = beatIdx * 10;

        if (beatIdx == 0)
        {
            // 16s total: 0-4.5s Hastinapur aerial glide, 4.5-16s Arjun crowd chant
            if (t < 4.5f && m_HasHastinapurAerialTex)
            {
                useCustomOpeningTex = true;
                customTexPtr = &m_HastinapurAerialTex;
                subShotKey = 1;
            }
            else if (m_HasArjunChantTex)
            {
                useCustomOpeningTex = true;
                customTexPtr = &m_ArjunChantTex;
                subShotKey = 2;
            }
            else
            {
                activeImg = 0;
                subShotKey = 0;
            }
        }
        else if (beatIdx == 1)
        {
            // 11s total: 0-5.5s p2, 5.5-11s p3
            activeImg = (t < 5.5f) ? 1 : 2;
            subShotKey = (t < 5.5f) ? 10 : 11;
        }
        else if (beatIdx == 2)
        {
            // 10s total: p4 Karna's dramatic arrival
            activeImg = 3;
            subShotKey = 20;
        }
        else if (beatIdx == 3)
        {
            // 19s total: Arjuna taunting Karna -> back-and-forth between Arjuna (p5) and tight zoom on Karna (p4)
            // Keeps Duryodhana holding the crown strictly out of this beat
            int step = static_cast<int>(std::floor(t / 4.75f)) % 2;
            activeImg = (step == 0) ? 4 : 3;
            subShotKey = 30 + step;
        }
        else if (beatIdx == 4)
        {
            // 19s total: Duryodhana's coronation decree (p6 -> p7)
            activeImg = (t < 9.5f) ? 5 : 6;
            subShotKey = (t < 9.5f) ? 40 : 41;
        }
        else
        {
            // 30s total: smooth climactic standoff on p8 (no abrupt stuttery cut)
            activeImg = 7;
            subShotKey = 50;
        }

        if (subShotKey != s_LastSubShotKey)
        {
            s_LastSubShotKey = subShotKey;
            s_SubShotStartTime = t;
        }
        float subTime = std::max(0.0f, t - s_SubShotStartTime);

        // Balanced crowd bed: audible ambience that ducks cleanly under Hindi voiceovers
        float crowdTarget = 0.14f;
        if (subShotKey == 1)                        crowdTarget = 0.10f;
        else if (subShotKey == 2 || activeImg == 1) crowdTarget = 0.20f;
        else if (activeImg == 2 || activeImg == 3)  crowdTarget = 0.08f;
        if (voicePlaying)                           crowdTarget *= 0.45f;
        m_Sound.SetStoryCrowdGain(crowdTarget);

        // Smooth, stutter-free cinematic camera choreography
        float scale = 1.06f;
        float panX = 0.0f;
        float panY = 0.0f;
        float flashAlpha = 0.0f;
        glm::vec4 flashColor(1.0f, 0.88f, 0.45f, 1.0f);

        if (subShotKey == 1)
        {
            // Sweeping aerial glide over Hastinapur
            scale = 1.04f + std::min(0.12f, subTime * 0.025f);
            panX = -38.0f + std::min(76.0f, subTime * 16.0f);
            panY = 12.0f - std::min(24.0f, subTime * 5.0f);
        }
        else if (subShotKey == 2)
        {
            // Impact snap-zoom + golden flash for ARJUN! crowd chant
            float snap = std::max(0.0f, 1.0f - subTime * 4.0f);
            scale = 1.08f + snap * 0.10f + std::min(0.12f, subTime * 0.012f);
            panX = std::sin(subTime * 1.4f) * 14.0f;
            panY = std::sin(subTime * 1.8f) * 6.0f;
            flashAlpha = snap * 0.30f;
            flashColor = glm::vec4(1.0f, 0.82f, 0.30f, 1.0f);
        }
        else if (subShotKey == 10 || subShotKey == 11)
        {
            // Heroic push-in & lateral drift
            float dir = (subShotKey == 10) ? 1.0f : -1.0f;
            scale = 1.05f + std::min(0.14f, subTime * 0.024f);
            panX = dir * (-24.0f + std::min(48.0f, subTime * 8.5f));
            panY = std::sin(subTime * 1.2f) * 5.0f;
        }
        else if (subShotKey == 20)
        {
            // Karna's arrival: intense solar zoom-in
            float snap = std::max(0.0f, 1.0f - subTime * 3.2f);
            scale = 1.06f + std::min(0.18f, subTime * 0.018f);
            panX = std::sin(subTime * 0.9f) * 10.0f;
            panY = 12.0f - std::min(24.0f, subTime * 2.4f);
            flashAlpha = snap * 0.28f;
            flashColor = glm::vec4(1.0f, 0.38f, 0.12f, 1.0f);
        }
        else if (subShotKey == 30)
        {
            // Arjuna's taunt: crisp push-in from left
            float snap = std::max(0.0f, 1.0f - subTime * 4.5f);
            scale = 1.08f + snap * 0.06f + std::min(0.10f, subTime * 0.020f);
            panX = -20.0f + std::min(40.0f, subTime * 8.0f);
            panY = std::cos(subTime * 1.4f) * 4.0f;
            flashAlpha = snap * 0.16f;
            flashColor = glm::vec4(0.35f, 0.85f, 1.0f, 1.0f);
        }
        else if (subShotKey == 31)
        {
            // Karna reaction: tight dramatic zoom-in on Karna's face/stance
            float snap = std::max(0.0f, 1.0f - subTime * 4.5f);
            scale = 1.18f + snap * 0.08f + std::min(0.14f, subTime * 0.028f);
            panX = 14.0f - std::min(28.0f, subTime * 5.5f);
            panY = -10.0f + std::sin(subTime * 1.2f) * 4.0f;
            flashAlpha = snap * 0.20f;
            flashColor = glm::vec4(1.0f, 0.48f, 0.14f, 1.0f);
        }
        else if (subShotKey == 40 || subShotKey == 41)
        {
            // Regal coronation decree: steady majestic zoom + golden flash
            float snap = std::max(0.0f, 1.0f - subTime * 3.0f);
            scale = 1.05f + std::min(0.15f, subTime * 0.015f);
            panX = (subShotKey == 40 ? -1.0f : 1.0f) * (24.0f - std::min(48.0f, subTime * 5.0f));
            panY = -6.0f + std::sin(subTime * 0.8f) * 6.0f;
            flashAlpha = snap * 0.24f;
            flashColor = glm::vec4(1.0f, 0.78f, 0.20f, 1.0f);
        }
        else
        {
            // 30s finale: butter-smooth, stutter-free epic push-in + gentle breathing drift
            float snap = std::max(0.0f, 1.0f - subTime * 2.5f);
            scale = 1.04f + std::min(0.20f, subTime * 0.0065f);
            panX = std::sin(subTime * 0.45f) * 20.0f;
            panY = std::cos(subTime * 0.35f) * 10.0f;
            flashAlpha = snap * 0.22f;
            flashColor = glm::vec4(0.95f, 0.28f, 0.16f, 1.0f);
        }

        const bool hasCustom = (useCustomOpeningTex && customTexPtr != nullptr);
        const bool canDrawCustom = hasCustom && (
            (customTexPtr == &m_HastinapurAerialTex && m_HasHastinapurAerialTex) ||
            (customTexPtr == &m_ArjunChantTex && m_HasArjunChantTex)
        );
        const bool canDrawPanel = !hasCustom && (activeImg >= 0 && activeImg < 8) && m_HasStoryPanel[activeImg];

        if (canDrawCustom || canDrawPanel)
        {
            const Texture& texToDraw = canDrawCustom ? *customTexPtr : m_StoryPanels[activeImg];
            float drawW = w * scale;
            float drawH = h * scale;
            float drawX = (w - drawW) * 0.5f + panX;
            float drawY = (h - drawH) * 0.5f + panY;

            m_SpriteRenderer.Begin(m_ScreenWidth, m_ScreenHeight);
            m_SpriteRenderer.DrawTexture(texToDraw, drawX, drawY, drawW, drawH, glm::vec4(1.0f));
            m_SpriteRenderer.End();
        }

        m_Hud.Begin(m_ScreenWidth, m_ScreenHeight);

        // Atmospheric particles: flowerings on celebratory/royal beats, embers & thunder on dramatic beats
        if (subShotKey == 2)
            DrawFlowerShower(m_Hud, w, h, t, 42, 1.0f);
        else if (beatIdx == 1)
            DrawFlowerShower(m_Hud, w, h, t, 30, 0.85f);
        else if (beatIdx == 4)
            DrawFlowerShower(m_Hud, w, h, t, 36, 0.95f);

        if (beatIdx == 2)
        {
            DrawEmbers(m_Hud, w, h, t, 26);
            DrawThunderEffect(m_Hud, w, h, t, 4.2f, 3.6f, true);
        }
        else if (beatIdx == 3)
        {
            DrawThunderEffect(m_Hud, w, h, t, 4.75f, 0.2f, false);
        }
        else if (beatIdx == 5)
        {
            DrawEmbers(m_Hud, w, h, t, 38);
            DrawThunderEffect(m_Hud, w, h, t, 6.5f, 4.5f, false);
        }

        if (flashAlpha > 0.01f)
        {
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(flashColor.r, flashColor.g, flashColor.b, std::min(0.75f, flashAlpha)));
        }

        // Smooth shot-entry fade-in for cinematic transitions
        if (subTime < 0.30f)
        {
            float fade = (1.0f - (subTime / 0.30f)) * 0.55f;
            m_Hud.DrawRect(0.0f, 0.0f, w, h, glm::vec4(0.0f, 0.0f, 0.0f, fade));
        }

        // Sleek widescreen cinema letterbox bars
        const float barH = 54.0f;
        m_Hud.DrawRect(0.0f, 0.0f, w, barH, glm::vec4(0.02f, 0.015f, 0.015f, 0.94f));
        m_Hud.DrawRect(0.0f, h - barH, w, barH, glm::vec4(0.02f, 0.015f, 0.015f, 0.94f));

        glm::vec4 goldLeaf(0.95f, 0.76f, 0.24f, 1.0f);
        glm::vec4 inkBlack(0.03f, 0.02f, 0.02f, 0.92f);
        glm::vec4 ivoryPaper(0.98f, 0.94f, 0.84f, 1.0f);

        m_Hud.DrawSlantedBar(20.0f, 10.0f, 410.0f, 34.0f, 0.0f, 14.0f, goldLeaf);
        m_Hud.DrawSlantedBar(23.0f, 13.0f, 402.0f, 28.0f, 0.0f, 12.0f, inkBlack);
        m_Hud.DrawText(std::string(beat.Title) + "  (" + std::to_string(beatIdx + 1) + "/" + std::to_string(kChapter1BeatCount) + ")", 38.0f, 20.0f, 14.0f, goldLeaf, false);

        m_Hud.DrawSlantedBar(w - 160.0f, 10.0f, 140.0f, 34.0f, 14.0f, 0.0f, goldLeaf);
        m_Hud.DrawSlantedBar(w - 157.0f, 13.0f, 134.0f, 28.0f, 12.0f, 0.0f, inkBlack);
        m_Hud.DrawText("SKIP >>", w - 90.0f, 20.0f, 14.0f, ivoryPaper, true);

        m_Hud.End();
    }
}
