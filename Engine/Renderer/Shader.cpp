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
        std::string vertexSource = ReadFile(vertexPath);
        std::string fragmentSource = ReadFile(fragmentPath);

        if (vertexSource.empty() || fragmentSource.empty())
        {
            std::cerr << "[Shader] Failed to read shader files: " << vertexPath << ", " << fragmentPath << "\n";
            return false;
        }

        unsigned int vertShader = CompileShader(GL_VERTEX_SHADER, vertexSource);
        unsigned int fragShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);

        if (vertShader == 0 || fragShader == 0)
        {
            if (vertShader != 0) glDeleteShader(vertShader);
            if (fragShader != 0) glDeleteShader(fragShader);
            return false;
        }

        Destroy();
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
            std::cerr << "[Shader] Program link error:\n" << infoLog << "\n";
            glDeleteShader(vertShader);
            glDeleteShader(fragShader);
            Destroy();
            return false;
        }

        glDeleteShader(vertShader);
        glDeleteShader(fragShader);
        return true;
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
    }

    void Shader::SetInt(const std::string& name, int value) const
    {
        int location = glGetUniformLocation(m_ProgramID, name.c_str());
        glUniform1i(location, value);
    }

    void Shader::SetFloat(const std::string& name, float value) const
    {
        int location = glGetUniformLocation(m_ProgramID, name.c_str());
        glUniform1f(location, value);
    }

    void Shader::SetVec3(const std::string& name, const glm::vec3& value) const
    {
        int location = glGetUniformLocation(m_ProgramID, name.c_str());
        glUniform3fv(location, 1, glm::value_ptr(value));
    }

    void Shader::SetMat4(const std::string& name, const glm::mat4& matrix) const
    {
        int location = glGetUniformLocation(m_ProgramID, name.c_str());
        glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
    }

    std::string Shader::ReadFile(const std::string& filepath)
    {
        std::ifstream file(filepath);
        if (!file.is_open())
        {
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
            std::cerr << "[Shader] Compile error ("
                      << (type == GL_VERTEX_SHADER ? "VERTEX" : "FRAGMENT")
                      << "):\n" << infoLog << "\n";
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }
}