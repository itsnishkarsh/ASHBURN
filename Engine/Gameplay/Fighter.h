#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Renderer/Texture.h"

#include <glm/glm.hpp>
#include <algorithm>
#include <deque>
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
        Crouch,
        Jump,
        Backflip,
        FrontFlipSlam,
        SlashCombo,
        LowSlash,
        AirSlash,
        KickCombo,
        LowSweep,
        JumpKick,
        AstralDash,
        Block,
        HitStun,
        Knockdown,
        PickingUp,
        SuryaAwakening,
        PashupataMeditate,
        KneelDefeat,
        ExecuteFinisher,
        Defeated,
        Victory
    };

    enum class HitOutcome
    {
        None,
        Hit,
        Blocked,
        Parried
    };

    struct StrikeInfo
    {
        glm::vec3 WorldPos{ 0.0f };
        float Radius = 1.25f;
        float Damage = 10.0f;
        float Knockback = 4.0f;
        bool CausesKnockdown = false;
        bool IsHigh = false;
        bool IsLow = false;
        bool IsHeavy = false;
    };

    struct FighterPose
    {
        bool UseFootIK = true;
        float BodySpinZ = 0.0f;
        float RootOffsetY = 0.0f;
        float HipOffsetY = 0.0f;
        float TorsoLeanZ = 0.0f;
        float HeadTiltZ = 0.0f;
        float LeadShoulderZ = 0.0f;
        float LeadElbowZ = 0.0f;
        float WeaponPitchZ = 0.0f;
        float RearShoulderZ = 0.0f;
        float RearElbowZ = 0.0f;
        float LeadHipZ = 0.0f;
        float LeadKneeZ = 0.0f;
        float RearHipZ = 0.0f;
        float RearKneeZ = 0.0f;
        glm::vec2 LeadFootTarget{ 0.45f, 0.0f };
        glm::vec2 RearFootTarget{ -0.45f, 0.0f };
        float ScarfTrailZ = 0.0f;
    };

    struct SwordTrailSample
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

    struct CharacterSpriteSet
    {
        Shader* SpriteShader = nullptr;
        unsigned int QuadVAO = 0;

        const Texture* Head = nullptr;
        const Texture* Torso = nullptr;
        const Texture* Coat = nullptr;
        const Texture* UpperArm = nullptr;
        const Texture* Forearm = nullptr;
        const Texture* Thigh = nullptr;
        const Texture* Calf = nullptr;
        const Texture* Foot = nullptr;
        const Texture* Weapon = nullptr;
    };

    class Fighter
    {
    public:
        void Initialize(
            const std::string& name,
            CharacterArchetype archetype,
            const glm::vec3& startPos,
            int facingDir,
            const glm::vec3& rimColor,
            const glm::vec3& energyColor);

        void EquipWeapon(const Mesh* weaponMesh, float bladeLength, float strikeReach);

        void Move(float direction, float deltaTime);
        void SetCrouching(bool crouching);
        void TriggerJump(float moveDir);
        void TriggerBackflip();
        void TriggerFrontFlipSlam();
        void TriggerPunch(bool holdingDown = false);
        void TriggerKick(bool holdingDown = false);
        void TriggerAstralDash();
        void TriggerVictory();
        void TriggerKneelDefeat();
        void TriggerExecuteFinisher();
        void ForceUnsheatheIdle();
        void TriggerSuryaAscension();
        void TriggerPashupataMeditate();
        void TriggerPashupataSlash();
        void StartAstraWrath(float duration = 11.5f);
        void SetBlocking(bool blocking);
        void GainEnergy(float amount);
        void ConsumeFullEnergy() { m_AstraEnergy = 0.0f; }
        void ReduceWrathTimer(float seconds) { if (m_WrathActive) m_WrathTimer = std::max(0.1f, m_WrathTimer - seconds); }
        void SetHealth(float hp) { m_Health = glm::clamp(hp, 0.0f, m_MaxHealth); }
        void SetFacing(int dir) { m_Facing = (dir >= 0) ? 1 : -1; }
        void SetPositionX(float x) { m_Position.x = glm::clamp(x, -7.80f, 7.80f); }

        bool HasWeapon() const { return m_HasWeapon; }
        const glm::vec3& GetDroppedWeaponPos() const { return m_DroppedWeaponPos; }
        void DropWeapon(float knockbackDir);
        bool TryPickupWeapon();

        HitOutcome TakeHit(const StrikeInfo& strike, float knockbackDir, int attackerComboCount = 1);
        void ApplyParryStagger(float knockbackDir);

        void Update(float deltaTime, float timeSeconds, float opponentX);
        void DrawSilhouette(
            Shader& silShader,
            const ShadowAnatomyMeshes& anatomy,
            const CharacterSpriteSet* sprites = nullptr) const;

        const glm::vec3& GetPosition() const { return m_Position; }
        FighterState GetState() const { return m_State; }
        int GetFacing() const { return m_Facing; }
        int GetComboStep() const { return m_ComboStep; }
        float GetHealth() const { return m_Health; }
        float GetMaxHealth() const { return m_MaxHealth; }
        float GetAstraEnergy() const { return m_AstraEnergy; }
        float GetAstraGlow() const { return m_AstraGlow; }
        bool IsAirborne() const { return m_Position.y > m_GroundY + 0.02f; }
        bool IsInvulnerable() const;
        bool IsAttacking() const;

        bool IsWrathActive() const { return m_WrathActive; }
        bool IsAstraWrathActive() const { return m_AstraWrathActive; }
        float GetAstraWrathTimer() const { return m_AstraWrathTimer; }
        bool IsAwakening() const { return m_State == FighterState::SuryaAwakening; }
        float GetSuryaAscensionProgress() const;
        float GetWrathTimer() const { return m_WrathTimer; }
        float GetWrathDuration() const { return m_WrathDuration; }

        bool ConsumeFirstDefeat();
        bool ConsumeSuryaExpired();
        bool ConsumeAstraWrathExpired();

        bool IsStrikeActive() const { return m_StrikeActive && !m_HasHitThisAttack; }
        void MarkAttackLanded() { m_HasHitThisAttack = true; }
        StrikeInfo GetStrikeInfo() const;

        bool ConsumeLandingDust(glm::vec3& outPos);
        bool ConsumeStepDust(glm::vec3& outPos);
        bool ConsumeSheatheSound();

    private:
        std::string m_Name;
        CharacterArchetype m_Archetype = CharacterArchetype::RivalWarrior;
        glm::vec3 m_Position{ 0.0f };
        float m_GroundY = -1.30f;
        int m_Facing = 1;
        glm::vec3 m_RimColor{ 1.0f };
        glm::vec3 m_EnergyColor{ 1.0f };

        float m_Health = 100.0f;
        float m_MaxHealth = 100.0f;
        float m_AstraEnergy = 50.0f;
        float m_MaxAstra = 100.0f;

        FighterState m_State = FighterState::Idle;
        float m_StateTimer = 0.0f;
        float m_BlockTimer = 0.0f;
        float m_VelocityX = 0.0f;
        float m_VelocityY = 0.0f;
        int m_ComboStep = 0;
        bool m_ComboQueued = false;
        bool m_LandedDustPending = false;
        bool m_StepDustPending = false;
        float m_StepDustTimer = 0.0f;
        bool m_HasSlamTriggered = false;
        bool m_WeaponSheathed = false;
        bool m_SheatheSoundPending = false;

        bool m_HasWeapon = true;
        glm::vec3 m_DroppedWeaponPos{ 0.0f };
        glm::vec3 m_DroppedWeaponVel{ 0.0f };
        float m_DroppedWeaponRot = 0.0f;
        float m_DroppedWeaponSpin = 0.0f;

        bool m_WrathUsedThisRound = false;
        bool m_WrathActive = false;
        float m_WrathTimer = 0.0f;
        float m_WrathDuration = 15.0f;
        float m_KavachaGlow = 0.0f;
        float m_AstraGlow = 0.0f;
        bool m_AstraWrathActive = false;
        float m_AstraWrathTimer = 0.0f;
        bool m_AstraWrathExpiredEvent = false;
        bool m_FirstDefeatEvent = false;
        bool m_SuryaExpiredEvent = false;

        bool m_StrikeActive = false;
        bool m_HasHitThisAttack = false;
        float m_StrikeRadius = 1.25f;

        const Mesh* m_WeaponMesh = nullptr;
        float m_BladeLength = 1.2f;
        float m_StrikeReach = 1.4f;

        float m_HitFlashTimer = 0.0f;
        float m_EchoTimer = 0.0f;
        glm::vec3 m_EchoOriginPos{ 0.0f };
        FighterPose m_EchoPose{};

        FighterPose m_CurrentPose{};
        std::deque<SwordTrailSample> m_TrailSamples;
        glm::vec3 m_LatestHiltWorld{ 0.0f };
        glm::vec3 m_LatestTipWorld{ 0.0f };

        bool CanActGrounded() const;
        void SpawnEcho();
        void ComputeSwordWorldPoints(const FighterPose& pose, glm::vec3& outHilt, glm::vec3& outTip) const;
        void RenderShadowRig(
            Shader& silShader,
            const ShadowAnatomyMeshes& anatomy,
            const CharacterSpriteSet* sprites,
            const glm::vec3& rootPos,
            const FighterPose& pose,
            bool isGhostEcho) const;
        FighterPose GetTargetPose(float timeSeconds) const;
        static FighterPose LerpPose(const FighterPose& a, const FighterPose& b, float t);
    };
}