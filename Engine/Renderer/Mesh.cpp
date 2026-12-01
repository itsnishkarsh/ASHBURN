#include "Renderer/Mesh.h"

#include <glad/gl.h>
#include <cmath>

namespace Ashburn
{
    Mesh::~Mesh()
    {
        Destroy();
    }

    Mesh::Mesh(Mesh&& other) noexcept
        : m_VAO(other.m_VAO), m_VBO(other.m_VBO), m_EBO(other.m_EBO), m_IndexCount(other.m_IndexCount)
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

    void Mesh::Upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
    {
        Destroy();

        m_IndexCount = static_cast<unsigned int>(indices.size());

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);
        glGenBuffers(1, &m_EBO);

        glBindVertexArray(m_VAO);

        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)), indices.data(), GL_STATIC_DRAW);

        // Position
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Position)));

        // Color
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Color)));

        // Normal
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, Normal)));

        // TexCoord
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, TexCoord)));

        glBindVertexArray(0);
    }

    void Mesh::Draw() const
    {
        if (m_VAO == 0 || m_IndexCount == 0)
        {
            return;
        }

        glBindVertexArray(m_VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(m_IndexCount), GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    void Mesh::Destroy()
    {
        if (m_EBO != 0) glDeleteBuffers(1, &m_EBO);
        if (m_VBO != 0) glDeleteBuffers(1, &m_VBO);
        if (m_VAO != 0) glDeleteVertexArrays(1, &m_VAO);
        m_VAO = 0;
        m_VBO = 0;
        m_EBO = 0;
        m_IndexCount = 0;
    }

    Mesh Mesh::CreateCube(const glm::vec3& color)
    {
        std::vector<Vertex> vertices = {
            // Front
            { {-0.5f, -0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f} },
            { { 0.5f, -0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f} },
            { { 0.5f,  0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f} },
            { {-0.5f,  0.5f,  0.5f}, color, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f} },
            // Back
            { { 0.5f, -0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f} },
            { {-0.5f, -0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f} },
            { {-0.5f,  0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f} },
            { { 0.5f,  0.5f, -0.5f}, color, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f} },
            // Left
            { {-0.5f, -0.5f, -0.5f}, color, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f} },
            { {-0.5f, -0.5f,  0.5f}, color, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f} },
            { {-0.5f,  0.5f,  0.5f}, color, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f} },
            { {-0.5f,  0.5f, -0.5f}, color, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f} },
            // Right
            { { 0.5f, -0.5f,  0.5f}, color, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f} },
            { { 0.5f, -0.5f, -0.5f}, color, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f} },
            { { 0.5f,  0.5f, -0.5f}, color, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f} },
            { { 0.5f,  0.5f,  0.5f}, color, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f} },
            // Top
            { {-0.5f,  0.5f,  0.5f}, color, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f} },
            { { 0.5f,  0.5f,  0.5f}, color, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f} },
            { { 0.5f,  0.5f, -0.5f}, color, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f} },
            { {-0.5f,  0.5f, -0.5f}, color, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f} },
            // Bottom
            { {-0.5f, -0.5f, -0.5f}, color, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f} },
            { { 0.5f, -0.5f, -0.5f}, color, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f} },
            { { 0.5f, -0.5f,  0.5f}, color, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f} },
            { {-0.5f, -0.5f,  0.5f}, color, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f} }
        };

        std::vector<unsigned int> indices;
        for (unsigned int face = 0; face < 6; ++face)
        {
            unsigned int base = face * 4;
            indices.push_back(base + 0);
            indices.push_back(base + 1);
            indices.push_back(base + 2);
            indices.push_back(base + 0);
            indices.push_back(base + 2);
            indices.push_back(base + 3);
        }

        Mesh mesh;
        mesh.Upload(vertices, indices);
        return mesh;
    }

    Mesh Mesh::CreatePlane(float size, const glm::vec3& color)
    {
        float h = size * 0.5f;
        std::vector<Vertex> vertices = {
            { {-h, 0.0f,  h}, color, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f} },
            { { h, 0.0f,  h}, color, {0.0f, 1.0f, 0.0f}, {size, 0.0f} },
            { { h, 0.0f, -h}, color, {0.0f, 1.0f, 0.0f}, {size, size} },
            { {-h, 0.0f, -h}, color, {0.0f, 1.0f, 0.0f}, {0.0f, size} }
        };
        std::vector<unsigned int> indices = { 0, 1, 2, 0, 2, 3 };

        Mesh mesh;
        mesh.Upload(vertices, indices);
        return mesh;
    }

    Mesh Mesh::CreateTaperedLimb(float topRadius, float bottomRadius, int segments, const glm::vec3& color)
    {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        for (int i = 0; i <= segments; ++i)
        {
            float u = static_cast<float>(i) / static_cast<float>(segments);
            float angle = u * 6.2831853f;
            float c = std::cos(angle);
            float s = std::sin(angle);

            vertices.push_back({ { c * topRadius,     0.5f, s * topRadius },    color, { c, 0.0f, s }, { u, 1.0f } });
            vertices.push_back({ { c * bottomRadius, -0.5f, s * bottomRadius }, color, { c, 0.0f, s }, { u, 0.0f } });
        }

        for (unsigned int i = 0; i < static_cast<unsigned int>(segments); ++i)
        {
            unsigned int base = i * 2;
            indices.push_back(base);
            indices.push_back(base + 1);
            indices.push_back(base + 2);

            indices.push_back(base + 1);
            indices.push_back(base + 3);
            indices.push_back(base + 2);
        }

        Mesh mesh;
        mesh.Upload(vertices, indices);
        return mesh;
    }

    Mesh Mesh::CreateTorsoMesh(const glm::vec3& color)
    {
        return CreateTaperedLimb(0.55f, 0.38f, 16, color);
    }

    Mesh Mesh::CreateSword(float bladeLength, const glm::vec3& color)
    {
        return Create2DAnatomyPart({
            { -0.12f, -0.022f,  0.022f },
            {  0.00f, -0.018f,  0.018f },
            {  0.04f, -0.075f,  0.075f },
            {  0.08f, -0.028f,  0.032f },
            { bladeLength * 0.45f, -0.015f, 0.046f },
            { bladeLength * 0.82f,  0.025f, 0.078f },
            { bladeLength,          0.075f, 0.082f }
        }, color);
    }

    Mesh Mesh::Create2DAnatomyPart(const std::vector<glm::vec3>& slices, const glm::vec3& color)
    {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        if (slices.size() < 2)
        {
            return Mesh();
        }

        // Each slice is (y_pos, back_x, front_x)
        for (size_t i = 0; i < slices.size(); ++i)
        {
            float y = slices[i].x;
            float leftX = slices[i].y;
            float rightX = slices[i].z;
            float v = static_cast<float>(i) / static_cast<float>(slices.size() - 1);

            vertices.push_back({ { leftX,  y, 0.0f }, color, { 0.0f, 0.0f, 1.0f }, { 0.0f, v } });
            vertices.push_back({ { rightX, y, 0.0f }, color, { 0.0f, 0.0f, 1.0f }, { 1.0f, v } });
        }

        for (unsigned int i = 0; i < static_cast<unsigned int>(slices.size()) - 1; ++i)
        {
            unsigned int row = i * 2;
            indices.push_back(row);
            indices.push_back(row + 1);
            indices.push_back(row + 2);

            indices.push_back(row + 1);
            indices.push_back(row + 3);
            indices.push_back(row + 2);
        }

        Mesh mesh;
        mesh.Upload(vertices, indices);
        return mesh;
    }

    Mesh Mesh::Create2DCircle(float radius, int segments, const glm::vec3& color)
    {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        vertices.push_back({ { 0.0f, 0.0f, 0.0f }, color, { 0.0f, 0.0f, 1.0f }, { 0.5f, 0.5f } });

        for (int i = 0; i <= segments; ++i)
        {
            float angle = (static_cast<float>(i) / static_cast<float>(segments)) * 6.2831853f;
            float x = std::cos(angle) * radius;
            float y = std::sin(angle) * radius;
            vertices.push_back({ { x, y, 0.0f }, color, { 0.0f, 0.0f, 1.0f }, { 0.5f, 0.5f } });
        }

        for (unsigned int i = 1; i <= static_cast<unsigned int>(segments); ++i)
        {
            indices.push_back(0);
            indices.push_back(i);
            indices.push_back(i + 1);
        }

        Mesh mesh;
        mesh.Upload(vertices, indices);
        return mesh;
    }
}