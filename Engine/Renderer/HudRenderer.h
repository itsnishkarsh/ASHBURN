#pragma once

#include "Renderer/Shader.h"
#include <glm/glm.hpp>

namespace Ashburn
{
    class HudRenderer
    {
    public:
        HudRenderer() = default;
        ~HudRenderer();

        bool Initialize();
        void Begin(int screenWidth, int screenHeight);
        void DrawRect(float x, float y, float width, float height, const glm::vec4& color);
        void End();
        void Shutdown();

    private:
        Shader m_HudShader;
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        glm::mat4 m_Projection{ 1.0f };
    };
}