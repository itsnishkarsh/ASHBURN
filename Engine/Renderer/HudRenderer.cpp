#include "Renderer/HudRenderer.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cstdint>
#include <cctype>
#include <iostream>

namespace Ashburn
{
    namespace
    {
        const char* kHudVertSrc = R"(
            #version 330 core
            layout (location = 0) in vec2 aPos;
            uniform mat4 uProj;
            void main()
            {
                gl_Position = uProj * vec4(aPos, 0.0, 1.0);
            }
        )";

        const char* kHudFragSrc = R"(
            #version 330 core
            out vec4 FragColor;
            uniform vec4 uColor;
            void main()
            {
                FragColor = uColor;
            }
        )";

        unsigned int CompileShader(unsigned int type, const char* src)
        {
            unsigned int s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            return s;
        }
    }

    HudRenderer::~HudRenderer()
    {
        Shutdown();
    }

    bool HudRenderer::Initialize()
    {
        unsigned int vs = CompileShader(GL_VERTEX_SHADER, kHudVertSrc);
        unsigned int fs = CompileShader(GL_FRAGMENT_SHADER, kHudFragSrc);

        m_Program = glCreateProgram();
        glAttachShader(m_Program, vs);
        glAttachShader(m_Program, fs);
        glLinkProgram(m_Program);

        glDeleteShader(vs);
        glDeleteShader(fs);

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);

        glBindVertexArray(m_VAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 12, nullptr, GL_DYNAMIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);

        glBindVertexArray(0);
        return true;
    }

    void HudRenderer::Begin(int screenWidth, int screenHeight)
    {
        m_ScreenWidth = screenWidth;
        m_ScreenHeight = screenHeight;

        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(m_Program);
        glm::mat4 proj = glm::ortho(0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight), 0.0f, -1.0f, 1.0f);
        glUniformMatrix4fv(glGetUniformLocation(m_Program, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));

        glBindVertexArray(m_VAO);
    }

    void HudRenderer::DrawQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3, const glm::vec4& color)
    {
        float verts[12] = {
            p0.x, p0.y,  p1.x, p1.y,  p2.x, p2.y,
            p0.x, p0.y,  p2.x, p2.y,  p3.x, p3.y
        };

        glUniform4fv(glGetUniformLocation(m_Program, "uColor"), 1, glm::value_ptr(color));
        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    void HudRenderer::DrawTriangle(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec4& color)
    {
        float verts[6] = { p0.x, p0.y, p1.x, p1.y, p2.x, p2.y };
        glUniform4fv(glGetUniformLocation(m_Program, "uColor"), 1, glm::value_ptr(color));
        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    void HudRenderer::DrawRect(float x, float y, float width, float height, const glm::vec4& color)
    {
        DrawQuad(
            glm::vec2(x, y),
            glm::vec2(x + width, y),
            glm::vec2(x + width, y + height),
            glm::vec2(x, y + height),
            color);
    }

    void HudRenderer::DrawSlantedBar(float x, float y, float width, float height, float slantLeft, float slantRight, const glm::vec4& color)
    {
        if (width <= 0.5f) return;
        DrawQuad(
            glm::vec2(x + slantLeft, y),
            glm::vec2(x + width + slantRight, y),
            glm::vec2(x + width, y + height),
            glm::vec2(x, y + height),
            color);
    }

    void HudRenderer::DrawGlyph(char c, float x, float y, float w, float h, float t, const glm::vec4& color)
    {
        char uc = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        float midY = y + h * 0.48f;

        auto seg = [&](float x0, float y0, float x1, float y1) {
            glm::vec2 a(x0, y0), b(x1, y1);
            glm::vec2 d = b - a;
            float len = glm::length(d);
            if (len < 0.001f) return;
            glm::vec2 n(-d.y / len, d.x / len);
            n *= (t * 0.5f);
            DrawQuad(a - n, b - n, b + n, a + n, color);
        };

        switch (uc)
        {
        case 'A':
            seg(x, y + h, x + w * 0.5f, y);
            seg(x + w * 0.5f, y, x + w, y + h);
            DrawRect(x + w * 0.2f, y + h * 0.62f, w * 0.6f, t, color);
            break;
        case 'R':
            DrawRect(x, y, t, h, color);
            DrawRect(x, y, w * 0.85f, t, color);
            DrawRect(x + w * 0.85f - t, y, t, h * 0.52f, color);
            DrawRect(x, midY, w * 0.85f, t, color);
            seg(x + w * 0.45f, midY + t * 0.5f, x + w, y + h);
            break;
        case 'J':
            DrawRect(x + w * 0.25f, y, w * 0.75f, t, color);
            DrawRect(x + w * 0.72f, y, t, h * 0.88f, color);
            DrawRect(x + w * 0.15f, y + h - t, w * 0.65f, t, color);
            DrawRect(x + w * 0.15f, y + h * 0.72f, t, h * 0.28f, color);
            break;
        case 'U':
            DrawRect(x, y, t, h * 0.90f, color);
            DrawRect(x + w - t, y, t, h * 0.90f, color);
            DrawRect(x, y + h - t, w, t, color);
            break;
        case 'N':
            DrawRect(x, y, t, h, color);
            DrawRect(x + w - t, y, t, h, color);
            seg(x + t * 0.5f, y, x + w - t * 0.5f, y + h);
            break;
        case 'K':
            DrawRect(x, y, t, h, color);
            seg(x + w, y, x + t * 0.8f, midY);
            seg(x + t * 0.8f, midY, x + w, y + h);
            break;
        case '0':
            DrawRect(x, y, w, t, color);
            DrawRect(x, y + h - t, w, t, color);
            DrawRect(x, y, t, h, color);
            DrawRect(x + w - t, y, t, h, color);
            break;
        case '1':
            DrawRect(x + w * 0.5f - t * 0.5f, y, t, h, color);
            DrawRect(x + w * 0.22f, y + h - t, w * 0.56f, t, color);
            break;
        case '2':
            DrawRect(x, y, w, t, color);
            DrawRect(x + w - t, y, t, h * 0.52f, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x, midY, t, h * 0.52f, color);
            DrawRect(x, y + h - t, w, t, color);
            break;
        case '3':
            DrawRect(x, y, w, t, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x, y + h - t, w, t, color);
            DrawRect(x + w - t, y, t, h, color);
            break;
        case '4':
            DrawRect(x, y, t, h * 0.55f, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x + w - t, y, t, h, color);
            break;
        case '5':
            DrawRect(x, y, w, t, color);
            DrawRect(x, y, t, h * 0.52f, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x + w - t, midY, t, h * 0.52f, color);
            DrawRect(x, y + h - t, w, t, color);
            break;
        case '6':
            DrawRect(x, y, w, t, color);
            DrawRect(x, y, t, h, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x + w - t, midY, t, h * 0.52f, color);
            DrawRect(x, y + h - t, w, t, color);
            break;
        case '7':
            DrawRect(x, y, w, t, color);
            DrawRect(x + w - t, y, t, h, color);
            break;
        case '8':
            DrawRect(x, y, w, t, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x, y + h - t, w, t, color);
            DrawRect(x, y, t, h, color);
            DrawRect(x + w - t, y, t, h, color);
            break;
        case '9':
            DrawRect(x, y, w, t, color);
            DrawRect(x, y, t, h * 0.52f, color);
            DrawRect(x, midY, w, t, color);
            DrawRect(x + w - t, y, t, h, color);
            DrawRect(x, y + h - t, w, t, color);
            break;
        default:
            break;
        }
    }

    void HudRenderer::DrawText(const std::string& text, float x, float y, float height, const glm::vec4& color, bool centered)
    {
        auto getGlyph = [](char c) -> const uint8_t* {
            static const uint8_t kSpace[7] = { 0,0,0,0,0,0,0 };
            static const uint8_t kExcl[7]  = { 0x04,0x04,0x04,0x04,0x04,0x00,0x04 };
            static const uint8_t kDash[7]  = { 0x00,0x00,0x00,0x1F,0x00,0x00,0x00 };
            static const uint8_t kDigits[10][7] = {
                { 0x0E,0x11,0x13,0x15,0x19,0x11,0x0E }, // 0
                { 0x04,0x0C,0x04,0x04,0x04,0x04,0x0E }, // 1
                { 0x0E,0x11,0x01,0x06,0x08,0x10,0x1F }, // 2
                { 0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E }, // 3
                { 0x02,0x06,0x0A,0x12,0x1F,0x02,0x02 }, // 4
                { 0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E }, // 5
                { 0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E }, // 6
                { 0x1F,0x01,0x02,0x04,0x08,0x08,0x08 }, // 7
                { 0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E }, // 8
                { 0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E }  // 9
            };
            static const uint8_t kAlpha[26][7] = {
                { 0x0E,0x11,0x11,0x1F,0x11,0x11,0x11 }, // A
                { 0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E }, // B
                { 0x0E,0x11,0x10,0x10,0x10,0x11,0x0E }, // C
                { 0x1E,0x11,0x11,0x11,0x11,0x11,0x1E }, // D
                { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F }, // E
                { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x10 }, // F
                { 0x0E,0x11,0x10,0x17,0x11,0x11,0x0F }, // G
                { 0x11,0x11,0x11,0x1F,0x11,0x11,0x11 }, // H
                { 0x0E,0x04,0x04,0x04,0x04,0x04,0x0E }, // I
                { 0x07,0x02,0x02,0x02,0x12,0x12,0x0C }, // J
                { 0x11,0x12,0x14,0x18,0x14,0x12,0x11 }, // K
                { 0x10,0x10,0x10,0x10,0x10,0x10,0x1F }, // L
                { 0x11,0x1B,0x15,0x15,0x11,0x11,0x11 }, // M
                { 0x11,0x19,0x15,0x13,0x11,0x11,0x11 }, // N
                { 0x0E,0x11,0x11,0x11,0x11,0x11,0x0E }, // O
                { 0x1E,0x11,0x11,0x1E,0x10,0x10,0x10 }, // P
                { 0x0E,0x11,0x11,0x11,0x15,0x12,0x0D }, // Q
                { 0x1E,0x11,0x11,0x1E,0x14,0x12,0x11 }, // R
                { 0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E }, // S
                { 0x1F,0x04,0x04,0x04,0x04,0x04,0x04 }, // T
                { 0x11,0x11,0x11,0x11,0x11,0x11,0x0E }, // U
                { 0x11,0x11,0x11,0x11,0x11,0x0A,0x04 }, // V
                { 0x11,0x11,0x11,0x15,0x15,0x1B,0x11 }, // W
                { 0x11,0x11,0x0A,0x04,0x0A,0x11,0x11 }, // X
                { 0x11,0x11,0x0A,0x04,0x04,0x04,0x04 }, // Y
                { 0x1F,0x01,0x02,0x04,0x08,0x10,0x1F }  // Z
            };

            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            if (c >= 'A' && c <= 'Z') return kAlpha[c - 'A'];
            if (c >= '0' && c <= '9') return kDigits[c - '0'];
            if (c == '!') return kExcl;
            if (c == '-') return kDash;
            return kSpace;
        };

        float cell = height / 7.0f;
        float charAdvance = cell * 6.4f;
        float totalW = text.empty() ? 0.0f : (static_cast<float>(text.size()) * charAdvance - cell * 1.4f);
        float cursorX = centered ? (x - totalW * 0.5f) : x;

        for (char c : text)
        {
            const uint8_t* rows = getGlyph(c);
            for (int r = 0; r < 7; ++r)
            {
                for (int col = 0; col < 5; ++col)
                {
                    if (rows[r] & (1 << (4 - col)))
                    {
                        DrawRect(cursorX + col * cell, y + r * cell, cell * 1.04f, cell * 1.04f, color);
                    }
                }
            }
            cursorX += charAdvance;
        }
    }

    void HudRenderer::End()
    {
        glBindVertexArray(0);
        glUseProgram(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void HudRenderer::Shutdown()
    {
        if (m_VBO != 0) glDeleteBuffers(1, &m_VBO);
        if (m_VAO != 0) glDeleteVertexArrays(1, &m_VAO);
        if (m_Program != 0) glDeleteProgram(m_Program);
        m_VBO = 0;
        m_VAO = 0;
        m_Program = 0;
    }
}