#include "Renderer/HudRenderer.h"

#include <glad/gl.h>
#include <fstream>
#include <iostream>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace Ashburn
{
    namespace
    {
        unsigned int CompileShader(unsigned int type, const char* src)
        {
            unsigned int s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            int ok = 0;
            glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char log[512];
                glGetShaderInfoLog(s, 512, nullptr, log);
                std::cerr << "[HudRenderer] Shader error: " << log << "\n";
            }
            return s;
        }

        unsigned int CreateProgram(const char* vertSrc, const char* fragSrc)
        {
            unsigned int vs = CompileShader(GL_VERTEX_SHADER, vertSrc);
            unsigned int fs = CompileShader(GL_FRAGMENT_SHADER, fragSrc);
            unsigned int prog = glCreateProgram();
            glAttachShader(prog, vs);
            glAttachShader(prog, fs);
            glLinkProgram(prog);
            glDeleteShader(vs);
            glDeleteShader(fs);
            return prog;
        }
    }

    HudRenderer::~HudRenderer() { Shutdown(); }

    bool HudRenderer::Initialize()
    {
#ifdef __EMSCRIPTEN__
        const char* shapeVert =
            "#version 300 es\n"
            "precision mediump float;\n"
            "layout(location = 0) in vec2 aPos;\n"
            "layout(location = 1) in vec4 aCol;\n"
            "uniform vec2 uScreen;\n"
            "out vec4 vCol;\n"
            "void main() {\n"
            "  vec2 ndc = (aPos / uScreen) * 2.0 - 1.0;\n"
            "  gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
            "  vCol = aCol;\n"
            "}\n";
        const char* shapeFrag =
            "#version 300 es\n"
            "precision mediump float;\n"
            "in vec4 vCol;\n"
            "out vec4 FragColor;\n"
            "void main() { FragColor = vCol; }\n";

        const char* fontVert =
            "#version 300 es\n"
            "precision mediump float;\n"
            "layout(location = 0) in vec2 aPos;\n"
            "layout(location = 1) in vec2 aUV;\n"
            "layout(location = 2) in vec4 aCol;\n"
            "uniform vec2 uScreen;\n"
            "out vec2 vUV;\n"
            "out vec4 vCol;\n"
            "void main() {\n"
            "  vec2 ndc = (aPos / uScreen) * 2.0 - 1.0;\n"
            "  gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
            "  vUV = aUV;\n"
            "  vCol = aCol;\n"
            "}\n";
        const char* fontFrag =
            "#version 300 es\n"
            "precision mediump float;\n"
            "in vec2 vUV;\n"
            "in vec4 vCol;\n"
            "uniform sampler2D uAtlas;\n"
            "out vec4 FragColor;\n"
            "void main() {\n"
            "  float a = texture(uAtlas, vUV).r;\n"
            "  FragColor = vec4(vCol.rgb, vCol.a * a);\n"
            "}\n";
#else
        const char* shapeVert =
            "#version 330 core\n"
            "layout(location = 0) in vec2 aPos;\n"
            "layout(location = 1) in vec4 aCol;\n"
            "uniform vec2 uScreen;\n"
            "out vec4 vCol;\n"
            "void main() {\n"
            "  vec2 ndc = (aPos / uScreen) * 2.0 - 1.0;\n"
            "  gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
            "  vCol = aCol;\n"
            "}\n";
        const char* shapeFrag =
            "#version 330 core\n"
            "in vec4 vCol;\n"
            "out vec4 FragColor;\n"
            "void main() { FragColor = vCol; }\n";

        const char* fontVert =
            "#version 330 core\n"
            "layout(location = 0) in vec2 aPos;\n"
            "layout(location = 1) in vec2 aUV;\n"
            "layout(location = 2) in vec4 aCol;\n"
            "uniform vec2 uScreen;\n"
            "out vec2 vUV;\n"
            "out vec4 vCol;\n"
            "void main() {\n"
            "  vec2 ndc = (aPos / uScreen) * 2.0 - 1.0;\n"
            "  gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
            "  vUV = aUV;\n"
            "  vCol = aCol;\n"
            "}\n";
        const char* fontFrag =
            "#version 330 core\n"
            "in vec2 vUV;\n"
            "in vec4 vCol;\n"
            "uniform sampler2D uAtlas;\n"
            "out vec4 FragColor;\n"
            "void main() {\n"
            "  float a = texture(uAtlas, vUV).r;\n"
            "  FragColor = vec4(vCol.rgb, vCol.a * a);\n"
            "}\n";
#endif

        m_ShapeShader = CreateProgram(shapeVert, shapeFrag);
        m_FontShader  = CreateProgram(fontVert, fontFrag);

        glGenVertexArrays(1, &m_ShapeVAO);
        glGenBuffers(1, &m_ShapeVBO);
        glBindVertexArray(m_ShapeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<void*>(2 * sizeof(float)));

        glGenVertexArrays(1, &m_FontVAO);
        glGenBuffers(1, &m_FontVBO);
        glBindVertexArray(m_FontVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_FontVBO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(FontVertex), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(FontVertex), reinterpret_cast<void*>(2 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(FontVertex), reinterpret_cast<void*>(4 * sizeof(float)));
        glBindVertexArray(0);

        m_FontLoaded = LoadFont("Assets/Fonts/cinzel.ttf");
        if (!m_FontLoaded)
            std::cerr << "[HudRenderer] Warning: Could not load Assets/Fonts/cinzel.ttf\n";

        m_Initialized = true;
        return true;
    }

    bool HudRenderer::LoadFont(const std::string& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;

        std::streamsize sz = file.tellg();
        if (sz <= 0) return false;
        file.seekg(0, std::ios::beg);

        std::vector<unsigned char> ttfBuffer(static_cast<size_t>(sz));
        if (!file.read(reinterpret_cast<char*>(ttfBuffer.data()), sz)) return false;

        std::vector<unsigned char> bitmap(kAtlasSize * kAtlasSize, 0);
        stbtt_bakedchar baked[96];
        int res = stbtt_BakeFontBitmap(ttfBuffer.data(), 0, kBakePixelHeight, bitmap.data(), kAtlasSize, kAtlasSize, 32, 96, baked);
        if (res <= 0) return false;

        for (int i = 0; i < 96; ++i)
        {
            m_Glyphs[i].x0 = baked[i].x0; m_Glyphs[i].y0 = baked[i].y0;
            m_Glyphs[i].x1 = baked[i].x1; m_Glyphs[i].y1 = baked[i].y1;
            m_Glyphs[i].xoff = baked[i].xoff;
            m_Glyphs[i].yoff = baked[i].yoff;
            m_Glyphs[i].xadvance = baked[i].xadvance;
        }

        glGenTextures(1, &m_FontTexture);
        glBindTexture(GL_TEXTURE_2D, m_FontTexture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kAtlasSize, kAtlasSize, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        return true;
    }

    void HudRenderer::Shutdown()
    {
        if (!m_Initialized) return;
        if (m_ShapeVBO) glDeleteBuffers(1, &m_ShapeVBO);
        if (m_ShapeVAO) glDeleteVertexArrays(1, &m_ShapeVAO);
        if (m_ShapeShader) glDeleteProgram(m_ShapeShader);
        if (m_FontVBO) glDeleteBuffers(1, &m_FontVBO);
        if (m_FontVAO) glDeleteVertexArrays(1, &m_FontVAO);
        if (m_FontShader) glDeleteProgram(m_FontShader);
        if (m_FontTexture) glDeleteTextures(1, &m_FontTexture);
        m_ShapeVBO = m_ShapeVAO = m_ShapeShader = 0;
        m_FontVBO = m_FontVAO = m_FontShader = m_FontTexture = 0;
        m_Initialized = false;
    }

    void HudRenderer::Begin(int screenWidth, int screenHeight)
    {
        m_ScreenWidth = screenWidth;
        m_ScreenHeight = screenHeight;
        m_ShapeVerts.clear();
        m_FontVerts.clear();
    }

    void HudRenderer::DrawTriangle(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec4& c)
    {
        m_ShapeVerts.push_back({ p0.x, p0.y, c.r, c.g, c.b, c.a });
        m_ShapeVerts.push_back({ p1.x, p1.y, c.r, c.g, c.b, c.a });
        m_ShapeVerts.push_back({ p2.x, p2.y, c.r, c.g, c.b, c.a });
    }

    void HudRenderer::DrawQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3, const glm::vec4& c)
    {
        DrawTriangle(p0, p1, p2, c);
        DrawTriangle(p0, p2, p3, c);
    }

    void HudRenderer::DrawRect(float x, float y, float w, float h, const glm::vec4& c)
    {
        DrawQuad({ x, y }, { x + w, y }, { x + w, y + h }, { x, y + h }, c);
    }

    void HudRenderer::DrawSlantedBar(float x, float y, float w, float h, float leftSlant, float rightSlant, const glm::vec4& c)
    {
        DrawQuad({ x + leftSlant, y }, { x + w + rightSlant, y }, { x + w, y + h }, { x, y + h }, c);
    }

    void HudRenderer::DrawText(const std::string& text, float x, float y, float size, const glm::vec4& color, bool centered)
    {
        if (!m_FontLoaded || text.empty()) return;

        float scale = (size * 1.18f) / kBakePixelHeight;
        float totalW = 0.0f;
        for (char ch : text)
        {
            if (ch < 32 || ch >= 128) continue;
            totalW += m_Glyphs[ch - 32].xadvance * scale;
        }

        float startX = centered ? (x - totalW * 0.5f) : x;
        float baselineY = y + size * 0.88f;

        auto emitPass = [&](float offX, float offY, const glm::vec4& c) {
            float penX = startX + offX;
            float penY = baselineY + offY;
            const float invAtlas = 1.0f / static_cast<float>(kAtlasSize);

            for (char ch : text)
            {
                if (ch < 32 || ch >= 128) continue;
                const BakedChar& g = m_Glyphs[ch - 32];

                float x0 = penX + g.xoff * scale;
                float y0 = penY + g.yoff * scale;
                float x1 = x0 + (g.x1 - g.x0) * scale;
                float y1 = y0 + (g.y1 - g.y0) * scale;

                float u0 = g.x0 * invAtlas, v0 = g.y0 * invAtlas;
                float u1 = g.x1 * invAtlas, v1 = g.y1 * invAtlas;

                m_FontVerts.push_back({ x0, y0, u0, v0, c.r, c.g, c.b, c.a });
                m_FontVerts.push_back({ x1, y0, u1, v0, c.r, c.g, c.b, c.a });
                m_FontVerts.push_back({ x1, y1, u1, v1, c.r, c.g, c.b, c.a });

                m_FontVerts.push_back({ x0, y0, u0, v0, c.r, c.g, c.b, c.a });
                m_FontVerts.push_back({ x1, y1, u1, v1, c.r, c.g, c.b, c.a });
                m_FontVerts.push_back({ x0, y1, u0, v1, c.r, c.g, c.b, c.a });

                penX += g.xadvance * scale;
            }
        };

        // Cinematic dark drop shadow + crisp foreground text
        float shadowOff = std::max(1.5f, size * 0.06f);
        emitPass(shadowOff, shadowOff, glm::vec4(0.02f, 0.01f, 0.01f, color.a * 0.82f));
        emitPass(0.0f, 0.0f, color);
    }

    void HudRenderer::FlushShapes()
    {
        if (m_ShapeVerts.empty()) return;
        glUseProgram(m_ShapeShader);
        glUniform2f(glGetUniformLocation(m_ShapeShader, "uScreen"), static_cast<float>(m_ScreenWidth), static_cast<float>(m_ScreenHeight));
        glBindVertexArray(m_ShapeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_ShapeVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_ShapeVerts.size() * sizeof(ColorVertex)), m_ShapeVerts.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_ShapeVerts.size()));
    }

    void HudRenderer::FlushText()
    {
        if (m_FontVerts.empty() || !m_FontLoaded) return;
        glUseProgram(m_FontShader);
        glUniform2f(glGetUniformLocation(m_FontShader, "uScreen"), static_cast<float>(m_ScreenWidth), static_cast<float>(m_ScreenHeight));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_FontTexture);
        glUniform1i(glGetUniformLocation(m_FontShader, "uAtlas"), 0);
        glBindVertexArray(m_FontVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_FontVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_FontVerts.size() * sizeof(FontVertex)), m_FontVerts.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_FontVerts.size()));
    }

    void HudRenderer::End()
    {
        if (!m_Initialized) return;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        FlushShapes();
        FlushText();

        glBindVertexArray(0);
        glUseProgram(0);
        glEnable(GL_DEPTH_TEST);
    }
}