#pragma once

#include "Renderer/Shader.h"

#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include <vector>

struct ufbx_scene;
struct ufbx_anim;

namespace Ashburn
{
    struct SkinnedVertex
    {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::ivec4 BoneIDs{ 0, 0, 0, 0 };
        glm::vec4 Weights{ 1.0f, 0.0f, 0.0f, 0.0f };
    };

    struct BoneInfo
    {
        std::string Name;
        glm::mat4 InverseBindMatrix{ 1.0f };
    };

    struct AnimClip
    {
        ufbx_scene* Scene = nullptr;
        const ufbx_anim* Anim = nullptr;
        float TimeBegin = 0.0f;
        float Duration = 0.0f;
        bool OwnsScene = false;
        // Maps our global bone index -> node typed_id inside this clip's scene (-1 if not found)
        std::vector<int> BoneToNodeId;
    };

    class SkinnedMesh
    {
    public:
        SkinnedMesh() = default;
        ~SkinnedMesh();

        SkinnedMesh(const SkinnedMesh&) = delete;
        SkinnedMesh& operator=(const SkinnedMesh&) = delete;

        bool LoadFromFBX(const std::string& filepath, const std::string& defaultClipName = "idle");
        bool LoadAnimationClip(const std::string& clipName, const std::string& filepath);

        void EvaluatePose(
            const std::string& clipName,
            float timeSeconds,
            bool loop,
            std::vector<glm::mat4>& outBoneMatrices) const;

        void EvaluateBlendedPose(
            const std::string& fromClip,
            float fromTime,
            bool fromLoop,
            const std::string& toClip,
            float toTime,
            bool toLoop,
            float blendAlpha,
            std::vector<glm::mat4>& outBoneMatrices) const;

        void Draw(Shader& skinnedShader, const std::vector<glm::mat4>& boneMatrices) const;
        void Destroy();

        bool IsLoaded() const { return m_VAO != 0 && m_IndexCount > 0; }
        bool HasClip(const std::string& clipName) const { return m_Clips.find(clipName) != m_Clips.end(); }
        size_t GetBoneCount() const { return m_Bones.size(); }

    private:
        ufbx_scene* m_BaseScene = nullptr;
        std::vector<BoneInfo> m_Bones;
        std::unordered_map<std::string, AnimClip> m_Clips;
        glm::mat4 m_NormalizeMat{ 1.0f };

        unsigned int m_VAO = 0;
        unsigned int m_VBO = 0;
        unsigned int m_EBO = 0;
        unsigned int m_IndexCount = 0;

        void BuildBoneMapping(AnimClip& clip) const;
    };
}