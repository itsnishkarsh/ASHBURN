#include "Renderer/Shader.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iostream>
#include <sstream>

namespace Ashburn
{
    Shader::~Shader()
    {
        Destroy();
    }

    bool Shader::LoadFromFiles(const std::string& vertexPath, const std::string& fragmentPath)
    {
        std::string vertSource = ReadFile(vertexPath);
        std::string fragSource = ReadFile(fragmentPath);

        if (vertSource.empty() || fragSource.empty())
        {
            return false;
        }

        unsigned int vertShader = CompileShader(GL_VERTEX_SHADER, vertSource);
        unsigned int fragShader = CompileShader(GL_FRAGMENT_SHADER, fragSource);

        if (vertShader == 0 || fragShader == 0)
        {
            glDeleteShader(vertShader);
            glDeleteShader(fragShader);
            return false;
        }

        m_ProgramID = glCreateProgram();
        glAttachShader(m_ProgramID, vertShader);
        glAttachShader(m_ProgramID, fragShader);
        glLinkProgram(m_ProgramID);

        int success = 0;
        glGetProgramiv(m_ProgramID, GL_LINK_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetProgramInfoLog(m_ProgramID, 512, nullptr, infoLog);
            std::cerr << "[Shader] Linking error:\n" << infoLog << "\n";
            glDeleteProgram(m_ProgramID);
            m_ProgramID = 0;
        }

        glDeleteShader(vertShader);
        glDeleteShader(fragShader);

        return m_ProgramID != 0;
    }

    void Shader::Bind() const
    {
        glUseProgram(m_ProgramID);
    }

    void Shader::Unbind() const
    {
        glUseProgram(0);
    }

    void Shader::Destroy()
    {
        if (m_ProgramID != 0)
        {
            glDeleteProgram(m_ProgramID);
            m_ProgramID = 0;
        }
        m_UniformLocationCache.clear();
    }

    void Shader::SetInt(const std::string& name, int value)
    {
        glUniform1i(GetUniformLocation(name), value);
    }

    void Shader::SetVec3(const std::string& name, const glm::vec3& value)
    {
        glUniform3fv(GetUniformLocation(name), 1, glm::value_ptr(value));
    }

    void Shader::SetMat4(const std::string& name, const glm::mat4& value)
    {
        glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
    }

    int Shader::GetUniformLocation(const std::string& name)
    {
        auto it = m_UniformLocationCache.find(name);
        if (it != m_UniformLocationCache.end())
        {
            return it->second;
        }

        int location = glGetUniformLocation(m_ProgramID, name.c_str());
        m_UniformLocationCache[name] = location;
        return location;
    }

    std::string Shader::ReadFile(const std::string& filepath)
    {
        std::ifstream file(filepath);
        if (!file.is_open())
        {
            std::cerr << "[Shader] Could not open file: " << filepath << "\n";
            return "";
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    unsigned int Shader::CompileShader(unsigned int type, const std::string& source)
    {
        unsigned int shader = glCreateShader(type);
        const char* src = source.c_str();
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        int success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, nullptr, infoLog);
            std::cerr << "[Shader] Compilation error:\n" << infoLog << "\n";
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }
}