#pragma once

#include <string>

namespace Ashburn
{
    class Texture
    {
    public:
        Texture() = default;
        ~Texture();

        Texture(const Texture&) = delete;
        Texture& operator=(const Texture&) = delete;

        bool LoadFromFile(const std::string& filepath, bool flipVertically = true);
        bool CreateWhite();
        void Bind(unsigned int slot = 0) const;
        void Unbind() const;
        void Destroy();

    private:
        unsigned int m_TextureID = 0;
        int m_Width = 0;
        int m_Height = 0;
        int m_Channels = 0;
    };
}