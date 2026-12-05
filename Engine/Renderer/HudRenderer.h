#pragma once

#include <glm/glm.hpp>
#include <string>

namespace Ashburn
{
    class HudRenderer
    {
    public:
        HudRenderer() = default;
        ~HudRenderer();

        bool Initialize();
        void Begin(int screenWidth, int screenHeight);
        void DrawQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3, const glm::vec4& color);
        void DrawTriangle(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec4& color);
        void DrawRect(float x, float y, float width, float height, const glm::vec4& color);
        void DrawCircle(float cx, float cy, float radius, const glm::vec4& color, int segments = 32);
        void DrawSlantedBar(float x, float y, float width, float height, float slantLeft, float slantRight, const glm::vec4& color);
        void DrawText(const std::string& text, float x, float y, float height, const glm::vec4& color, bool centered = false);
        void End();
        void Shutdown();

    private:
        unsigned int m_Program = 0;
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;

        void DrawGlyph(char c, float x, float y, float w, float h, float t, const glm::vec4& color);
    };
}