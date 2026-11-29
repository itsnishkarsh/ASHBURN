#pragma once

#include "Gameplay/Fighter.h"
#include "Renderer/Camera.h"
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

        Scene& GetScene() { return m_Scene; }
        Fighter& GetPlayer() { return m_Player; }
        Fighter& GetOpponent() { return m_Opponent; }

    private:
        Shader m_LitShader;
        Shader m_LightOrbShader;

        Mesh m_CubeMesh;
        Mesh m_GroundMesh;
        Mesh m_TeapotMesh;
        Mesh m_LightOrbMesh;

        Texture m_WhiteTexture;
        Texture m_CrateTexture;
        Texture m_FloorTexture;

        Scene m_Scene;
        Fighter m_Player;
        Fighter m_Opponent;

        float m_LastFrameTime = 0.0f;
        float m_AITimer = 0.0f;
        bool m_Initialized = false;
        float m_AspectRatio = 1280.0f / 720.0f;
    };
}