#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace Ashburn
{
    class HudRenderer
    {
    public:
        HudRenderer() = default;
        ~HudRenderer();

        bool Initialize();
        void Shutdown();

        void Begin(int screenWidth, int screenHeight);
        void End();

        void DrawRect(float x, float y, float w, float h, const glm::vec4& color);
        void DrawSlantedBar(float x, float y, float w, float h, float leftSlant, float rightSlant, const glm::vec4& color);
        void DrawQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3, const glm::vec4& color);
        void DrawTriangle(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec4& color);
        void DrawText(const std::string& text, float x, float y, float size, const glm::vec4& color, bool centered = false);

    private:
        struct ColorVertex
        {
            float x, y;
            float r, g, b, a;
        };

        struct FontVertex
        {
            float x, y;
            float u, v;
            float r, g, b, a;
        };

        void FlushShapes();
        void FlushText();
        bool LoadFont(const std::string& path);

        unsigned int m_ShapeShader = 0;
        unsigned int m_ShapeVAO = 0;
        unsigned int m_ShapeVBO = 0;

        unsigned int m_FontShader = 0;
        unsigned int m_FontVAO = 0;
        unsigned int m_FontVBO = 0;
        unsigned int m_FontTexture = 0;

        int m_ScreenWidth = 1280;
        int m_ScreenHeight = 720;
        bool m_Initialized = false;
        bool m_FontLoaded = false;

        std::vector<ColorVertex> m_ShapeVerts;
        std::vector<FontVertex> m_FontVerts;

        // Baked glyph metrics for ASCII 32..126
        struct BakedChar
        {
            unsigned short x0, y0, x1, y1;
            float xoff, yoff, xadvance;
        };
        BakedChar m_Glyphs[96]{};
        static constexpr int kAtlasSize = 512;
        static constexpr float kBakePixelHeight = 56.0f;
    };
}