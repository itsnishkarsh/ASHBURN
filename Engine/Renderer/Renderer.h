#pragma once

#include "Gameplay/Fighter.h"
#include "Renderer/Camera.h"
#include "Renderer/HudRenderer.h"
#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/SkinnedMesh.h"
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

    struct FighterAnimTracker
    {
        std::string CurrentClip = "idle";
        std::string PrevClip = "idle";
        float CurrentTime = 0.0f;
        float PrevTime = 0.0f;
        bool CurrentLoop = true;
        bool PrevLoop = true;
        float BlendTimer = 1.0f;
        float BlendDuration = 0.12f;
        std::vector<glm::mat4> BoneMatrices;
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
        Shader m_SkinnedShader;
        HudRenderer m_Hud;
        SpriteRenderer m_SpriteRenderer;
        SkinnedMesh m_ArjunaSkinned;

        FighterAnimTracker m_ArjunaAnim;
        FighterAnimTracker m_KarnaAnim;

        Mesh m_CubeMesh;
        Mesh m_ArjunaBladeMesh;
        Mesh m_KarnaBladeMesh;

        // Fallback 2D Anatomical Meshes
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
        Texture m_ArjunaPortrait;
        Texture m_KarnaPortrait;
        bool m_HasKurukshetraBg = false;
        bool m_HasArjunaPortrait = false;
        bool m_HasKarnaPortrait = false;

        Scene m_Scene;
        Fighter m_Arjuna;
        Fighter m_Opponent;

        ArenaChapter m_CurrentChapter = ArenaChapter::Chapter1_Kurukshetra_Karna;
        std::vector<SparkParticle> m_Particles;

        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;
        float m_AspectRatio = 1280.0f / 720.0f;

        float m_LastFrameTime = 0.0f;
        float m_AIDecisionTimer = 0.0f;
        int m_AIMode = 0; // 0 = Hold/Read, 1 = Approach, 2 = Retreat/Space, 3 = Guard
        float m_HitStopTimer = 0.0f;
        float m_CameraShake = 0.0f;
        bool m_RoundOver = false;
        bool m_Initialized = false;

        void ResetDuel();
        void UpdateFighterAnimation(const Fighter& fighter, FighterAnimTracker& tracker, float deltaTime);
        void UpdateKarnaAI(float deltaTime);
        void SpawnHitSparks(const glm::vec3& origin, const glm::vec3& color, int count);
        void DrawChapterBackdrop();
        void DrawFallbackKurukshetraBackdrop(float w, float h, float tSec);
        void DrawDuelHUD();
    };
}