#pragma once

#include "Scene/Entity.h"
#include <vector>

namespace Ashburn
{
    class Scene
    {
    public:
        Entity& CreateEntity(const std::string& name)
        {
            Entity entity;
            entity.Name = name;
            m_Entities.push_back(entity);
            return m_Entities.back();
        }

        Entity* FindEntity(const std::string& name)
        {
            for (auto& entity : m_Entities)
            {
                if (entity.Name == name)
                {
                    return &entity;
                }
            }
            return nullptr;
        }

        std::vector<Entity>& GetEntities() { return m_Entities; }
        const std::vector<Entity>& GetEntities() const { return m_Entities; }

    private:
        std::vector<Entity> m_Entities;
    };
}