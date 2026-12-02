#include "Renderer/HudRenderer.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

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
        float glyphW = height * 0.62f;
        float spacing = height * 0.22f;
        float stroke = std::max(2.0f, height * 0.14f);
        float totalW = text.empty() ? 0.0f : (text.size() * glyphW + (text.size() - 1) * spacing);
        float cursorX = centered ? (x - totalW * 0.5f) : x;

        for (char c : text)
        {
            if (c != ' ')
            {
                // Subtle dark drop-shadow for crisp readability over golden sky
                DrawGlyph(c, cursorX + 1.5f, y + 1.5f, glyphW, height, stroke, glm::vec4(0.08f, 0.04f, 0.02f, 0.75f));
                DrawGlyph(c, cursorX, y, glyphW, height, stroke, color);
            }
            cursorX += glyphW + spacing;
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