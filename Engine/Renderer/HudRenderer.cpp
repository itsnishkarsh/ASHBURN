#include "Renderer/HudRenderer.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>

namespace Ashburn
{
    HudRenderer::~HudRenderer()
    {
        Shutdown();
    }

    bool HudRenderer::Initialize()
    {
        if (!m_HudShader.LoadFromFiles("Assets/Shaders/hud.vert", "Assets/Shaders/hud.frag"))
        {
            return false;
        }

        float quadVertices[] = {
            0.0f, 0.0f,
            1.0f, 0.0f,
            1.0f, 1.0f,
            0.0f, 0.0f,
            1.0f, 1.0f,
            0.0f, 1.0f
        };

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);

        glBindVertexArray(m_VAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
        return true;
    }

    void HudRenderer::Begin(int screenWidth, int screenHeight)
    {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        m_Projection = glm::ortho(0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight), 0.0f, -1.0f, 1.0f);

        m_HudShader.Bind();
        m_HudShader.SetMat4("uProjection", m_Projection);
        glBindVertexArray(m_VAO);
    }

    void HudRenderer::DrawRect(float x, float y, float width, float height, const glm::vec4& color)
    {
        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
        model = glm::scale(model, glm::vec3(width, height, 1.0f));

        m_HudShader.SetMat4("uModel", model);
        glUniform4f(glGetUniformLocation(m_HudShader.GetProgramID(), "uColor"), color.r, color.g, color.b, color.a);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    void HudRenderer::End()
    {
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void HudRenderer::Shutdown()
    {
        if (m_VBO != 0)
        {
            glDeleteBuffers(1, &m_VBO);
            m_VBO = 0;
        }
        if (m_VAO != 0)
        {
            glDeleteVertexArrays(1, &m_VAO);
            m_VAO = 0;
        }
        m_HudShader.Destroy();
    }
}