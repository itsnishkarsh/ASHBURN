#pragma once

#include "Gameplay/Fighter.h"
#include "Renderer/Camera.h"
#include "Renderer/HudRenderer.h"
#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/Texture.h"
#include "Scene/Scene.h"

namespace Ashburn
{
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

    private:
        Shader m_LitShader;
        Shader m_LightOrbShader;
        HudRenderer m_Hud;

        Mesh m_CubeMesh;
        Mesh m_GroundMesh;
        Mesh m_LightOrbMesh;

        Texture m_WhiteTexture;
        Texture m_FloorTexture;

        Scene m_Scene;
        Fighter m_Witness;
        Fighter m_Vaelis;

        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;
        float m_AspectRatio = 1280.0f / 720.0f;

        float m_LastFrameTime = 0.0f;
        float m_AITimer = 0.0f;
        float m_HitStopTimer = 0.0f;
        bool m_RoundOver = false;
        bool m_Initialized = false;

        void ResetDuel();
        void BuildGothicArena();
        void DrawDuelHUD();
    };
}