#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/Texture.h"

#include <glm/glm.hpp>
#include <string>

namespace Ashburn
{
    enum class FighterState
    {
        Idle,
        MoveForward,
        MoveBackward,
        Punch,
        Kick,
        RemnantEcho,
        Block,
        HitStun
    };

    struct FighterPose
    {
        float TorsoLeanZ = 0.0f;
        float HeadTiltZ = 0.0f;

        float LeadShoulderZ = 0.0f;
        float LeadElbowZ = 0.0f;

        float RearShoulderZ = 0.0f;
        float RearElbowZ = 0.0f;

        float LeadHipZ = 0.0f;
        float LeadKneeZ = 0.0f;

        float RearHipZ = 0.0f;
        float RearKneeZ = 0.0f;
    };

    class Fighter
    {
    public:
        Fighter() = default;

        void Initialize(const std::string& name, const glm::vec3& startPos, int facingDir, const glm::vec3& baseColor);

        void Move(float direction, float deltaTime);
        void TriggerPunch();
        void TriggerKick();
        void TriggerRemnantEcho();
        void SetBlocking(bool blocking);
        void TakeHit(float damage, float knockbackDir);
        void GainRemnant(float amount);

        void Update(float deltaTime, float timeSeconds, float opponentX);
        void Draw(Shader& shader, const Mesh& partMesh, const Texture& whiteTex) const;

        glm::vec3 GetPosition() const { return m_Position; }
        glm::vec3 GetActiveStrikeWorldPos() const { return m_ActiveStrikeWorldPos; }
        bool IsStrikeActive() const { return m_StrikeActive && !m_HasHitThisAttack; }
        void MarkAttackLanded() { m_HasHitThisAttack = true; }

        float GetHealth() const { return m_Health; }
        float GetMaxHealth() const { return m_MaxHealth; }
        float GetRemnantEnergy() const { return m_RemnantEnergy; }
        float GetMaxRemnantEnergy() const { return m_MaxRemnant; }
        FighterState GetState() const { return m_State; }
        int GetFacing() const { return m_Facing; }

    private:
        std::string m_Name;
        glm::vec3 m_Position{ 0.0f, -1.0f, 0.0f };
        int m_Facing = 1;

        glm::vec3 m_BaseColor{ 0.15f, 0.15f, 0.18f };
        float m_HitFlashTimer = 0.0f;

        float m_Health = 100.0f;
        float m_MaxHealth = 100.0f;
        float m_RemnantEnergy = 40.0f;
        float m_MaxRemnant = 100.0f;

        FighterState m_State = FighterState::Idle;
        float m_StateTimer = 0.0f;
        float m_VelocityX = 0.0f;

        // Spectral afterimage left behind when channeling a Remnant
        glm::vec3 m_EchoOriginPos{ 0.0f };
        FighterPose m_EchoPose{};
        float m_EchoTimer = 0.0f;

        FighterPose m_CurrentPose{};
        glm::vec3 m_ActiveStrikeWorldPos{ 0.0f };
        bool m_StrikeActive = false;
        bool m_HasHitThisAttack = false;

        void RenderRig(Shader& shader, const Mesh& partMesh, const glm::vec3& rootPos, const FighterPose& pose, const glm::vec3& color) const;
        FighterPose GetTargetPose(float timeSeconds) const;
        static FighterPose LerpPose(const FighterPose& a, const FighterPose& b, float t);
    };
}