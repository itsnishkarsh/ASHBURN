#include "Renderer/SkinnedMesh.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <ufbx.h>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace Ashburn
{
    namespace
    {
        glm::mat4 UfbxToGlm(const ufbx_matrix& m)
        {
            glm::mat4 res(1.0f);
            res[0] = glm::vec4(static_cast<float>(m.m00), static_cast<float>(m.m10), static_cast<float>(m.m20), 0.0f);
            res[1] = glm::vec4(static_cast<float>(m.m01), static_cast<float>(m.m11), static_cast<float>(m.m21), 0.0f);
            res[2] = glm::vec4(static_cast<float>(m.m02), static_cast<float>(m.m12), static_cast<float>(m.m22), 0.0f);
            res[3] = glm::vec4(static_cast<float>(m.m03), static_cast<float>(m.m13), static_cast<float>(m.m23), 1.0f);
            return res;
        }

        std::string StripBonePrefix(const std::string& name)
        {
            size_t colon = name.find_last_of(':');
            if (colon != std::string::npos)
            {
                return name.substr(colon + 1);
            }
            return name;
        }
    }

    SkinnedMesh::~SkinnedMesh()
    {
        Destroy();
    }

    void SkinnedMesh::BuildBoneMapping(AnimClip& clip) const
    {
        clip.BoneToNodeId.assign(m_Bones.size(), -1);
        if (!clip.Scene) return;

        std::unordered_map<std::string, int> nameToNodeId;
        nameToNodeId.reserve(clip.Scene->nodes.count);

        for (size_t i = 0; i < clip.Scene->nodes.count; ++i)
        {
            const ufbx_node* node = clip.Scene->nodes.data[i];
            std::string rawName(node->name.data, node->name.length);
            nameToNodeId[StripBonePrefix(rawName)] = static_cast<int>(node->typed_id);
        }

        int matchedCount = 0;
        for (size_t b = 1; b < m_Bones.size(); ++b)
        {
            auto it = nameToNodeId.find(StripBonePrefix(m_Bones[b].Name));
            if (it != nameToNodeId.end())
            {
                clip.BoneToNodeId[b] = it->second;
                matchedCount++;
            }
        }

        std::cout << "[SkinnedMesh] Mapped " << matchedCount << "/" << (m_Bones.size() - 1) << " bones\n";
    }

    bool SkinnedMesh::LoadFromFBX(const std::string& filepath, const std::string& defaultClipName)
    {
        Destroy();

        ufbx_load_opts opts = {};
        opts.target_axes = ufbx_axes_right_handed_y_up;
        opts.target_unit_meters = 1.0f;

        ufbx_error error = {};
        m_BaseScene = ufbx_load_file(filepath.c_str(), &opts, &error);
        if (!m_BaseScene)
        {
            std::cerr << "[SkinnedMesh] Failed to load FBX '" << filepath << "': " << error.description.data << "\n";
            return false;
        }

        std::vector<SkinnedVertex> vertices;
        std::vector<unsigned int> indices;
        std::unordered_map<std::string, int> nameToBoneIndex;

        m_Bones.push_back({ "__root_identity__", glm::mat4(1.0f) });

        for (size_t n = 0; n < m_BaseScene->nodes.count; ++n)
        {
            const ufbx_node* node = m_BaseScene->nodes.data[n];
            if (!node->mesh) continue;

            const ufbx_mesh* mesh = node->mesh;
            const ufbx_skin_deformer* skin = (mesh->skin_deformers.count > 0) ? mesh->skin_deformers.data[0] : nullptr;

            std::vector<int> clusterToBone;
            if (skin)
            {
                clusterToBone.resize(skin->clusters.count, 0);
                for (size_t c = 0; c < skin->clusters.count; ++c)
                {
                    const ufbx_skin_cluster* cluster = skin->clusters.data[c];
                    std::string boneName(cluster->bone_node->name.data, cluster->bone_node->name.length);
                    std::string cleanName = StripBonePrefix(boneName);

                    auto it = nameToBoneIndex.find(cleanName);
                    if (it != nameToBoneIndex.end())
                    {
                        clusterToBone[c] = it->second;
                    }
                    else if (m_Bones.size() < 128)
                    {
                        int newIndex = static_cast<int>(m_Bones.size());
                        nameToBoneIndex[cleanName] = newIndex;
                        m_Bones.push_back({ cleanName, UfbxToGlm(cluster->geometry_to_bone) });
                        clusterToBone[c] = newIndex;
                    }
                }
            }

            std::vector<uint32_t> triIndices(mesh->max_face_triangles * 3);
            for (size_t f = 0; f < mesh->faces.count; ++f)
            {
                ufbx_face face = mesh->faces.data[f];
                size_t numTris = ufbx_triangulate_face(triIndices.data(), triIndices.size(), mesh, face);

                for (size_t t = 0; t < numTris * 3; ++t)
                {
                    uint32_t idx = triIndices[t];
                    uint32_t vertIdx = mesh->vertex_indices.data[idx];

                    ufbx_vec3 pos = ufbx_get_vertex_vec3(&mesh->vertex_position, idx);
                    ufbx_vec3 norm = mesh->vertex_normal.exists
                        ? ufbx_get_vertex_vec3(&mesh->vertex_normal, idx)
                        : ufbx_vec3{ 0.0f, 1.0f, 0.0f };

                    SkinnedVertex v{};
                    v.Position = glm::vec3(static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z));
                    v.Normal = glm::vec3(static_cast<float>(norm.x), static_cast<float>(norm.y), static_cast<float>(norm.z));

                    if (skin && vertIdx < skin->vertices.count)
                    {
                        ufbx_skin_vertex sv = skin->vertices.data[vertIdx];
                        int count = std::min<int>(static_cast<int>(sv.num_weights), 4);
                        float totalWeight = 0.0f;

                        v.BoneIDs = glm::ivec4(0);
                        v.Weights = glm::vec4(0.0f);

                        for (int k = 0; k < count; ++k)
                        {
                            ufbx_skin_weight sw = skin->weights.data[sv.weight_begin + k];
                            v.BoneIDs[k] = clusterToBone[sw.cluster_index];
                            v.Weights[k] = static_cast<float>(sw.weight);
                            totalWeight += v.Weights[k];
                        }

                        if (totalWeight > 0.0001f) v.Weights /= totalWeight;
                        else v.Weights = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
                    }

                    indices.push_back(static_cast<unsigned int>(vertices.size()));
                    vertices.push_back(v);
                }
            }
        }

        if (vertices.empty())
        {
            std::cerr << "[SkinnedMesh] No mesh geometry found in '" << filepath << "'\n";
            Destroy();
            return false;
        }

        m_IndexCount = static_cast<unsigned int>(indices.size());

        glGenVertexArrays(1, &m_VAO);
        glGenBuffers(1, &m_VBO);
        glGenBuffers(1, &m_EBO);

        glBindVertexArray(m_VAO);

        glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(SkinnedVertex)), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)), indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), reinterpret_cast<void*>(offsetof(SkinnedVertex, Position)));

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), reinterpret_cast<void*>(offsetof(SkinnedVertex, Normal)));

        glEnableVertexAttribArray(2);
        glVertexAttribIPointer(2, 4, GL_INT, sizeof(SkinnedVertex), reinterpret_cast<void*>(offsetof(SkinnedVertex, BoneIDs)));

        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex), reinterpret_cast<void*>(offsetof(SkinnedVertex, Weights)));

        glBindVertexArray(0);

        if (m_BaseScene->anim_stacks.count > 0)
        {
            const ufbx_anim_stack* stack = m_BaseScene->anim_stacks.data[0];
            AnimClip clip{};
            clip.Scene = m_BaseScene;
            clip.Anim = stack->anim;
            clip.TimeBegin = static_cast<float>(stack->time_begin);
            clip.Duration = static_cast<float>(stack->time_end - stack->time_begin);
            clip.OwnsScene = false;
            BuildBoneMapping(clip);
            m_Clips[defaultClipName] = std::move(clip);
        }

        // Auto-measure rendered height on frame 0 and normalize to 1.75m tall with feet at y = 0
        m_NormalizeMat = glm::mat4(1.0f);
        std::vector<glm::mat4> initBones;
        EvaluatePose(defaultClipName, 0.0f, true, initBones);

        if (!initBones.empty())
        {
            float minY = 1e9f;
            float maxY = -1e9f;
            for (const auto& v : vertices)
            {
                glm::mat4 skinMat =
                    initBones[v.BoneIDs.x] * v.Weights.x +
                    initBones[v.BoneIDs.y] * v.Weights.y +
                    initBones[v.BoneIDs.z] * v.Weights.z +
                    initBones[v.BoneIDs.w] * v.Weights.w;
                glm::vec4 p = skinMat * glm::vec4(v.Position, 1.0f);
                minY = std::min(minY, p.y);
                maxY = std::max(maxY, p.y);
            }

            float rawHeight = maxY - minY;
            if (rawHeight > 0.0001f)
            {
                float scale = 1.75f / rawHeight;
                m_NormalizeMat = glm::scale(glm::mat4(1.0f), glm::vec3(scale)) *
                                 glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -minY, 0.0f));
                std::cout << "[SkinnedMesh] '" << filepath << "' raw height=" << rawHeight
                          << "m -> auto-normalized to 1.75m\n";
            }
        }

        std::cout << "[SkinnedMesh] Loaded base '" << filepath << "' (" << vertices.size() << " verts, "
                  << m_Bones.size() << " bones)\n";
        return true;
    }

    bool SkinnedMesh::LoadAnimationClip(const std::string& clipName, const std::string& filepath)
    {
        if (!IsLoaded()) return false;

        ufbx_load_opts opts = {};
        opts.target_axes = ufbx_axes_right_handed_y_up;
        opts.target_unit_meters = 1.0f;
        opts.ignore_geometry = true;

        ufbx_error error = {};
        ufbx_scene* animScene = ufbx_load_file(filepath.c_str(), &opts, &error);
        if (!animScene)
        {
            std::cerr << "[SkinnedMesh] MISSING clip '" << clipName << "' at '" << filepath << "'\n";
            return false;
        }

        if (animScene->anim_stacks.count == 0)
        {
            ufbx_free_scene(animScene);
            return false;
        }

        const ufbx_anim_stack* stack = animScene->anim_stacks.data[0];
        AnimClip clip{};
        clip.Scene = animScene;
        clip.Anim = stack->anim;
        clip.TimeBegin = static_cast<float>(stack->time_begin);
        clip.Duration = static_cast<float>(stack->time_end - stack->time_begin);
        clip.OwnsScene = true;
        BuildBoneMapping(clip);

        auto existing = m_Clips.find(clipName);
        if (existing != m_Clips.end() && existing->second.OwnsScene && existing->second.Scene)
        {
            ufbx_free_scene(existing->second.Scene);
        }

        m_Clips[clipName] = std::move(clip);
        std::cout << "[SkinnedMesh] Loaded clip '" << clipName << "' (" << m_Clips[clipName].Duration << "s)\n";
        return true;
    }

    void SkinnedMesh::EvaluatePose(
        const std::string& clipName,
        float timeSeconds,
        bool loop,
        std::vector<glm::mat4>& outBoneMatrices) const
    {
        outBoneMatrices.assign(m_Bones.size(), m_NormalizeMat);
        if (m_Bones.empty()) return;

        auto it = m_Clips.find(clipName);
        if (it == m_Clips.end())
        {
            it = m_Clips.find("idle");
            if (it == m_Clips.end()) return;
        }

        const AnimClip& clip = it->second;
        if (!clip.Scene || !clip.Anim || clip.Duration <= 0.0001f) return;

        float localTime = loop
            ? std::fmod(std::max(0.0f, timeSeconds), clip.Duration)
            : glm::clamp(timeSeconds, 0.0f, clip.Duration);

        float evalTime = clip.TimeBegin + localTime;
        ufbx_scene* evalScene = ufbx_evaluate_scene(clip.Scene, clip.Anim, evalTime, nullptr, nullptr);
        if (!evalScene) return;

        glm::vec3 rootOffset(0.0f);
        for (size_t i = 1; i < m_Bones.size(); ++i)
        {
            if (m_Bones[i].Name == "Hips")
            {
                int nodeId = clip.BoneToNodeId[i];
                if (nodeId >= 0 && static_cast<size_t>(nodeId) < evalScene->nodes.count)
                {
                    glm::mat4 hipsWorld = UfbxToGlm(evalScene->nodes.data[nodeId]->node_to_world);
                    rootOffset = glm::vec3(hipsWorld[3].x, 0.0f, hipsWorld[3].z);
                }
                break;
            }
        }

        outBoneMatrices[0] = m_NormalizeMat;
        for (size_t i = 1; i < m_Bones.size(); ++i)
        {
            int nodeId = clip.BoneToNodeId[i];
            if (nodeId >= 0 && static_cast<size_t>(nodeId) < evalScene->nodes.count)
            {
                glm::mat4 worldMat = UfbxToGlm(evalScene->nodes.data[nodeId]->node_to_world);
                worldMat[3].x -= rootOffset.x;
                worldMat[3].z -= rootOffset.z;
                outBoneMatrices[i] = m_NormalizeMat * worldMat * m_Bones[i].InverseBindMatrix;
            }
        }

        ufbx_free_scene(evalScene);
    }

    void SkinnedMesh::EvaluateBlendedPose(
        const std::string& fromClip,
        float fromTime,
        bool fromLoop,
        const std::string& toClip,
        float toTime,
        bool toLoop,
        float blendAlpha,
        std::vector<glm::mat4>& outBoneMatrices) const
    {
        if (blendAlpha >= 0.99f || fromClip == toClip)
        {
            EvaluatePose(toClip, toTime, toLoop, outBoneMatrices);
            return;
        }

        std::vector<glm::mat4> fromMats;
        std::vector<glm::mat4> toMats;
        EvaluatePose(fromClip, fromTime, fromLoop, fromMats);
        EvaluatePose(toClip, toTime, toLoop, toMats);

        outBoneMatrices.resize(m_Bones.size(), m_NormalizeMat);
        float a = glm::clamp(blendAlpha, 0.0f, 1.0f);
        for (size_t i = 0; i < m_Bones.size(); ++i)
        {
            outBoneMatrices[i] = fromMats[i] * (1.0f - a) + toMats[i] * a;
        }
    }

    void SkinnedMesh::Draw(Shader& skinnedShader, const std::vector<glm::mat4>& boneMatrices) const
    {
        if (!IsLoaded() || boneMatrices.empty()) return;

        int loc = glGetUniformLocation(skinnedShader.GetProgramID(), "uBoneMatrices");
        if (loc >= 0)
        {
            glUniformMatrix4fv(loc, static_cast<GLsizei>(boneMatrices.size()), GL_FALSE, glm::value_ptr(boneMatrices[0]));
        }

        glBindVertexArray(m_VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(m_IndexCount), GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    void SkinnedMesh::Destroy()
    {
        if (m_EBO != 0) glDeleteBuffers(1, &m_EBO);
        if (m_VBO != 0) glDeleteBuffers(1, &m_VBO);
        if (m_VAO != 0) glDeleteVertexArrays(1, &m_VAO);

        for (auto& kv : m_Clips)
        {
            if (kv.second.OwnsScene && kv.second.Scene != nullptr)
            {
                ufbx_free_scene(kv.second.Scene);
            }
        }
        m_Clips.clear();

        if (m_BaseScene != nullptr)
        {
            ufbx_free_scene(m_BaseScene);
        }

        m_VAO = 0;
        m_VBO = 0;
        m_EBO = 0;
        m_IndexCount = 0;
        m_BaseScene = nullptr;
        m_NormalizeMat = glm::mat4(1.0f);
        m_Bones.clear();
    }
}