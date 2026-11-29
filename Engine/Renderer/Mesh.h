#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace Ashburn
{
    struct Vertex
    {
        glm::vec3 Position;
        glm::vec3 Color;
        glm::vec3 Normal;
        glm::vec2 TexCoord;
    };

    class Mesh
    {
    public:
        Mesh() = default;
        ~Mesh();

        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;

        Mesh(Mesh&& other) noexcept;
        Mesh& operator=(Mesh&& other) noexcept;

        void Create(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
        void Draw() const;
        void Destroy();

        static Mesh CreateCube(const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreatePlane(float size, const glm::vec3& color = glm::vec3(1.0f));
        static Mesh LoadFromOBJ(const std::string& filepath, const glm::vec3& color = glm::vec3(1.0f));

    private:
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        unsigned int m_EBO = 0;
        unsigned int m_IndexCount = 0;
    };
}