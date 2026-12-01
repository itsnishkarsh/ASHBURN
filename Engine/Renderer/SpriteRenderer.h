#pragma once

#include "Renderer/Shader.h"
#include "Renderer/Texture.h"

#include <glm/glm.hpp>

namespace Ashburn
{
    class SpriteRenderer
    {
    public:
        SpriteRenderer() = default;
        ~SpriteRenderer();

        bool Initialize();
        void Begin(int screenWidth, int screenHeight);
        void DrawTexture(const Texture& texture, float x, float y, float width, float height, const glm::vec4& tint = glm::vec4(1.0f));
        void DrawCircularPortrait(const Texture& texture, float x, float y, float diameter, const glm::vec4& borderColor);
        void End();
        void Shutdown();

    private:
        Shader m_Shader;
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        glm::mat4 m_Projection{ 1.0f };
        bool m_Initialized = false;
    };
}