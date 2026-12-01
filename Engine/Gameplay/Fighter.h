#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"

#include <deque>
#include <glm/glm.hpp>
#include <string>

namespace Ashburn
{
    enum class CharacterArchetype
    {
        Arjuna,
        RivalWarrior
    };

    enum class FighterState
    {
        Idle,
        MoveForward,
        MoveBackward,
        SlashCombo,
        RoundhouseKick,
        AstralDash,
        Block,
        HitStun
    };

    struct FighterPose
    {
        float HipOffsetY = 0.0f;
        float PelvisTwistY = 0.0f;
        float TorsoLeanZ = 0.0f;
        float TorsoTwistY = 0.0f;
        float HeadTiltZ = 0.0f;

        float LeadShoulderZ = 0.0f;
        float LeadShoulderX = 0.0f;
        float LeadElbowZ = 0.0f;
        float WeaponPitchZ = 0.0f;
        float WeaponRollX = 0.0f;

        float RearShoulderZ = 0.0f;
        float RearElbowZ = 0.0f;

        float LeadHipZ = 0.0f;
        float LeadKneeZ = 0.0f;

        float RearHipZ = 0.0f;
        float RearKneeZ = 0.0f;

        float ScarfTrailZ = 0.0f;

        bool UseFootIK = true;
        glm::vec2 LeadFootTarget{ 0.30f, 0.0f };
        glm::vec2 RearFootTarget{ -0.28f, 0.0f };
    };

    struct BladeTrailSample
    {
        glm::vec3 HiltWorld;
        glm::vec3 TipWorld;
        float Life;
        float MaxLife;
    };

    struct ShadowAnatomyMeshes
    {
        const Mesh* HeadProfile = nullptr;
        const Mesh* Torso = nullptr;
        const Mesh* Dhoti = nullptr;
        const Mesh* UpperArm = nullptr;
        const Mesh* Forearm = nullptr;
        const Mesh* Thigh = nullptr;
        const Mesh* Calf = nullptr;
        const Mesh* Foot = nullptr;
        const Mesh* JointCircle = nullptr;
        const Mesh* Box = nullptr;
    };

    class Fighter
    {
    public:
        Fighter() = default;

        void Initialize(
            const std::string& name,
            CharacterArchetype archetype,
            const glm::vec3& startPos,
            int facingDir,
            const glm::vec3& rimColor,
            const glm::vec3& energyColor);

        void EquipWeapon(const Mesh* weaponMesh, float bladeLength, float strikeReach);

        void Move(float direction, float deltaTime);
        void TriggerPunch();
        void TriggerKick();
        void TriggerAstralDash();
        void SetBlocking(bool blocking);
        void TakeHit(float damage, float knockbackDir);
        void GainEnergy(float amount);

        void Update(float deltaTime, float timeSeconds, float opponentX);
        void DrawSilhouette(Shader& silShader, const ShadowAnatomyMeshes& anatomy) const;

        glm::vec3 GetPosition() const { return m_Position; }
        glm::vec3 GetActiveStrikeWorldPos() const { return m_ActiveStrikeWorldPos; }
        float GetStrikeRadius() const { return m_StrikeRadius; }
        bool IsStrikeActive() const { return m_StrikeActive && !m_HasHitThisAttack; }
        void MarkAttackLanded() { m_HasHitThisAttack = true; }

        int GetComboStep() const { return m_ComboStep; }
        float GetHealth() const { return m_Health; }
        float GetMaxHealth() const { return m_MaxHealth; }
        float GetAstraEnergy() const { return m_AstraEnergy; }
        float GetMaxAstraEnergy() const { return m_MaxAstra; }
        FighterState GetState() const { return m_State; }
        int GetFacing() const { return m_Facing; }

    private:
        std::string m_Name;
        CharacterArchetype m_Archetype = CharacterArchetype::Arjuna;
        glm::vec3 m_Position{ 0.0f, -1.28f, 0.0f };
        int m_Facing = 1;

        glm::vec3 m_RimColor{ 0.25f, 0.72f, 1.0f };
        glm::vec3 m_EnergyColor{ 0.35f, 0.88f, 1.0f };
        float m_HitFlashTimer = 0.0f;

        const Mesh* m_WeaponMesh = nullptr;
        float m_BladeLength = 1.05f;
        float m_StrikeReach = 1.35f;
        float m_StrikeRadius = 1.00f;

        float m_Health = 100.0f;
        float m_MaxHealth = 100.0f;
        float m_AstraEnergy = 50.0f;
        float m_MaxAstra = 100.0f;

        FighterState m_State = FighterState::Idle;
        float m_StateTimer = 0.0f;
        float m_VelocityX = 0.0f;
        int m_ComboStep = 0;
        bool m_ComboQueued = false;

        glm::vec3 m_EchoOriginPos{ 0.0f };
        FighterPose m_EchoPose{};
        float m_EchoTimer = 0.0f;

        FighterPose m_CurrentPose{};
        glm::vec3 m_ActiveStrikeWorldPos{ 0.0f };
        glm::vec3 m_LatestHiltWorld{ 0.0f };
        glm::vec3 m_LatestTipWorld{ 0.0f };
        bool m_StrikeActive = false;
        bool m_HasHitThisAttack = false;

        std::deque<BladeTrailSample> m_TrailSamples;

        void ComputeSwordWorldPoints(const FighterPose& pose, glm::vec3& outHilt, glm::vec3& outTip) const;
        void RenderShadowRig(
            Shader& silShader,
            const ShadowAnatomyMeshes& anatomy,
            const glm::vec3& rootPos,
            const FighterPose& pose,
            bool isGhostEcho) const;

        FighterPose GetTargetPose(float timeSeconds) const;
        static FighterPose LerpPose(const FighterPose& a, const FighterPose& b, float t);
    };
}