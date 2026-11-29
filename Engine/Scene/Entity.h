#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/Texture.h"
#include "Renderer/Transform.h"

#include <glm/glm.hpp>
#include <string>

namespace Ashburn
{
    struct Entity
    {
        std::string Name = "Entity";
        Transform EntityTransform;
        const Mesh* EntityMesh = nullptr;
        const Texture* EntityTexture = nullptr;
        glm::vec3 TintColor{ 1.0f, 1.0f, 1.0f };
        bool Visible = true;
    };
}