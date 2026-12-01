#include "Renderer/SpriteRenderer.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>

namespace Ashburn
{
    SpriteRenderer::~SpriteRenderer()
    {
        Shutdown();
    }

    bool SpriteRenderer::Initialize()
    {
        if (!m_Shader.LoadFromFiles("Assets/Shaders/sprite.vert", "Assets/Shaders/sprite.frag"))
        {
            return false;
        }

        // Unit quad (x, y, u, v) with top-left origin
        float vertices[] = {
            0.0f, 1.0f,  0.0f, 0.0f,
            1.0f, 0.0f,  1.0f, 1.0f,
            0.0f, 0.0f,  0.0f, 1.0f,

            0.0f, 1.0f,  0.0f, 0.0f,
            1.0f, 1.0f,  1.0f, 0.0f,
            1.0f, 0.0f,  1.0f, 1.0f
        };

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);

        glBindVertexArray(m_VAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        m_Initialized = true;
        return true;
    }

    void SpriteRenderer::Begin(int screenWidth, int screenHeight)
    {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        m_Projection = glm::ortho(0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight), 0.0f, -1.0f, 1.0f);
        m_Shader.Bind();
        m_Shader.SetMat4("uProjection", m_Projection);
        m_Shader.SetInt("uTexture", 0);
    }

    void SpriteRenderer::DrawTexture(const Texture& texture, float x, float y, float width, float height, const glm::vec4& tint)
    {
        texture.Bind(0);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
        model = glm::scale(model, glm::vec3(width, height, 1.0f));

        m_Shader.SetMat4("uModel", model);
        glUniform4f(glGetUniformLocation(m_Shader.GetProgramID(), "uColor"), tint.r, tint.g, tint.b, tint.a);
        m_Shader.SetInt("uCircleMask", 0);

        glBindVertexArray(m_VAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void SpriteRenderer::DrawCircularPortrait(const Texture& texture, float x, float y, float diameter, const glm::vec4& borderColor)
    {
        texture.Bind(0);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
        model = glm::scale(model, glm::vec3(diameter, diameter, 1.0f));

        m_Shader.SetMat4("uModel", model);
        glUniform4f(glGetUniformLocation(m_Shader.GetProgramID(), "uColor"), 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform4f(glGetUniformLocation(m_Shader.GetProgramID(), "uBorderColor"), borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        m_Shader.SetInt("uCircleMask", 1);

        glBindVertexArray(m_VAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void SpriteRenderer::End()
    {
        m_Shader.Unbind();
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void SpriteRenderer::Shutdown()
    {
        if (!m_Initialized) return;
        if (m_VBO != 0) glDeleteBuffers(1, &m_VBO);
        if (m_VAO != 0) glDeleteVertexArrays(1, &m_VAO);
        m_Shader.Destroy();
        m_VBO = 0;
        m_VAO = 0;
        m_Initialized = false;
    }
}