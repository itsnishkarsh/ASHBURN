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
    enum class ArenaChapter
    {
        Chapter1_Kurukshetra_Karna,
        Chapter2_DronaAshram_Trial,
        Chapter3_Khandava_Inferno
    };

    enum class SuryaCinematicPhase
    {
        None,
        FakeVictory,
        TypingWarning,
        LightBeamAscension
    };

    enum class FinisherPhase
    {
        None,
        KneelDialogue,
        WalkAndPierce,
        HoldImpact
    };

    enum class PashupataPhase
    {
        None,
        Meditate,
        LightningStrike
    };

    struct SparkParticle
    {
        glm::vec3 Pos;
        glm::vec3 Vel;
        glm::vec3 Color;
        float Life;
        float MaxLife;
        float Size;
    };

    struct BloodDrop
    {
        glm::vec3 Pos;
        glm::vec3 Vel;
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
        void EndFrame();
        void Shutdown();

        void SetChapter(ArenaChapter chapter);

    private:
        Shader m_LitShader;
        Shader m_SilhouetteShader;
        Shader m_SpriteSilShader;
        HudRenderer m_Hud;
        SpriteRenderer m_SpriteRenderer;
        SoundEngine m_Sound;

        unsigned int m_SpriteQuadVAO = 0;
        unsigned int m_SpriteQuadVBO = 0;

        CharacterTextures m_ArjunaSprites;
        CharacterTextures m_KarnaSprites;

        Mesh m_CubeMesh;
        Mesh m_ArjunaBladeMesh;
        Mesh m_KarnaBladeMesh;

        Mesh m_HeadProfileMesh;
        Mesh m_Torso2DMesh;
        Mesh m_Dhoti2DMesh;
        Mesh m_UpperArm2DMesh;
        Mesh m_Forearm2DMesh;
        Mesh m_Thigh2DMesh;
        Mesh m_Calf2DMesh;
        Mesh m_Foot2DMesh;
        Mesh m_JointCircleMesh;
        ShadowAnatomyMeshes m_ShadowAnatomy{};

        Texture m_KurukshetraBg;
        bool m_HasKurukshetraBg = false;

        Scene m_Scene;
        Fighter m_Arjuna;
        Fighter m_Opponent;

        ArenaChapter m_CurrentChapter = ArenaChapter::Chapter1_Kurukshetra_Karna;
        std::vector<SparkParticle> m_Particles;
        std::vector<BloodDrop> m_BloodDrops;

        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;
        float m_AspectRatio = 1280.0f / 720.0f;

        float m_CamX = 0.0f;
        float m_CamY = -0.02f;
        float m_CamZ = 6.00f;

        float m_LastFrameTime = 0.0f;
        float m_SimAccumulator = 0.0f;
        float m_SimTimeSeconds = 0.0f;
        bool m_IsPaused = false;
        bool m_PrevPauseKey = false;

        bool m_PrevMuteKey = false;
        bool m_PrevMusDown = false;
        bool m_PrevMusUp = false;
        bool m_PrevSfxDown = false;
        bool m_PrevSfxUp = false;
        float m_AudioToastTimer = 0.0f;
        std::string m_AudioToastText;

        float m_RoundTimer = 99.0f;
        float m_AIDecisionTimer = 0.0f;
        int m_AIMode = 0;
        bool m_AIQueuedCounter = false;

        int m_ArjunaWins = 0;
        int m_KarnaWins = 0;
        int m_CurrentRound = 1;
        float m_RoundIntroTimer = 0.0f;
        float m_RoundEndTimer = 0.0f;
        bool m_RoundOver = false;
        bool m_MatchOver = false;
        std::string m_BannerText;

        SuryaCinematicPhase m_SuryaPhase = SuryaCinematicPhase::None;
        float m_SuryaPhaseTimer = 0.0f;

        PashupataPhase m_PashupataPhase = PashupataPhase::None;
        float m_PashupataTimer = 0.0f;
        int m_PashupataStrikesDone = 0;
        float m_LightningFlashTimer = 0.0f;
        float m_NextBoltTimer = 0.0f;
        int m_BoltSeed = 1;

        FinisherPhase m_FinisherPhase = FinisherPhase::None;
        float m_FinisherTimer = 0.0f;
        bool m_ArjunaWonMatch = true;
        bool m_FinisherPiercePlayed = false;
        float m_CrimsonFlashTimer = 0.0f;

        float m_ArjunaDisplayHealth = 110.0f;
        float m_KarnaDisplayHealth = 100.0f;

        int m_ArjunaCombo = 0;
        float m_ArjunaComboTimer = 0.0f;
        int m_KarnaCombo = 0;
        float m_KarnaComboTimer = 0.0f;

        float m_HitStopTimer = 0.0f;
        float m_SlowMoTimer = 0.0f;
        float m_CameraShake = 0.0f;
        bool m_Initialized = false;

        bool m_PrevJ = false, m_PrevK = false, m_PrevI = false, m_PrevU = false, m_PrevQ = false;
        bool m_PrevE = false, m_PrevSpace = false, m_PrevUp = false;
        bool m_PendingJ = false, m_PendingK = false, m_PendingI = false, m_PendingU = false, m_PendingQ = false;
        bool m_PendingE = false, m_PendingSpace = false, m_PendingUp = false;

        void InitSpriteQuad();
        void LoadCharacterSprites(CharacterTextures& outTex, const std::string& folder);
        void PollInputs(float deltaTime);
        void ResetMatch();
        void StartRound();
        void StartMatchFinisher(bool arjunaWon);
        void UpdateDynamicCamera(float deltaTime);
        void UpdateKarnaAI(float deltaTime);
        void ResolveStrike(Fighter& attacker, Fighter& defender, const glm::vec3& sparkColor, bool isPlayerAttack);
        void SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count, float speedScale = 1.0f);
        void SpawnBloodDrops(const glm::vec3& origin, float hitDir, int count);
        void SpawnDustPuff(const glm::vec3& origin, int count = 10);
        void DrawChapterBackdrop();
        void DrawChariotWall(float worldX, int facingDir, float timeSeconds);
        void DrawSuryaLightBeam(const glm::mat4& viewProj);
        void DrawPashupataLightning(const glm::mat4& viewProj);
        void DrawJaggedGround(const glm::mat4& viewProj);
        void DrawFallbackKurukshetraBackdrop(float w, float h, float tSec);
        void DrawDuelHUD();
    };
}