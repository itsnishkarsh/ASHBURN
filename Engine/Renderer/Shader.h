#pragma once

#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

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

        void SetInt(const std::string& name, int value);
        void SetVec3(const std::string& name, const glm::vec3& value);
        void SetMat4(const std::string& name, const glm::mat4& value);

    private:
        unsigned int m_ProgramID = 0;
        std::unordered_map<std::string, int> m_UniformLocationCache;

        int GetUniformLocation(const std::string& name);
        std::string ReadFile(const std::string& filepath);
        unsigned int CompileShader(unsigned int type, const std::string& source);
    };
}