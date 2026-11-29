#include "Renderer/Mesh.h"

#include <glad/gl.h>
#include <cstddef>

namespace Ashburn
{
    Mesh::~Mesh()
    {
        Destroy();
    }

    Mesh::Mesh(Mesh&& other) noexcept
        : m_VAO(other.m_VAO)
        , m_VBO(other.m_VBO)
        , m_EBO(other.m_EBO)
        , m_IndexCount(other.m_IndexCount)
    {
        other.m_VAO = 0;
        other.m_VBO = 0;
        other.m_EBO = 0;
        other.m_IndexCount = 0;
    }

    Mesh& Mesh::operator=(Mesh&& other) noexcept
    {
        if (this != &other)
        {
            Destroy();
            m_VAO = other.m_VAO;
            m_VBO = other.m_VBO;
            m_EBO = other.m_EBO;
            m_IndexCount = other.m_IndexCount;

            other.m_VAO = 0;
            other.m_VBO = 0;
            other.m_EBO = 0;
            other.m_IndexCount = 0;
        }
        return *this;
    }

    void Mesh::Create(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
    {
        Destroy();

        m_IndexCount = static_cast<unsigned int>(indices.size());

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);
        glGenBuffers(1, &m_EBO);

        glBindVertexArray(m_VAO);

        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        // Position (location = 0)
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Position)));
        glEnableVertexAttribArray(0);

        // Color (location = 1)
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Color)));
        glEnableVertexAttribArray(1);

        // Normal (location = 2)
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Normal)));
        glEnableVertexAttribArray(2);

        // TexCoord (location = 3)
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, TexCoord)));
        glEnableVertexAttribArray(3);

        glBindVertexArray(0);
    }

    void Mesh::Draw() const
    {
        if (m_VAO == 0 || m_IndexCount == 0)
        {
            return;
        }

        glBindVertexArray(m_VAO);
        glDrawElements(GL_TRIANGLES, m_IndexCount, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    void Mesh::Destroy()
    {
        if (m_EBO != 0)
        {
            glDeleteBuffers(1, &m_EBO);
            m_EBO = 0;
        }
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
        m_IndexCount = 0;
    }

    Mesh Mesh::CreateCube(const glm::vec3& color)
    {
        std::vector<Vertex> vertices = {
            // Front (+Z)
            {{-0.5f, -0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f}},
            {{ 0.5f, -0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f}},
            {{ 0.5f,  0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f}},
            {{-0.5f,  0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f}},

            // Back (-Z)
            {{ 0.5f, -0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f}},
            {{-0.5f, -0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f}},
            {{-0.5f,  0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f}},
            {{ 0.5f,  0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f}},

            // Left (-X)
            {{-0.5f, -0.5f, -0.5f}, color, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}},
            {{-0.5f, -0.5f,  0.5f}, color, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}},
            {{-0.5f,  0.5f,  0.5f}, color, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}},
            {{-0.5f,  0.5f, -0.5f}, color, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}},

            // Right (+X)
            {{ 0.5f, -0.5f,  0.5f}, color, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}},
            {{ 0.5f, -0.5f, -0.5f}, color, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}},
            {{ 0.5f,  0.5f, -0.5f}, color, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}},
            {{ 0.5f,  0.5f,  0.5f}, color, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}},

            // Top (+Y)
            {{-0.5f,  0.5f,  0.5f}, color, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}},
            {{ 0.5f,  0.5f,  0.5f}, color, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f}},
            {{ 0.5f,  0.5f, -0.5f}, color, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f}},
            {{-0.5f,  0.5f, -0.5f}, color, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f}},

            // Bottom (-Y)
            {{-0.5f, -0.5f, -0.5f}, color, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f}},
            {{ 0.5f, -0.5f, -0.5f}, color, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f}},
            {{ 0.5f, -0.5f,  0.5f}, color, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f}},
            {{-0.5f, -0.5f,  0.5f}, color, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f}}
        };

        std::vector<unsigned int> indices = {
             0,  1,  2,   2,  3,  0,
             4,  5,  6,   6,  7,  4,
             8,  9, 10,  10, 11,  8,
            12, 13, 14,  14, 15, 12,
            16, 17, 18,  18, 19, 16,
            20, 21, 22,  22, 23, 20
        };

        Mesh mesh;
        mesh.Create(vertices, indices);
        return mesh;
    }

    Mesh Mesh::CreatePlane(float size, const glm::vec3& color)
    {
        float half = size * 0.5f;
        float uvTile = 6.0f;
        std::vector<Vertex> vertices = {
            {{-half, 0.0f,  half}, color, {0.0f, 1.0f, 0.0f}, {0.0f,   0.0f}},
            {{ half, 0.0f,  half}, color, {0.0f, 1.0f, 0.0f}, {uvTile, 0.0f}},
            {{ half, 0.0f, -half}, color, {0.0f, 1.0f, 0.0f}, {uvTile, uvTile}},
            {{-half, 0.0f, -half}, color, {0.0f, 1.0f, 0.0f}, {0.0f,   uvTile}}
        };

        std::vector<unsigned int> indices = {
            0, 1, 2,
            2, 3, 0
        };

        Mesh mesh;
        mesh.Create(vertices, indices);
        return mesh;
    }
}