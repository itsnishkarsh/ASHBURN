#pragma once

#include <glm/glm.hpp>
#include <vector>

namespace Ashburn
{
    struct Vertex
    {
        glm::vec3 Position;
        glm::vec3 Color;
        glm::vec3 Normal;
    };

    class Mesh
    {
    public:
        Mesh() = default;
        ~Mesh();

        // Prevent accidental double-free of GPU buffers
        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;

        // Allow safe transfer of GPU buffer ownership
        Mesh(Mesh&& other) noexcept;
        Mesh& operator=(Mesh&& other) noexcept;

        void Create(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
        void Draw() const;
        void Destroy();

        static Mesh CreateCube(const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreatePlane(float size, const glm::vec3& color);

    private:
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        unsigned int m_EBO = 0;
        unsigned int m_IndexCount = 0;
    };
}