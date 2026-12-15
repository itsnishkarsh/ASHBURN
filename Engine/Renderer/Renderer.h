#pragma once

#include "Audio/SoundEngine.h"
#include "Gameplay/Fighter.h"
#include "Renderer/Camera.h"
#include "Renderer/HudRenderer.h"
#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/SpriteRenderer.h"
#include "Renderer/Texture.h"
#include "Scene/Scene.h"

#include <string>
#include <vector>

namespace Ashburn
{
    enum class GameScreen
    {
        TitleMenu,
        StoryCutscene,
        PreFightSetup,
        ControlsOverlay,
        AudioSettings,
        InMatch
    };

    enum class ArenaChapter
    {
        Chapter1_Kurukshetra_Karna,
        Chapter2_DronaAshram_Trial,
        Chapter3_Khandava_Inferno
    };

    enum class SuryaCinematicPhase { None, FakeVictory, TypingWarning, LightBeamAscension };
    enum class FinisherPhase       { None, KneelDialogue, WalkAndPierce, HoldImpact };
    enum class PashupataPhase      { None, Meditate, LightningStrike };

    struct SparkParticle
    {
        glm::vec3 Pos, Vel, Color;
        float Life, MaxLife, Size;
    };

    struct BloodDrop
    {
        glm::vec3 Pos, Vel;
        float Size;
        bool Landed;
        float Life;
    };

    struct CharacterTextures
    {
        Texture Head, Torso, Coat, UpperArm, Forearm, Thigh, Calf, Foot, Weapon, Portrait;
        bool HasPortrait = false;
        CharacterSpriteSet Set{};
        void DestroyAll();
    };

    class Renderer
    {
    public:
        Renderer() = default;
        ~Renderer();

       bool Initialize();
        void OnResize(int width, int height);
        void BeginFrame();
        void Update(float deltaTime);
        void Draw(const Camera& camera);
        void EndFrame();     // <--- Add this back
        void Shutdown();     // <--- Add this back

        void SetChapter(ArenaChapter chapter);

    private:
        Shader m_LitShader, m_SilhouetteShader, m_SpriteSilShader;
        HudRenderer m_Hud;
        SpriteRenderer m_SpriteRenderer;
        SoundEngine m_Sound;

        unsigned int m_SpriteQuadVAO = 0, m_SpriteQuadVBO = 0;

        CharacterTextures m_ArjunaSprites, m_KarnaSprites;

        Mesh m_CubeMesh, m_ArjunaBladeMesh, m_KarnaBladeMesh;
        Mesh m_HeadProfileMesh, m_Torso2DMesh, m_Dhoti2DMesh;
        Mesh m_UpperArm2DMesh, m_Forearm2DMesh, m_Thigh2DMesh;
        Mesh m_Calf2DMesh, m_Foot2DMesh, m_JointCircleMesh;
        ShadowAnatomyMeshes m_ShadowAnatomy{};

        Texture m_KurukshetraBg;
        bool m_HasKurukshetraBg = false;
        Texture m_RangabhoomiBg;
        bool m_HasRangabhoomiBg = false;
        Texture m_StoryPanels[8];
        bool m_HasStoryPanel[8]{};
        Texture m_HastinapurAerialTex;
        Texture m_ArjunChantTex;
        bool m_HasHastinapurAerialTex = false;
        bool m_HasArjunChantTex = false;

        Scene m_Scene;
        Fighter m_Arjuna, m_Opponent;

        GameScreen m_Screen = GameScreen::TitleMenu;
        int m_MenuCursor = 0;
        bool m_IsStoryMode = false;
        int m_StoryChapter = 1;
        int m_StoryPanelIdx = 0;
        float m_StoryTypeTimer = 0.0f;
        float m_StoryPanelAnim = 0.0f;
        int m_SetupCursor = 0;
        int m_AudioCursor = 0;
        bool m_PlayerIsArjuna = true;
        int m_AIDifficulty = 1; // 0 = Apprentice, 1 = Warrior, 2 = Maharathi
        int m_RoundsToWin = 2;  // 2 = Best of 3, 3 = Best of 5

        ArenaChapter m_CurrentChapter = ArenaChapter::Chapter1_Kurukshetra_Karna;
        std::vector<SparkParticle> m_Particles;
        std::vector<BloodDrop> m_BloodDrops;

        int m_ScreenWidth = 1280, m_ScreenHeight = 720;
        float m_AspectRatio = 1280.0f / 720.0f;

        float m_CamX = 0.0f, m_CamY = -0.02f, m_CamZ = 6.00f;

        float m_LastFrameTime = 0.0f, m_SimAccumulator = 0.0f, m_SimTimeSeconds = 0.0f;
        bool m_IsPaused = false;

        bool m_PrevPauseKey = false, m_PrevMuteKey = false;
        bool m_PrevMusDown = false, m_PrevMusUp = false, m_PrevSfxDown = false, m_PrevSfxUp = false;
        bool m_PrevMenuUp = false, m_PrevMenuDown = false, m_PrevMenuLeft = false, m_PrevMenuRight = false;
        bool m_PrevConfirm = false, m_PrevBack = false;
        float m_AudioToastTimer = 0.0f;
        std::string m_AudioToastText;

        float m_RoundTimer = 99.0f, m_AIDecisionTimer = 0.0f;
        int m_AIMode = 0;
        bool m_AIQueuedCounter = false;

        int m_ArjunaWins = 0, m_KarnaWins = 0, m_CurrentRound = 1;
        float m_RoundIntroTimer = 0.0f, m_RoundEndTimer = 0.0f;
        bool m_RoundOver = false, m_MatchOver = false;
        std::string m_BannerText;

        SuryaCinematicPhase m_SuryaPhase = SuryaCinematicPhase::None;
        float m_SuryaPhaseTimer = 0.0f;

        PashupataPhase m_PashupataPhase = PashupataPhase::None;
        float m_PashupataTimer = 0.0f;
        int m_PashupataStrikesDone = 0;
        float m_LightningFlashTimer = 0.0f, m_NextBoltTimer = 0.0f;
        int m_BoltSeed = 1;

        FinisherPhase m_FinisherPhase = FinisherPhase::None;
        float m_FinisherTimer = 0.0f;
        bool m_ArjunaWonMatch = true, m_FinisherPiercePlayed = false;
        float m_CrimsonFlashTimer = 0.0f;

        float m_ArjunaDisplayHealth = 110.0f, m_KarnaDisplayHealth = 100.0f;
        int m_ArjunaCombo = 0, m_KarnaCombo = 0;
        float m_ArjunaComboTimer = 0.0f, m_KarnaComboTimer = 0.0f;

        float m_HitStopTimer = 0.0f, m_SlowMoTimer = 0.0f, m_CameraShake = 0.0f;
        bool m_Initialized = false;

        bool m_PrevJ = false, m_PrevK = false, m_PrevI = false, m_PrevU = false, m_PrevQ = false;
        bool m_PrevE = false, m_PrevSpace = false, m_PrevUp = false;
        bool m_PendingJ = false, m_PendingK = false, m_PendingI = false, m_PendingU = false, m_PendingQ = false;
        bool m_PendingE = false, m_PendingSpace = false, m_PendingUp = false;

        void InitSpriteQuad();
        void LoadCharacterSprites(CharacterTextures& outTex, const std::string& folder);
        void PollInputs(float deltaTime);
        void PollMenuInputs();
        void StartStoryChapter(int chapter);
        void AdvanceStoryPanel(bool forceAdvance = false);
        void DrawStoryCutsceneUI();
        void ResetMatch();
        void StartRound();
        void StartMatchFinisher(bool arjunaWon);
        void UpdateDynamicCamera(float deltaTime);
        void UpdateAI(float deltaTime);
        void ResolveStrike(Fighter& attacker, Fighter& defender, const glm::vec3& sparkColor, bool isArjunaAttack);
        void SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count, float speedScale = 1.0f);
        void SpawnBloodDrops(const glm::vec3& origin, float hitDir, int count);
        void SpawnDustPuff(const glm::vec3& origin, int count = 10);
        void DrawChapterBackdrop();
        void DrawChariotWall(float worldX, int facingDir, float timeSeconds);
        void DrawSuryaLightBeam(const glm::mat4& viewProj);
        void DrawPashupataLightning(const glm::mat4& viewProj);
        void DrawJaggedGround(const glm::mat4& viewProj);
        void DrawFallbackKurukshetraBackdrop(float w, float h, float tSec);
        void DrawMenuUI();
        void DrawDuelHUD();
    };
}
