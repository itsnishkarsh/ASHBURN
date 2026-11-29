#pragma once

#include "Renderer/Camera.h"
#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/Texture.h"
#include "Renderer/Transform.h"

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
        void Draw(const Camera& camera);
        void EndFrame();
        void Shutdown();

    private:
        Shader m_LitShader;
        Shader m_LightOrbShader;

        Mesh m_TeapotMesh;
        Mesh m_CubeMesh;
        Mesh m_GroundMesh;
        Mesh m_LightOrbMesh;

        Texture m_CrateTexture;
        Texture m_FloorTexture;

        Transform m_TeapotTransform;

        bool m_Initialized = false;
        float m_AspectRatio = 1280.0f / 720.0f;
    };
}