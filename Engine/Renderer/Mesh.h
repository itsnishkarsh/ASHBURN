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

        void Draw() const;
        void Destroy();

        static Mesh CreateCube(const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreatePlane(float size = 10.0f, const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreateTaperedLimb(float topRadius, float bottomRadius, int segments = 16, const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreateTorsoMesh(const glm::vec3& color = glm::vec3(1.0f));
        static Mesh CreateSword(float bladeLength = 1.0f, const glm::vec3& color = glm::vec3(1.0f));

        // 2D Anatomical Silhouette builders
        static Mesh Create2DAnatomyPart(const std::vector<glm::vec3>& slices, const glm::vec3& color = glm::vec3(1.0f));
        static Mesh Create2DCircle(float radius, int segments = 18, const glm::vec3& color = glm::vec3(1.0f));

    private:
        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        unsigned int m_EBO = 0;
        unsigned int m_IndexCount = 0;

        void Upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
    };
}