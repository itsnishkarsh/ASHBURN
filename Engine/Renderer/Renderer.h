#pragma once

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

    struct SparkParticle
    {
        glm::vec3 Pos;
        glm::vec3 Vel;
        glm::vec3 Color;
        float Life;
        float MaxLife;
        float Size;
    };

    struct CharacterTextures
    {
        Texture Head, Torso, Coat, UpperArm, Forearm, Thigh, Calf, Foot, Weapon;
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

        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;
        float m_AspectRatio = 1280.0f / 720.0f;

        float m_CamX = 0.0f;
        float m_CamY = -0.02f;
        float m_CamZ = 6.00f;

        float m_LastFrameTime = 0.0f;
        float m_RoundTimer = 99.0f;
        float m_AIDecisionTimer = 0.0f;
        int m_AIMode = 0;
        bool m_AIQueuedCounter = false;
        float m_HitStopTimer = 0.0f;
        float m_SlowMoTimer = 0.0f;
        float m_CameraShake = 0.0f;
        bool m_RoundOver = false;
        bool m_Initialized = false;

        bool m_PrevJ = false;
        bool m_PrevK = false;
        bool m_PrevI = false;
        bool m_PrevU = false;
        bool m_PrevSpace = false;
        bool m_PrevUp = false;

        void InitSpriteQuad();
        void LoadCharacterSprites(CharacterTextures& outTex, const std::string& folder);
        void ResetDuel();
        void UpdateDynamicCamera(float deltaTime);
        void UpdateKarnaAI(float deltaTime);
        void ResolveStrike(Fighter& attacker, Fighter& defender, const glm::vec3& sparkColor, bool isPlayerAttack);
        void SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count, float speedScale = 1.0f);
        void SpawnDustPuff(const glm::vec3& origin, int count = 10);
        void DrawChapterBackdrop();
        void DrawChariotWall(float worldX, int facingDir, float timeSeconds);
        void DrawJaggedGround(const glm::mat4& viewProj);
        void DrawFallbackKurukshetraBackdrop(float w, float h, float tSec);
        void DrawDuelHUD();
    };
}