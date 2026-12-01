#pragma once

#include <glm/glm.hpp>
#include <string>

namespace Ashburn
{
    class Shader
    {
    public:
        Shader() = default;
        ~Shader();

        bool LoadFromFiles(const std::string& vertexPath, const std::string& fragmentPath);
        void Bind() const;
        void Unbind() const;
        void Destroy();

        unsigned int GetProgramID() const { return m_ProgramID; }

        void SetInt(const std::string& name, int value) const;
        void SetFloat(const std::string& name, float value) const;
        void SetVec3(const std::string& name, const glm::vec3& value) const;
        void SetMat4(const std::string& name, const glm::mat4& matrix) const;

    private:
        unsigned int m_ProgramID = 0;

        static std::string ReadFile(const std::string& filepath);
        static unsigned int CompileShader(unsigned int type, const std::string& source);
    };
}