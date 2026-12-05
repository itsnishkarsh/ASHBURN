#include "Gameplay/Fighter.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Ashburn
{
    namespace
    {
        constexpr float kArenaHalfWidth = 7.80f;
        constexpr float kAwakeningDuration = 5.50f;

        glm::mat4 Make2DTransform(const glm::vec2& pos, float rotZDeg, const glm::vec2& scale = glm::vec2(1.0f), float zLayer = 0.0f)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(pos.x, pos.y, zLayer));
            if (std::abs(rotZDeg) > 0.001f)
            {
                m = glm::rotate(m, glm::radians(rotZDeg), glm::vec3(0.0f, 0.0f, 1.0f));
            }
            m = glm::scale(m, glm::vec3(scale.x, scale.y, 1.0f));
            return m;
        }

        glm::mat4 MakeCharacterRoot(const glm::vec3& rootPos, int facing, float bodySpinZ, float rootOffsetY = 0.0f)
        {
            glm::mat4 root = glm::translate(glm::mat4(1.0f), glm::vec3(rootPos.x, rootPos.y + rootOffsetY, rootPos.z));
            root = glm::scale(root, glm::vec3(static_cast<float>(facing), 1.0f, 1.0f));
            if (std::abs(bodySpinZ) > 0.01f)
            {
                root = glm::translate(root, glm::vec3(0.0f, 0.84f, 0.0f));
                root = glm::rotate(root, glm::radians(bodySpinZ), glm::vec3(0.0f, 0.0f, 1.0f));
                root = glm::translate(root, glm::vec3(0.0f, -0.84f, 0.0f));
            }
            return root;
        }

        void DrawTexturedLimb(
            const CharacterSpriteSet* sprites,
            const Texture* tex,
            const glm::mat4& boneMat,
            float minX, float maxX,
            float minY, float maxY,
            const glm::vec3& bodyColor,
            Shader& fallbackShader)
        {
            if (!sprites || !sprites->SpriteShader || sprites->QuadVAO == 0 || !tex) return;

            glm::mat4 quadMat = boneMat *
                glm::translate(glm::mat4(1.0f), glm::vec3(minX, minY, 0.0f)) *
                glm::scale(glm::mat4(1.0f), glm::vec3(maxX - minX, maxY - minY, 1.0f));

            sprites->SpriteShader->Bind();
            sprites->SpriteShader->SetMat4("uModel", quadMat);
            sprites->SpriteShader->SetVec3("uBodyColor", bodyColor);

            tex->Bind(0);
            int loc = glGetUniformLocation(sprites->SpriteShader->GetProgramID(), "uTexture");
            if (loc >= 0) glUniform1i(loc, 0);

            glBindVertexArray(sprites->QuadVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glBindVertexArray(0);

            fallbackShader.Bind();
        }

        void Solve2BoneLegIK(
            const glm::vec2& hipPos,
            const glm::vec2& footTarget,
            float thighLen,
            float calfLen,
            glm::vec2& outKneePos,
            float& outThighAngleDeg,
            float& outCalfAngleDeg)
        {
            glm::vec2 diff = footTarget - hipPos;
            float dist = glm::length(diff);
            float maxReach = (thighLen + calfLen) * 0.992f;
            float minReach = std::abs(thighLen - calfLen) + 0.02f;
            dist = glm::clamp(dist, minReach, maxReach);

            float baseAngle = std::atan2(diff.x, -diff.y);

            float cosHipOffset = (thighLen * thighLen + dist * dist - calfLen * calfLen) / (2.0f * thighLen * dist);
            cosHipOffset = glm::clamp(cosHipOffset, -1.0f, 1.0f);
            float hipOffset = std::acos(cosHipOffset);

            float thighAngle = baseAngle + hipOffset;
            outKneePos = hipPos + glm::vec2(std::sin(thighAngle) * thighLen, -std::cos(thighAngle) * thighLen);

            glm::vec2 shinVec = footTarget - outKneePos;
            float calfAngle = std::atan2(shinVec.x, -shinVec.y);

            outThighAngleDeg = glm::degrees(thighAngle);
            outCalfAngleDeg = glm::degrees(calfAngle);
        }
    }

    void Fighter::Initialize(
        const std::string& name,
        CharacterArchetype archetype,
        const glm::vec3& startPos,
        int facingDir,
        const glm::vec3& rimColor,
        const glm::vec3& energyColor)
    {
        m_Name = name;
        m_Archetype = archetype;
        m_Position = startPos;
        m_GroundY = startPos.y;
        m_Facing = (facingDir >= 0) ? 1 : -1;
        m_RimColor = rimColor;
        m_EnergyColor = energyColor;
        m_MaxHealth = (archetype == CharacterArchetype::Arjuna) ? 110.0f : 100.0f;
        m_Health = m_MaxHealth;
        m_AstraEnergy = 50.0f;
        m_StrikeRadius = 1.25f;
        m_State = FighterState::Idle;
        m_StateTimer = 0.0f;
        m_BlockTimer = 0.0f;
        m_VelocityX = 0.0f;
        m_VelocityY = 0.0f;
        m_ComboStep = 0;
        m_ComboQueued = false;
        m_LandedDustPending = false;
        m_HasSlamTriggered = false;
        m_WeaponSheathed = false;

        m_HasWeapon = true;
        m_DroppedWeaponPos = startPos;
        m_DroppedWeaponVel = glm::vec3(0.0f);
        m_DroppedWeaponRot = 0.0f;
        m_DroppedWeaponSpin = 0.0f;

        m_WrathUsedThisRound = false;
        m_WrathActive = false;
        m_WrathTimer = 0.0f;
        m_KavachaGlow = 0.0f;
        m_FirstDefeatEvent = false;
        m_SuryaExpiredEvent = false;

        m_StrikeActive = false;
        m_HasHitThisAttack = false;
        m_HitFlashTimer = 0.0f;
        m_EchoTimer = 0.0f;
        m_TrailSamples.clear();
        m_CurrentPose = GetTargetPose(0.0f);
    }

    void Fighter::EquipWeapon(const Mesh* weaponMesh, float bladeLength, float strikeReach)
    {
        m_WeaponMesh = weaponMesh;
        m_BladeLength = bladeLength;
        m_StrikeReach = strikeReach;
    }

    float Fighter::GetSuryaAscensionProgress() const
    {
        if (m_State != FighterState::SuryaAwakening) return 0.0f;
        return glm::clamp(m_StateTimer / kAwakeningDuration, 0.0f, 1.0f);
    }

    bool Fighter::ConsumeFirstDefeat()
    {
        if (m_FirstDefeatEvent)
        {
            m_FirstDefeatEvent = false;
            return true;
        }
        return false;
    }

    bool Fighter::ConsumeSuryaExpired()
    {
        if (m_SuryaExpiredEvent)
        {
            m_SuryaExpiredEvent = false;
            return true;
        }
        return false;
    }

    void Fighter::DropWeapon(float knockbackDir)
    {
        if (!m_HasWeapon) return;
        m_HasWeapon = false;
        m_WeaponSheathed = false;
        m_DroppedWeaponPos = m_LatestHiltWorld;
        m_DroppedWeaponPos.z = 0.04f;
        m_DroppedWeaponVel = glm::vec3(knockbackDir * 2.4f, 4.2f, 0.0f);
        m_DroppedWeaponRot = 25.0f;
        m_DroppedWeaponSpin = -knockbackDir * 420.0f;
        m_TrailSamples.clear();
    }

    bool Fighter::TryPickupWeapon()
    {
        if (m_HasWeapon) return false;
        if (!CanActGrounded()) return false;
        if (std::abs(m_Position.x - m_DroppedWeaponPos.x) > 0.95f) return false;

        m_State = FighterState::PickingUp;
        m_StateTimer = 0.0f;
        m_VelocityX = 0.0f;
        m_StrikeActive = false;
        return true;
    }

    void Fighter::ForceUnsheatheIdle()
    {
        m_WeaponSheathed = false;
        m_State = FighterState::Idle;
        m_StateTimer = 0.0f;
        m_VelocityX = 0.0f;
    }

    void Fighter::TriggerSuryaAscension()
    {
        m_State = FighterState::SuryaAwakening;
        m_StateTimer = 0.0f;
        m_VelocityX = 0.0f;
        m_VelocityY = 0.0f;
        m_Health = m_MaxHealth;
        m_TrailSamples.clear();
    }

    void Fighter::TriggerKneelDefeat()
    {
        m_State = FighterState::KneelDefeat;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_VelocityX = 0.0f;
        m_VelocityY = 0.0f;
        m_Position.y = m_GroundY;
        m_TrailSamples.clear();
    }

    void Fighter::TriggerExecuteFinisher()
    {
        m_HasWeapon = true;
        m_WeaponSheathed = false;
        m_State = FighterState::ExecuteFinisher;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_VelocityX = 0.0f;
        m_TrailSamples.clear();
    }

    bool Fighter::CanActGrounded() const
    {
        return (m_State == FighterState::Idle ||
                m_State == FighterState::MoveForward ||
                m_State == FighterState::MoveBackward ||
                m_State == FighterState::Crouch);
    }

    bool Fighter::IsInvulnerable() const
    {
        if (m_State == FighterState::Defeated || m_State == FighterState::Victory ||
            m_State == FighterState::SuryaAwakening || m_State == FighterState::KneelDefeat ||
            m_State == FighterState::ExecuteFinisher)
            return true;
        if (m_State == FighterState::Backflip && m_StateTimer >= 0.05f && m_StateTimer <= 0.42f)
            return true;
        if (m_State == FighterState::Knockdown && m_StateTimer >= 0.20f)
            return true;
        return false;
    }

    bool Fighter::IsAttacking() const
    {
        return (m_State == FighterState::SlashCombo ||
                m_State == FighterState::LowSlash ||
                m_State == FighterState::AirSlash ||
                m_State == FighterState::KickCombo ||
                m_State == FighterState::LowSweep ||
                m_State == FighterState::JumpKick ||
                m_State == FighterState::FrontFlipSlam ||
                m_State == FighterState::AstralDash);
    }

    void Fighter::SpawnEcho()
    {
        m_EchoOriginPos = m_Position;
        m_EchoPose = m_CurrentPose;
        m_EchoTimer = 0.42f;
    }

    void Fighter::Move(float direction, float deltaTime)
    {
        if (m_State == FighterState::Jump)
        {
            m_Position.x += direction * 2.2f * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -kArenaHalfWidth, kArenaHalfWidth);
            return;
        }

        if (!CanActGrounded() || m_State == FighterState::Crouch)
        {
            return;
        }

        if (std::abs(direction) > 0.01f)
        {
            float baseSpeed = (m_Archetype == CharacterArchetype::Arjuna) ? 4.05f : 3.55f;
            float moveSpeed = m_WrathActive ? (baseSpeed * 1.45f) : baseSpeed;
            m_Position.x += direction * moveSpeed * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -kArenaHalfWidth, kArenaHalfWidth);

            bool movingTowardEnemy = (direction * static_cast<float>(m_Facing)) > 0.0f;
            m_State = movingTowardEnemy ? FighterState::MoveForward : FighterState::MoveBackward;
        }
        else if (m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_State = FighterState::Idle;
        }
    }

    void Fighter::SetCrouching(bool crouching)
    {
        if (crouching && (m_State == FighterState::Idle || m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward))
        {
            m_State = FighterState::Crouch;
        }
        else if (!crouching && m_State == FighterState::Crouch)
        {
            m_State = FighterState::Idle;
        }
    }

    void Fighter::TriggerJump(float moveDir)
    {
        if (!CanActGrounded()) return;

        m_State = FighterState::Jump;
        m_StateTimer = 0.0f;
        m_VelocityY = 7.4f;
        m_VelocityX = moveDir * 4.0f;
        m_LandedDustPending = true;
    }

    void Fighter::TriggerBackflip()
    {
        if (!CanActGrounded() && m_State != FighterState::Block) return;

        SpawnEcho();
        m_State = FighterState::Backflip;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_VelocityY = 7.0f;
        m_VelocityX = -static_cast<float>(m_Facing) * 6.0f;
        m_LandedDustPending = true;
    }

    void Fighter::TriggerFrontFlipSlam()
    {
        if (!CanActGrounded()) return;

        SpawnEcho();
        m_State = FighterState::FrontFlipSlam;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_HasHitThisAttack = false;
        m_HasSlamTriggered = false;
        m_VelocityY = 7.8f;
        m_VelocityX = static_cast<float>(m_Facing) * (m_WrathActive ? 6.8f : 5.6f);
        m_LandedDustPending = true;
    }

    void Fighter::TriggerPunch(bool holdingDown)
    {
        if (m_State == FighterState::Jump)
        {
            m_State = FighterState::AirSlash;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityY = std::min(m_VelocityY, 1.5f);
            return;
        }

        if (CanActGrounded())
        {
            if (holdingDown || m_State == FighterState::Crouch)
            {
                if (!m_HasWeapon && TryPickupWeapon()) return;

                m_State = FighterState::LowSlash;
                m_StateTimer = 0.0f;
                m_StrikeActive = false;
                m_HasHitThisAttack = false;
                m_VelocityX = static_cast<float>(m_Facing) * 3.0f;
                return;
            }

            m_State = FighterState::SlashCombo;
            m_ComboStep = 1;
            m_ComboQueued = false;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityX = static_cast<float>(m_Facing) * (m_WrathActive ? 3.6f : 2.5f);
        }
        else if (m_State == FighterState::SlashCombo && m_ComboStep < 3 && m_StateTimer > 0.14f)
        {
            m_ComboQueued = true;
        }
    }

    void Fighter::TriggerKick(bool holdingDown)
    {
        if (m_State == FighterState::Jump)
        {
            m_State = FighterState::JumpKick;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityX = static_cast<float>(m_Facing) * 5.8f;
            return;
        }

        if (CanActGrounded())
        {
            if (holdingDown || m_State == FighterState::Crouch)
            {
                m_State = FighterState::LowSweep;
                m_StateTimer = 0.0f;
                m_StrikeActive = false;
                m_HasHitThisAttack = false;
                m_VelocityX = static_cast<float>(m_Facing) * (m_WrathActive ? 4.2f : 3.2f);
                return;
            }

            m_State = FighterState::KickCombo;
            m_ComboStep = 1;
            m_ComboQueued = false;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityX = static_cast<float>(m_Facing) * (m_WrathActive ? 3.0f : 2.2f);
        }
        else if (m_State == FighterState::KickCombo && m_ComboStep < 2 && m_StateTimer > 0.15f)
        {
            m_ComboQueued = true;
        }
    }

    void Fighter::TriggerAstralDash()
    {
        if (m_AstraEnergy < 50.0f) return;
        if (!CanActGrounded()) return;

        m_AstraEnergy -= 50.0f;
        SpawnEcho();
        m_State = FighterState::AstralDash;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_HasHitThisAttack = false;
    }

    void Fighter::TriggerVictory()
    {
        m_State = FighterState::Victory;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_ComboStep = 0;
        m_ComboQueued = false;
        m_WeaponSheathed = false;
        m_VelocityX = 0.0f;
        m_TrailSamples.clear();
    }

    void Fighter::SetBlocking(bool blocking)
    {
        if (!CanActGrounded() && m_State != FighterState::Block)
        {
            return;
        }

        if (blocking)
        {
            if (m_State != FighterState::Block)
            {
                m_State = FighterState::Block;
                m_BlockTimer = 0.0f;
            }
        }
        else if (m_State == FighterState::Block)
        {
            m_State = FighterState::Idle;
            m_BlockTimer = 0.0f;
        }
    }

    void Fighter::GainEnergy(float amount)
    {
        m_AstraEnergy = glm::clamp(m_AstraEnergy + amount, 0.0f, m_MaxAstra);
    }

    HitOutcome Fighter::TakeHit(const StrikeInfo& strike, float knockbackDir, int attackerComboCount)
    {
        if (IsInvulnerable()) return HitOutcome::None;

        if (m_WrathActive)
        {
            m_HitFlashTimer = 0.05f;
            return HitOutcome::Blocked;
        }

        if (strike.IsHigh && (m_State == FighterState::Crouch || m_State == FighterState::LowSweep || m_State == FighterState::LowSlash))
        {
            return HitOutcome::None;
        }

        if (strike.IsLow && IsAirborne())
        {
            return HitOutcome::None;
        }

        if (m_State == FighterState::Block)
        {
            if (m_BlockTimer <= 0.18f)
            {
                m_HitFlashTimer = 0.10f;
                m_VelocityX = knockbackDir * 1.4f;
                GainEnergy(28.0f);
                return HitOutcome::Parried;
            }

            float chipDamage = (m_Archetype == CharacterArchetype::RivalWarrior) ? (strike.Damage * 0.55f * 0.18f) : (strike.Damage * 0.18f);
            m_Health = std::max(0.0f, m_Health - chipDamage);
            m_VelocityX = knockbackDir * (strike.Knockback * 0.55f);
            m_HitFlashTimer = 0.08f;
            GainEnergy(10.0f);
            return HitOutcome::Blocked;
        }

        float effectiveDamage = (m_Archetype == CharacterArchetype::RivalWarrior) ? (strike.Damage * 0.55f) : strike.Damage;
        m_Health = std::max(0.0f, m_Health - effectiveDamage);
        m_ComboStep = 0;
        m_ComboQueued = false;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_HitFlashTimer = strike.IsHeavy ? 0.18f : 0.12f;
        GainEnergy(14.0f);

        if (m_HasWeapon && (attackerComboCount >= 3 || (strike.CausesKnockdown && strike.IsHeavy)))
        {
            DropWeapon(knockbackDir);
        }

        if (m_Health <= 0.0f)
        {
            DropWeapon(knockbackDir);
            m_State = FighterState::Defeated;
            m_VelocityX = knockbackDir * 1.85f;
            m_VelocityY = 0.0f;
            m_TrailSamples.clear();

            if (m_Archetype == CharacterArchetype::RivalWarrior && !m_WrathUsedThisRound)
            {
                m_WrathUsedThisRound = true;
                m_FirstDefeatEvent = true;
            }
        }
        else if (strike.CausesKnockdown)
        {
            m_State = FighterState::Knockdown;
            m_VelocityX = knockbackDir * 5.5f;
            m_VelocityY = 3.8f;
        }
        else
        {
            m_State = FighterState::HitStun;
            m_VelocityX = knockbackDir * strike.Knockback;
        }

        return HitOutcome::Hit;
    }

    void Fighter::ApplyParryStagger(float knockbackDir)
    {
        if (m_WrathActive) return;
        m_State = FighterState::HitStun;
        m_StateTimer = -0.18f;
        m_ComboStep = 0;
        m_ComboQueued = false;
        m_StrikeActive = false;
        m_VelocityX = knockbackDir * 5.0f;
        m_HitFlashTimer = 0.16f;
    }

    bool Fighter::ConsumeLandingDust(glm::vec3& outPos)
    {
        if (!m_LandedDustPending) return false;
        m_LandedDustPending = false;
        outPos = glm::vec3(m_Position.x, m_GroundY + 0.04f, 0.05f);
        return true;
    }

    StrikeInfo Fighter::GetStrikeInfo() const
    {
        StrikeInfo info{};
        float dir = static_cast<float>(m_Facing);
        float dmgMult = m_WrathActive ? 1.45f : 1.0f;
        float unarmedDmg = m_HasWeapon ? 1.0f : 0.55f;
        float unarmedReach = m_HasWeapon ? 1.0f : 0.72f;

        switch (m_State)
        {
        case FighterState::SlashCombo:
            info.WorldPos = m_Position + glm::vec3(dir * (m_ComboStep == 3 ? 1.42f : 1.25f) * unarmedReach, 1.05f, 0.0f);
            info.Radius = ((m_ComboStep == 3) ? 1.38f : 1.25f) * (m_HasWeapon ? 1.0f : 0.80f);
            info.Damage = ((m_ComboStep == 3) ? 19.0f : (m_ComboStep == 2 ? 12.0f : 10.0f)) * dmgMult * unarmedDmg;
            info.Knockback = (m_ComboStep == 3) ? 6.4f : 3.6f;
            info.CausesKnockdown = (m_ComboStep == 3) && m_HasWeapon;
            info.IsHeavy = (m_ComboStep == 3);
            break;

        case FighterState::LowSlash:
            info.WorldPos = m_Position + glm::vec3(dir * 1.25f * unarmedReach, 0.45f, 0.0f);
            info.Radius = 1.22f * (m_HasWeapon ? 1.0f : 0.80f);
            info.Damage = 11.0f * dmgMult * unarmedDmg;
            info.Knockback = 3.2f;
            info.IsLow = true;
            break;

        case FighterState::AirSlash:
            info.WorldPos = m_Position + glm::vec3(dir * 1.15f * unarmedReach, 0.85f, 0.0f);
            info.Radius = 1.30f * (m_HasWeapon ? 1.0f : 0.80f);
            info.Damage = 14.0f * dmgMult * unarmedDmg;
            info.Knockback = 4.2f;
            break;

        case FighterState::KickCombo:
            info.WorldPos = m_Position + glm::vec3(dir * 1.25f, m_ComboStep == 2 ? 1.20f : 0.90f, 0.0f);
            info.Radius = 1.24f;
            info.Damage = ((m_ComboStep == 2) ? 16.0f : 10.0f) * dmgMult;
            info.Knockback = (m_ComboStep == 2) ? 5.6f : 3.8f;
            info.IsHigh = (m_ComboStep == 2);
            info.IsHeavy = (m_ComboStep == 2);
            break;

        case FighterState::LowSweep:
            info.WorldPos = m_Position + glm::vec3(dir * 1.15f, 0.25f, 0.0f);
            info.Radius = 1.20f;
            info.Damage = 12.0f * dmgMult;
            info.Knockback = 3.6f;
            info.CausesKnockdown = true;
            info.IsLow = true;
            info.IsHeavy = true;
            break;

        case FighterState::JumpKick:
            info.WorldPos = m_Position + glm::vec3(dir * 1.10f, 0.72f, 0.0f);
            info.Radius = 1.26f;
            info.Damage = 15.0f * dmgMult;
            info.Knockback = 5.4f;
            info.IsHeavy = true;
            break;

        case FighterState::FrontFlipSlam:
            info.WorldPos = m_Position + glm::vec3(dir * 1.28f * unarmedReach, 0.80f, 0.0f);
            info.Radius = 1.48f * (m_HasWeapon ? 1.0f : 0.85f);
            info.Damage = 24.0f * dmgMult * unarmedDmg;
            info.Knockback = 6.8f;
            info.CausesKnockdown = true;
            info.IsHeavy = true;
            break;

        case FighterState::AstralDash:
            info.WorldPos = m_Position + glm::vec3(dir * 1.35f, 1.05f, 0.0f);
            info.Radius = 1.45f;
            info.Damage = 26.0f * unarmedDmg;
            info.Knockback = 7.0f;
            info.CausesKnockdown = true;
            info.IsHeavy = true;
            break;

        default:
            break;
        }

        return info;
    }

    void Fighter::Update(float deltaTime, float timeSeconds, float opponentX)
    {
        if (m_HitFlashTimer > 0.0f) m_HitFlashTimer = std::max(0.0f, m_HitFlashTimer - deltaTime);
        if (m_EchoTimer > 0.0f) m_EchoTimer = std::max(0.0f, m_EchoTimer - deltaTime);
        if (m_State == FighterState::Block) m_BlockTimer += deltaTime;

        if (!m_HasWeapon)
        {
            if (m_State == FighterState::SuryaAwakening)
            {
                m_DroppedWeaponPos = glm::mix(m_DroppedWeaponPos, m_LatestHiltWorld, 1.0f - std::exp(-3.5f * deltaTime));
                m_DroppedWeaponRot = glm::mix(m_DroppedWeaponRot, 0.0f, 1.0f - std::exp(-4.0f * deltaTime));
                if (m_StateTimer >= 3.2f) m_HasWeapon = true;
            }
            else if (m_DroppedWeaponPos.y > m_GroundY + 0.06f || m_DroppedWeaponVel.y > 0.0f)
            {
                m_DroppedWeaponVel.y -= 18.0f * deltaTime;
                m_DroppedWeaponPos += m_DroppedWeaponVel * deltaTime;
                m_DroppedWeaponRot += m_DroppedWeaponSpin * deltaTime;

                if (m_DroppedWeaponPos.y <= m_GroundY + 0.06f)
                {
                    m_DroppedWeaponPos.y = m_GroundY + 0.06f;
                    m_DroppedWeaponVel.x *= 0.45f;
                    m_DroppedWeaponVel.y = (std::abs(m_DroppedWeaponVel.y) > 1.8f) ? (-m_DroppedWeaponVel.y * 0.28f) : 0.0f;
                    m_DroppedWeaponSpin *= 0.35f;
                }
            }
            else
            {
                m_DroppedWeaponPos.y = m_GroundY + 0.06f;
                m_DroppedWeaponVel = glm::vec3(0.0f);
                m_DroppedWeaponRot = glm::mix(m_DroppedWeaponRot, 88.0f, 1.0f - std::exp(-10.0f * deltaTime));
            }
            m_DroppedWeaponPos.x = glm::clamp(m_DroppedWeaponPos.x, -kArenaHalfWidth + 0.3f, kArenaHalfWidth - 0.3f);
        }

        if (m_WrathActive)
        {
            m_WrathTimer -= deltaTime;
            m_Health = m_MaxHealth * glm::clamp(m_WrathTimer / m_WrathDuration, 0.0f, 1.0f);
            m_KavachaGlow = 1.0f;
            if (m_WrathTimer <= 0.0f)
            {
                m_WrathActive = false;
                m_KavachaGlow = 0.0f;
                m_SuryaExpiredEvent = true;
                m_Health = 0.0f;
                DropWeapon(-static_cast<float>(m_Facing));
                m_State = FighterState::Defeated;
                m_StateTimer = 0.0f;
            }
        }

        for (auto& sample : m_TrailSamples) sample.Life -= deltaTime;
        while (!m_TrailSamples.empty() && m_TrailSamples.front().Life <= 0.0f) m_TrailSamples.pop_front();

        if (std::abs(m_VelocityX) > 0.01f)
        {
            m_Position.x += m_VelocityX * deltaTime;
            float drag = IsAirborne() ? 0.35f : 0.0006f;
            m_VelocityX *= std::pow(drag, deltaTime);
        }

        if (m_Position.x < -kArenaHalfWidth)
        {
            m_Position.x = -kArenaHalfWidth;
            if (m_VelocityX < 0.0f) m_VelocityX = 0.0f;
        }
        else if (m_Position.x > kArenaHalfWidth)
        {
            m_Position.x = kArenaHalfWidth;
            if (m_VelocityX > 0.0f) m_VelocityX = 0.0f;
        }

        bool wasAirborne = IsAirborne();
        if (m_State != FighterState::SuryaAwakening && (IsAirborne() || m_VelocityY > 0.0f))
        {
            m_VelocityY -= 22.0f * deltaTime;
            m_Position.y += m_VelocityY * deltaTime;
            if (m_Position.y <= m_GroundY)
            {
                m_Position.y = m_GroundY;
                m_VelocityY = 0.0f;
                if (wasAirborne) m_LandedDustPending = true;
            }
        }

        if (!IsAttacking() && m_State != FighterState::Backflip &&
            m_State != FighterState::Knockdown && m_State != FighterState::Defeated &&
            m_State != FighterState::Victory && m_State != FighterState::SuryaAwakening &&
            m_State != FighterState::PickingUp && m_State != FighterState::KneelDefeat &&
            m_State != FighterState::ExecuteFinisher)
        {
            float dx = opponentX - m_Position.x;
            if (std::abs(dx) > 0.08f)
            {
                m_Facing = (dx > 0.0f) ? 1 : -1;
            }
        }

        float prevTimer = m_StateTimer;
        m_StateTimer += deltaTime;

        if (m_State == FighterState::SuryaAwakening)
        {
            m_StrikeActive = false;
            float prog = glm::clamp(m_StateTimer / kAwakeningDuration, 0.0f, 1.0f);
            m_KavachaGlow = glm::clamp((prog - 0.15f) / 0.65f, 0.0f, 1.0f);

            if (m_StateTimer < 3.60f)
            {
                float lift = std::sin(glm::clamp(m_StateTimer / 2.60f, 0.0f, 1.0f) * 1.5708f);
                float hover = std::sin(timeSeconds * 3.5f) * 0.06f;
                m_Position.y = m_GroundY + lift * 1.55f + hover * lift;
            }
            else
            {
                float descendT = glm::clamp((m_StateTimer - 3.60f) / (kAwakeningDuration - 3.60f), 0.0f, 1.0f);
                float smoothDesc = descendT * descendT * (3.0f - 2.0f * descendT);
                m_Position.y = glm::mix(m_GroundY + 1.55f, m_GroundY, smoothDesc);
            }

            if (m_StateTimer >= kAwakeningDuration)
            {
                m_Position.y = m_GroundY;
                m_LandedDustPending = true;
                m_HasWeapon = true;
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
                m_WrathActive = true;
                m_WrathTimer = m_WrathDuration;
                m_KavachaGlow = 1.0f;
            }
        }
        else if (m_State == FighterState::PickingUp)
        {
            m_StrikeActive = false;
            if (m_StateTimer >= 0.30f && !m_HasWeapon)
            {
                m_HasWeapon = true;
            }
            if (m_StateTimer >= 0.44f)
            {
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
            }
        }
        else if (m_State == FighterState::Defeated)
        {
            m_StrikeActive = false;
            if (prevTimer < 1.05f && m_StateTimer >= 1.05f)
            {
                m_LandedDustPending = true;
            }
        }
        else if (m_State == FighterState::Victory)
        {
            m_StrikeActive = false;
            if (m_StateTimer >= 2.20f)
            {
                m_WeaponSheathed = true;
            }
        }
        else if (m_State == FighterState::Jump)
        {
            m_StrikeActive = false;
            if (!IsAirborne() && m_StateTimer > 0.08f)
            {
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
            }
        }
        else if (m_State == FighterState::Backflip)
        {
            m_StrikeActive = false;
            if (!IsAirborne() && m_StateTimer > 0.14f)
            {
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
                m_CurrentPose.BodySpinZ = 0.0f;
            }
        }
        else if (m_State == FighterState::FrontFlipSlam)
        {
            m_StrikeActive = (m_StateTimer >= 0.34f && m_StateTimer <= 0.62f);
            if (!IsAirborne() && m_StateTimer > 0.22f && !m_HasSlamTriggered)
            {
                m_HasSlamTriggered = true;
                m_LandedDustPending = true;
            }
            if (m_StateTimer >= 0.74f && !IsAirborne())
            {
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
                m_StrikeActive = false;
                m_CurrentPose.BodySpinZ = 0.0f;
            }
        }
        else if (m_State == FighterState::SlashCombo)
        {
            m_StrikeActive = (m_StateTimer >= 0.10f && m_StateTimer <= 0.27f);
            if (m_StateTimer >= 0.28f && m_ComboQueued)
            {
                m_ComboStep++;
                m_ComboQueued = false;
                m_StateTimer = 0.0f;
                m_HasHitThisAttack = false;
                if (m_ComboStep == 3) SpawnEcho();
                m_VelocityX = static_cast<float>(m_Facing) * (m_ComboStep == 3 ? 6.0f : 2.8f);
            }
            else if (m_StateTimer >= (m_ComboStep == 3 ? 0.52f : 0.42f))
            {
                m_State = FighterState::Idle;
                m_ComboStep = 0;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::LowSlash)
        {
            m_StrikeActive = (m_StateTimer >= 0.09f && m_StateTimer <= 0.25f);
            if (m_StateTimer >= 0.40f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::AirSlash)
        {
            m_StrikeActive = (m_StateTimer >= 0.08f && m_StateTimer <= 0.30f);
            if (!IsAirborne() && m_StateTimer > 0.10f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::KickCombo)
        {
            m_StrikeActive = (m_StateTimer >= 0.11f && m_StateTimer <= 0.29f);
            if (m_StateTimer >= 0.30f && m_ComboQueued)
            {
                m_ComboStep = 2;
                m_ComboQueued = false;
                m_StateTimer = 0.0f;
                m_HasHitThisAttack = false;
                m_VelocityX = static_cast<float>(m_Facing) * 3.2f;
            }
            else if (m_StateTimer >= (m_ComboStep == 2 ? 0.50f : 0.40f))
            {
                m_State = FighterState::Idle;
                m_ComboStep = 0;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::LowSweep)
        {
            m_StrikeActive = (m_StateTimer >= 0.12f && m_StateTimer <= 0.30f);
            if (m_StateTimer >= 0.48f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::JumpKick)
        {
            m_StrikeActive = (m_StateTimer >= 0.08f && m_StateTimer <= 0.34f);
            if (!IsAirborne() && m_StateTimer > 0.10f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::AstralDash)
        {
            if (prevTimer < 0.07f && m_StateTimer >= 0.07f)
            {
                m_VelocityX = static_cast<float>(m_Facing) * 12.0f;
            }
            m_StrikeActive = (m_StateTimer >= 0.08f && m_StateTimer <= 0.34f);
            if (m_StateTimer >= 0.50f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::HitStun)
        {
            m_StrikeActive = false;
            if (m_StateTimer >= 0.28f) m_State = FighterState::Idle;
        }
        else if (m_State == FighterState::Knockdown)
        {
            m_StrikeActive = false;
            if (m_Health > 0.0f && m_StateTimer >= 0.92f && !IsAirborne())
            {
                m_State = FighterState::Idle;
                m_StateTimer = 0.0f;
            }
        }
        else
        {
            m_StrikeActive = false;
        }

        FighterPose target = GetTargetPose(timeSeconds);
        float blendRate = 16.0f;
        if (IsAttacking() || m_State == FighterState::Backflip || m_State == FighterState::ExecuteFinisher) blendRate = 28.0f;
        else if (m_State == FighterState::Defeated || m_State == FighterState::KneelDefeat)                  blendRate = 5.5f;
        else if (m_State == FighterState::Victory)                                                           blendRate = 9.0f;
        else if (m_State == FighterState::SuryaAwakening)                                                    blendRate = 4.5f;

        float t = 1.0f - std::exp(-blendRate * deltaTime);
        m_CurrentPose = LerpPose(m_CurrentPose, target, t);

        if (m_State == FighterState::Backflip || m_State == FighterState::FrontFlipSlam)
        {
            m_CurrentPose.BodySpinZ = target.BodySpinZ;
        }

        ComputeSwordWorldPoints(m_CurrentPose, m_LatestHiltWorld, m_LatestTipWorld);

        bool emitTrail = m_HasWeapon &&
                         (m_State == FighterState::SlashCombo || m_State == FighterState::LowSlash ||
                          m_State == FighterState::AirSlash || m_State == FighterState::FrontFlipSlam ||
                          m_State == FighterState::AstralDash || m_State == FighterState::ExecuteFinisher ||
                          (m_State == FighterState::Victory && m_StateTimer >= 0.55f && m_StateTimer <= 1.55f));

        if (emitTrail && deltaTime > 0.0005f)
        {
            m_TrailSamples.push_back({ m_LatestHiltWorld, m_LatestTipWorld, 0.18f, 0.18f });
            if (m_TrailSamples.size() > 14) m_TrailSamples.pop_front();
        }
    }

    void Fighter::ComputeSwordWorldPoints(const FighterPose& pose, glm::vec3& outHilt, glm::vec3& outTip) const
    {
        glm::mat4 root = MakeCharacterRoot(m_Position, m_Facing, pose.BodySpinZ, pose.RootOffsetY);
        glm::mat4 pelvis = root * Make2DTransform(glm::vec2(0.0f, 0.86f + pose.HipOffsetY), 0.0f);
        glm::mat4 torso = pelvis * Make2DTransform(glm::vec2(0.0f, 0.04f), pose.TorsoLeanZ);
        glm::mat4 leadShoulder = torso * Make2DTransform(glm::vec2(0.11f, 0.45f), pose.LeadShoulderZ);
        glm::mat4 leadElbow = leadShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.LeadElbowZ);
        glm::mat4 handSocket = leadElbow * Make2DTransform(glm::vec2(0.0f, -0.28f), pose.WeaponPitchZ);

        outHilt = glm::vec3(handSocket * glm::vec4(0.0f, 0.05f, 0.0f, 1.0f));
        outTip = glm::vec3(handSocket * glm::vec4(0.0f, 0.05f + m_BladeLength, 0.0f, 1.0f));
    }

    void Fighter::DrawSilhouette(
        Shader& silShader,
        const ShadowAnatomyMeshes& anatomy,
        const CharacterSpriteSet* sprites) const
    {
        if (m_TrailSamples.size() >= 2 && anatomy.Box != nullptr)
        {
            silShader.SetFloat("uEmissiveMix", 1.0f);
            for (const auto& s : m_TrailSamples)
            {
                float alpha = glm::clamp(s.Life / s.MaxLife, 0.0f, 1.0f);
                glm::vec3 mid = (s.HiltWorld + s.TipWorld) * 0.5f;
                glm::vec3 diff = s.TipWorld - s.HiltWorld;
                float len = glm::length(diff);
                if (len < 0.01f) continue;

                float angleZ = glm::degrees(std::atan2(diff.y, diff.x)) - 90.0f;
                glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(mid.x, mid.y, 0.05f));
                m = glm::rotate(m, glm::radians(angleZ), glm::vec3(0.0f, 0.0f, 1.0f));
                m = glm::scale(m, glm::vec3(0.075f * alpha, len * 1.08f, 0.01f));

                glm::vec3 arcColor = m_WrathActive ? glm::vec3(1.0f, 0.82f, 0.22f) : glm::mix(m_EnergyColor, glm::vec3(1.0f, 0.98f, 0.92f), alpha * 0.85f);
                silShader.SetVec3("uEmissiveColor", arcColor);
                silShader.SetMat4("uModel", m);
                anatomy.Box->Draw();
            }
        }

        if (!m_HasWeapon)
        {
            bool isKarna = (m_Archetype == CharacterArchetype::RivalWarrior);
            glm::mat4 dropMat = glm::translate(glm::mat4(1.0f), m_DroppedWeaponPos);
            dropMat = glm::rotate(dropMat, glm::radians(m_DroppedWeaponRot), glm::vec3(0.0f, 0.0f, 1.0f));
            glm::vec3 ink(0.01f, 0.01f, 0.012f);

            silShader.SetVec3("uBodyColor", ink);
            silShader.SetFloat("uEmissiveMix", 0.0f);
            if (sprites && sprites->Weapon)
            {
                if (isKarna)
                    DrawTexturedLimb(sprites, sprites->Weapon, dropMat, -0.14f, 0.14f, -0.24f, m_BladeLength + 0.08f, ink, silShader);
                else
                    DrawTexturedLimb(sprites, sprites->Weapon, dropMat, -0.085f, 0.085f, -0.24f, m_BladeLength + 0.06f, ink, silShader);
            }
            else if (m_WeaponMesh != nullptr)
            {
                silShader.SetMat4("uModel", dropMat);
                m_WeaponMesh->Draw();
            }
        }

        if (m_EchoTimer > 0.0f)
        {
            RenderShadowRig(silShader, anatomy, sprites, m_EchoOriginPos, m_EchoPose, true);
        }

        RenderShadowRig(silShader, anatomy, sprites, m_Position, m_CurrentPose, false);
    }

    void Fighter::RenderShadowRig(
        Shader& silShader,
        const ShadowAnatomyMeshes& anatomy,
        const CharacterSpriteSet* sprites,
        const glm::vec3& rootPos,
        const FighterPose& pose,
        bool isGhostEcho) const
    {
        glm::vec3 bodyColor(0.01f, 0.01f, 0.012f);
        if (isGhostEcho)                 bodyColor = glm::vec3(0.16f, 0.11f, 0.08f);
        else if (m_HitFlashTimer > 0.0f) bodyColor = glm::vec3(0.98f, 0.90f, 0.72f);

        silShader.SetVec3("uBodyColor", bodyColor);
        silShader.SetFloat("uEmissiveMix", 0.0f);

        bool isKarna = (m_Archetype == CharacterArchetype::RivalWarrior);
        float bulk = isKarna ? 1.12f : 1.05f;

        glm::mat4 root = MakeCharacterRoot(rootPos, m_Facing, pose.BodySpinZ, pose.RootOffsetY);

        glm::vec2 hipCenter(0.0f, 0.86f + pose.HipOffsetY);
        const float thighLen = 0.42f;
        const float calfLen = 0.42f;

        auto drawLeg = [&](const glm::vec2& hipPos, const glm::vec2& footTarget, bool useIK, float manualHipDeg, float manualKneeDeg, float zOff)
        {
            glm::vec2 kneePos;
            float thighDeg = manualHipDeg;
            float calfDeg = manualHipDeg + manualKneeDeg;

            if (useIK)
            {
                Solve2BoneLegIK(hipPos, footTarget, thighLen, calfLen, kneePos, thighDeg, calfDeg);
            }
            else
            {
                float rad = glm::radians(thighDeg);
                kneePos = hipPos + glm::vec2(std::sin(rad) * thighLen, -std::cos(rad) * thighLen);
            }

            float radCalf = glm::radians(calfDeg);
            glm::vec2 anklePos = kneePos + glm::vec2(std::sin(radCalf) * calfLen, -std::cos(radCalf) * calfLen);

            silShader.SetMat4("uModel", root * Make2DTransform(hipPos, thighDeg, glm::vec2(bulk, 1.0f), zOff));
            anatomy.Thigh->Draw();

            silShader.SetMat4("uModel", root * Make2DTransform(kneePos, 0.0f, glm::vec2(0.072f * bulk), zOff));
            anatomy.JointCircle->Draw();

            silShader.SetMat4("uModel", root * Make2DTransform(kneePos, calfDeg, glm::vec2(bulk, 1.0f), zOff));
            anatomy.Calf->Draw();

            float footRot = useIK ? 0.0f : (calfDeg * 0.4f);
            glm::mat4 footMat = root * Make2DTransform(anklePos, footRot, glm::vec2(bulk, 1.0f), zOff);
            if (sprites && sprites->Foot)
            {
                DrawTexturedLimb(sprites, sprites->Foot, footMat, -0.08f, 0.25f, -0.03f, 0.14f, bodyColor, silShader);
            }
            else
            {
                silShader.SetMat4("uModel", footMat);
                anatomy.Foot->Draw();
            }
        };

        drawLeg(hipCenter + glm::vec2(-0.04f, -0.02f), pose.RearFootTarget, pose.UseFootIK, pose.RearHipZ, pose.RearKneeZ, -0.02f);

        glm::mat4 torsoMat = root * Make2DTransform(hipCenter + glm::vec2(0.0f, 0.04f), pose.TorsoLeanZ, glm::vec2(1.0f), 0.0f);

        glm::mat4 rearShoulder = torsoMat * Make2DTransform(glm::vec2(-0.11f * bulk, 0.45f), pose.RearShoulderZ, glm::vec2(1.0f), -0.03f);
        silShader.SetMat4("uModel", rearShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.076f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", rearShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.UpperArm->Draw();

        glm::mat4 rearElbow = rearShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.RearElbowZ);
        silShader.SetMat4("uModel", rearElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.056f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", rearElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.Forearm->Draw();

        drawLeg(hipCenter + glm::vec2(0.04f, -0.02f), pose.LeadFootTarget, pose.UseFootIK, pose.LeadHipZ, pose.LeadKneeZ, 0.01f);

        if (sprites && sprites->Coat)
        {
            glm::mat4 coatMat = torsoMat * Make2DTransform(glm::vec2(-0.02f, 0.05f), pose.ScarfTrailZ * 0.28f, glm::vec2(1.0f), 0.015f);
            if (isKarna)
                DrawTexturedLimb(sprites, sprites->Coat, coatMat, -0.88f, 0.42f, -0.68f, 0.10f, bodyColor, silShader);
            else
                DrawTexturedLimb(sprites, sprites->Coat, coatMat, -0.72f, 0.44f, -0.60f, 0.10f, bodyColor, silShader);
        }
        else if (isKarna)
        {
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(-0.04f, 0.02f), -42.0f + pose.ScarfTrailZ * 0.35f, glm::vec2(1.55f, 1.55f), -0.015f));
            anatomy.Dhoti->Draw();
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.02f, 0.00f), -22.0f + pose.ScarfTrailZ * 0.20f, glm::vec2(1.15f, 1.30f), 0.015f));
            anatomy.Dhoti->Draw();
        }
        else
        {
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.00f, 0.02f), -4.0f, glm::vec2(1.05f, 0.92f), 0.015f));
            anatomy.Dhoti->Draw();
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.02f, -0.04f), -10.0f, glm::vec2(0.45f, 1.05f), 0.018f));
            anatomy.Dhoti->Draw();
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(-0.08f, 0.00f), -58.0f + pose.ScarfTrailZ * 0.45f, glm::vec2(0.26f, 1.15f), -0.01f));
            anatomy.Dhoti->Draw();
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(-0.09f, -0.03f), -74.0f + pose.ScarfTrailZ * 0.55f, glm::vec2(0.22f, 0.95f), -0.012f));
            anatomy.Dhoti->Draw();
        }

        glm::vec3 torsoColor = bodyColor;
        if (isKarna && m_KavachaGlow > 0.01f && !isGhostEcho)
        {
            torsoColor = glm::mix(bodyColor, glm::vec3(0.98f, 0.78f, 0.16f), m_KavachaGlow);
        }

        if (sprites && sprites->Torso)
        {
            glm::mat4 torsoQuadMat = torsoMat * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(1.0f), 0.02f);
            DrawTexturedLimb(sprites, sprites->Torso, torsoQuadMat, isKarna ? -0.34f : -0.26f, isKarna ? 0.34f : 0.26f, -0.08f, isKarna ? 0.60f : 0.58f, torsoColor, silShader);
        }
        else
        {
            silShader.SetVec3("uBodyColor", torsoColor);
            silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.0f, 0.0f), 0.0f, glm::vec2(bulk, 1.0f), 0.02f));
            anatomy.Torso->Draw();
            silShader.SetVec3("uBodyColor", bodyColor);
        }

        glm::mat4 headMat = torsoMat * Make2DTransform(glm::vec2(0.02f, 0.51f), pose.HeadTiltZ, glm::vec2(1.0f), 0.025f);
        if (sprites && sprites->Head)
        {
            if (isKarna)
                DrawTexturedLimb(sprites, sprites->Head, headMat, -0.26f, 0.20f, -0.06f, 0.32f, bodyColor, silShader);
            else
                DrawTexturedLimb(sprites, sprites->Head, headMat, -0.22f, 0.20f, -0.06f, 0.32f, bodyColor, silShader);
        }
        else
        {
            silShader.SetMat4("uModel", headMat);
            anatomy.HeadProfile->Draw();
        }

        glm::mat4 leadShoulder = torsoMat * Make2DTransform(glm::vec2(0.11f * bulk, 0.45f), pose.LeadShoulderZ, glm::vec2(1.0f), 0.03f);
        silShader.SetMat4("uModel", leadShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.076f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", leadShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.UpperArm->Draw();

        glm::mat4 leadElbow = leadShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.LeadElbowZ);
        silShader.SetMat4("uModel", leadElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.056f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", leadElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.Forearm->Draw();

        if (m_HasWeapon)
        {
            glm::mat4 weaponSocket;
            if (m_WeaponSheathed && !isGhostEcho)
            {
                weaponSocket = torsoMat * Make2DTransform(glm::vec2(0.04f, 0.04f), 118.0f, glm::vec2(1.0f), 0.022f);
            }
            else
            {
                weaponSocket = leadElbow * Make2DTransform(glm::vec2(0.0f, -0.28f), pose.WeaponPitchZ, glm::vec2(1.0f), 0.035f);
            }

            if (sprites && sprites->Weapon)
            {
                if (isKarna)
                    DrawTexturedLimb(sprites, sprites->Weapon, weaponSocket, -0.14f, 0.14f, -0.24f, m_BladeLength + 0.08f, bodyColor, silShader);
                else
                    DrawTexturedLimb(sprites, sprites->Weapon, weaponSocket, -0.085f, 0.085f, -0.24f, m_BladeLength + 0.06f, bodyColor, silShader);
            }
            else if (m_WeaponMesh != nullptr)
            {
                silShader.SetMat4("uModel", weaponSocket);
                m_WeaponMesh->Draw();
            }
        }
    }

    FighterPose Fighter::GetTargetPose(float timeSeconds) const
    {
        float breathe = std::sin(timeSeconds * (m_WrathActive ? 7.2f : 4.2f));
        float sway = std::cos(timeSeconds * 2.1f);
        float velDrag = glm::clamp(-m_VelocityX * static_cast<float>(m_Facing) * 5.0f, -40.0f, 40.0f);
        FighterPose p{};
        p.UseFootIK = true;
        p.BodySpinZ = 0.0f;
        p.RootOffsetY = 0.0f;
        bool isKarna = (m_Archetype == CharacterArchetype::RivalWarrior);

        switch (m_State)
        {
        case FighterState::Idle:
            p.HipOffsetY = -0.22f + breathe * 0.018f;
            p.TorsoLeanZ = -21.0f + breathe * (m_WrathActive ? 4.0f : 2.2f);
            p.HeadTiltZ = 17.0f - breathe * 1.4f;
            p.LeadShoulderZ = m_HasWeapon ? (60.0f + breathe * 3.5f) : (48.0f + breathe * 4.0f);
            p.LeadElbowZ = m_HasWeapon ? (10.0f + sway * 3.0f) : (74.0f + sway * 4.0f);
            p.WeaponPitchZ = (isKarna ? -142.0f : -154.0f) + breathe * 2.5f;
            p.RearShoulderZ = m_HasWeapon ? (-38.0f - breathe * 4.5f) : (22.0f - breathe * 4.0f);
            p.RearElbowZ = m_HasWeapon ? (18.0f + breathe * 6.0f) : (82.0f + breathe * 5.0f);
            p.LeadFootTarget = glm::vec2(0.56f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.54f, 0.0f);
            p.ScarfTrailZ = -8.0f + breathe * 5.0f + velDrag;
            break;

        case FighterState::MoveForward:
        case FighterState::MoveBackward:
        {
            float phase = timeSeconds * (m_WrathActive ? 12.0f : 8.8f);
            float dir = (m_State == FighterState::MoveForward) ? 1.0f : -1.0f;
            float s = std::sin(phase) * dir;
            float c = std::cos(phase);

            float leadLift = std::max(0.0f, c) * 0.10f;
            float rearLift = std::max(0.0f, -c) * 0.10f;

            p.HipOffsetY = -0.18f - std::abs(s) * 0.022f;
            p.TorsoLeanZ = (m_State == FighterState::MoveForward) ? (-22.0f + s * 3.0f) : (-5.0f + s * 3.0f);
            p.HeadTiltZ = 14.0f;
            p.LeadShoulderZ = 56.0f + s * 11.0f;
            p.LeadElbowZ = m_HasWeapon ? (14.0f - s * 5.0f) : (68.0f - s * 6.0f);
            p.WeaponPitchZ = (isKarna ? -142.0f : -148.0f) - s * 4.0f;
            p.RearShoulderZ = -36.0f - s * 22.0f;
            p.RearElbowZ = 24.0f + std::max(0.0f, -s) * 26.0f;

            p.LeadFootTarget = glm::vec2(0.40f + s * 0.24f, leadLift);
            p.RearFootTarget = glm::vec2(-0.38f - s * 0.24f, rearLift);
            p.ScarfTrailZ = (m_State == FighterState::MoveForward) ? (-26.0f + s * 8.0f) : 14.0f;
            break;
        }

        case FighterState::PickingUp:
            p.HipOffsetY = -0.52f;
            p.TorsoLeanZ = -48.0f;
            p.HeadTiltZ = 24.0f;
            p.LeadShoulderZ = 24.0f;
            p.LeadElbowZ = 8.0f;
            p.RearShoulderZ = -45.0f;
            p.RearElbowZ = 32.0f;
            p.LeadFootTarget = glm::vec2(0.46f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.42f, 0.0f);
            p.ScarfTrailZ = -18.0f;
            break;

        case FighterState::Crouch:
            p.HipOffsetY = -0.44f + breathe * 0.01f;
            p.TorsoLeanZ = -36.0f;
            p.HeadTiltZ = 28.0f;
            p.LeadShoulderZ = 52.0f;
            p.LeadElbowZ = 28.0f;
            p.WeaponPitchZ = -132.0f;
            p.RearShoulderZ = -18.0f;
            p.RearElbowZ = 68.0f;
            p.LeadFootTarget = glm::vec2(0.54f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.46f, 0.0f);
            p.ScarfTrailZ = -18.0f;
            break;

        case FighterState::Jump:
        {
            bool rising = (m_VelocityY > 0.0f);
            p.UseFootIK = false;
            p.HipOffsetY = 0.02f;
            p.TorsoLeanZ = rising ? -18.0f : -8.0f;
            p.HeadTiltZ = 12.0f;
            p.LeadShoulderZ = rising ? 74.0f : 44.0f;
            p.LeadElbowZ = 34.0f;
            p.WeaponPitchZ = rising ? -130.0f : -155.0f;
            p.RearShoulderZ = rising ? 42.0f : -68.0f;
            p.RearElbowZ = rising ? 62.0f : 22.0f;
            p.LeadHipZ = rising ? 68.0f : 36.0f;
            p.LeadKneeZ = -88.0f;
            p.RearHipZ = rising ? -18.0f : 12.0f;
            p.RearKneeZ = -72.0f;
            p.ScarfTrailZ = rising ? -38.0f : 26.0f;
            break;
        }

        case FighterState::Backflip:
        {
            float progress = glm::clamp(m_StateTimer / 0.52f, 0.0f, 1.0f);
            p.UseFootIK = false;
            p.BodySpinZ = progress * 360.0f;
            bool tucked = (progress > 0.12f && progress < 0.80f);
            p.HipOffsetY = 0.0f;
            p.TorsoLeanZ = tucked ? -28.0f : 8.0f;
            p.HeadTiltZ = tucked ? -14.0f : 10.0f;
            p.LeadShoulderZ = tucked ? 46.0f : 28.0f;
            p.LeadElbowZ = tucked ? 82.0f : 20.0f;
            p.WeaponPitchZ = -135.0f;
            p.RearShoulderZ = tucked ? 55.0f : -58.0f;
            p.RearElbowZ = tucked ? 95.0f : 18.0f;
            p.LeadHipZ = tucked ? 96.0f : 26.0f;
            p.LeadKneeZ = tucked ? -115.0f : -28.0f;
            p.RearHipZ = tucked ? 78.0f : -22.0f;
            p.RearKneeZ = tucked ? -112.0f : -22.0f;
            p.ScarfTrailZ = 45.0f;
            break;
        }

        case FighterState::FrontFlipSlam:
        {
            float flipProg = glm::clamp(m_StateTimer / 0.44f, 0.0f, 1.0f);
            bool slamming = (m_StateTimer >= 0.40f);
            p.UseFootIK = slamming;
            p.BodySpinZ = -flipProg * 360.0f;

            if (!slamming)
            {
                p.HipOffsetY = 0.02f;
                p.TorsoLeanZ = -32.0f;
                p.HeadTiltZ = -10.0f;
                p.LeadShoulderZ = 158.0f;
                p.LeadElbowZ = 22.0f;
                p.WeaponPitchZ = -125.0f;
                p.RearShoulderZ = 88.0f;
                p.RearElbowZ = 52.0f;
                p.LeadHipZ = 88.0f;
                p.LeadKneeZ = -108.0f;
                p.RearHipZ = 62.0f;
                p.RearKneeZ = -102.0f;
                p.ScarfTrailZ = -58.0f;
            }
            else
            {
                p.HipOffsetY = -0.34f;
                p.TorsoLeanZ = -42.0f;
                p.HeadTiltZ = 26.0f;
                p.LeadShoulderZ = 26.0f;
                p.LeadElbowZ = 4.0f;
                p.WeaponPitchZ = -62.0f;
                p.RearShoulderZ = -102.0f;
                p.RearElbowZ = 16.0f;
                p.LeadFootTarget = glm::vec2(0.62f, 0.0f);
                p.RearFootTarget = glm::vec2(-0.54f, 0.0f);
                p.ScarfTrailZ = -65.0f;
            }
            break;
        }

        case FighterState::SlashCombo:
        {
            bool windup = (m_StateTimer < 0.10f);
            bool follow = (m_StateTimer > 0.26f);

            if (m_ComboStep == 1)
            {
                p.HipOffsetY = windup ? -0.10f : (follow ? -0.22f : -0.28f);
                p.TorsoLeanZ = windup ? 16.0f : (follow ? -22.0f : -34.0f);
                p.HeadTiltZ = windup ? -8.0f : 22.0f;
                p.LeadShoulderZ = windup ? 160.0f : (follow ? 48.0f : 32.0f);
                p.LeadElbowZ = windup ? 34.0f : 6.0f;
                p.WeaponPitchZ = windup ? -142.0f : -72.0f;
                p.RearShoulderZ = windup ? 66.0f : (follow ? -52.0f : -88.0f);
                p.RearElbowZ = windup ? 42.0f : (follow ? 36.0f : 14.0f);
            }
            else if (m_ComboStep == 2)
            {
                p.HipOffsetY = windup ? -0.30f : -0.10f;
                p.TorsoLeanZ = windup ? -26.0f : 14.0f;
                p.HeadTiltZ = windup ? 18.0f : -6.0f;
                p.LeadShoulderZ = windup ? -18.0f : (follow ? 122.0f : 146.0f);
                p.LeadElbowZ = 8.0f;
                p.WeaponPitchZ = windup ? -48.0f : -134.0f;
                p.RearShoulderZ = windup ? -72.0f : (follow ? 12.0f : 52.0f);
                p.RearElbowZ = windup ? 28.0f : 64.0f;
            }
            else
            {
                p.HipOffsetY = windup ? -0.16f : -0.32f;
                p.TorsoLeanZ = windup ? 14.0f : -38.0f;
                p.HeadTiltZ = windup ? -6.0f : 26.0f;
                p.LeadShoulderZ = windup ? 12.0f : 92.0f;
                p.LeadElbowZ = windup ? 112.0f : 2.0f;
                p.WeaponPitchZ = windup ? -115.0f : -90.0f;
                p.RearShoulderZ = windup ? 78.0f : -104.0f;
                p.RearElbowZ = windup ? 48.0f : 8.0f;
            }
            p.LeadFootTarget = glm::vec2(m_ComboStep == 3 ? 0.64f : 0.56f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.50f, 0.0f);
            p.ScarfTrailZ = -42.0f + velDrag;
            break;
        }

        case FighterState::LowSlash:
        {
            bool windup = (m_StateTimer < 0.09f);
            p.HipOffsetY = -0.44f;
            p.TorsoLeanZ = windup ? -10.0f : -42.0f;
            p.HeadTiltZ = 28.0f;
            p.LeadShoulderZ = windup ? -34.0f : 68.0f;
            p.LeadElbowZ = 10.0f;
            p.WeaponPitchZ = windup ? -65.0f : -105.0f;
            p.RearShoulderZ = windup ? 45.0f : -92.0f;
            p.RearElbowZ = windup ? 65.0f : 16.0f;
            p.LeadFootTarget = glm::vec2(0.62f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.54f, 0.0f);
            p.ScarfTrailZ = -45.0f;
            break;
        }

        case FighterState::AirSlash:
        {
            bool windup = (m_StateTimer < 0.08f);
            p.UseFootIK = false;
            p.HipOffsetY = 0.0f;
            p.TorsoLeanZ = windup ? 18.0f : -36.0f;
            p.HeadTiltZ = 18.0f;
            p.LeadShoulderZ = windup ? 156.0f : 28.0f;
            p.LeadElbowZ = 8.0f;
            p.WeaponPitchZ = windup ? -140.0f : -70.0f;
            p.RearShoulderZ = windup ? 68.0f : -96.0f;
            p.RearElbowZ = 20.0f;
            p.LeadHipZ = 56.0f;
            p.LeadKneeZ = -80.0f;
            p.RearHipZ = -22.0f;
            p.RearKneeZ = -65.0f;
            p.ScarfTrailZ = -48.0f;
            break;
        }

        case FighterState::KickCombo:
        {
            bool windup = (m_StateTimer < 0.11f);
            p.UseFootIK = false;
            if (m_ComboStep == 1)
            {
                p.HipOffsetY = -0.06f;
                p.TorsoLeanZ = windup ? -8.0f : 22.0f;
                p.HeadTiltZ = -8.0f;
                p.LeadShoulderZ = windup ? 58.0f : 16.0f;
                p.LeadElbowZ = 78.0f;
                p.WeaponPitchZ = -142.0f;
                p.RearShoulderZ = windup ? 48.0f : -74.0f;
                p.RearElbowZ = windup ? 72.0f : 18.0f;
                p.LeadHipZ = windup ? 82.0f : 92.0f;
                p.LeadKneeZ = windup ? -105.0f : -6.0f;
                p.RearHipZ = -10.0f;
                p.RearKneeZ = -12.0f;
            }
            else
            {
                p.HipOffsetY = -0.04f;
                p.TorsoLeanZ = windup ? 10.0f : 38.0f;
                p.HeadTiltZ = -16.0f;
                p.LeadShoulderZ = windup ? 52.0f : -12.0f;
                p.LeadElbowZ = 68.0f;
                p.WeaponPitchZ = -150.0f;
                p.RearShoulderZ = windup ? 56.0f : -98.0f;
                p.RearElbowZ = 14.0f;
                p.LeadHipZ = windup ? 65.0f : 122.0f;
                p.LeadKneeZ = windup ? -90.0f : -4.0f;
                p.RearHipZ = -14.0f;
                p.RearKneeZ = -8.0f;
            }
            p.ScarfTrailZ = 34.0f;
            break;
        }

        case FighterState::LowSweep:
        {
            bool windup = (m_StateTimer < 0.11f);
            p.UseFootIK = false;
            p.HipOffsetY = -0.52f;
            p.TorsoLeanZ = 36.0f;
            p.HeadTiltZ = -20.0f;
            p.LeadShoulderZ = 22.0f;
            p.LeadElbowZ = 72.0f;
            p.WeaponPitchZ = -158.0f;
            p.RearShoulderZ = -26.0f;
            p.RearElbowZ = 8.0f;
            p.LeadHipZ = windup ? 35.0f : 84.0f;
            p.LeadKneeZ = windup ? -95.0f : -4.0f;
            p.RearHipZ = -48.0f;
            p.RearKneeZ = -96.0f;
            p.ScarfTrailZ = 38.0f;
            break;
        }

        case FighterState::JumpKick:
            p.UseFootIK = false;
            p.HipOffsetY = 0.0f;
            p.TorsoLeanZ = 30.0f;
            p.HeadTiltZ = -14.0f;
            p.LeadShoulderZ = 14.0f;
            p.LeadElbowZ = 62.0f;
            p.WeaponPitchZ = -148.0f;
            p.RearShoulderZ = -88.0f;
            p.RearElbowZ = 16.0f;
            p.LeadHipZ = 96.0f;
            p.LeadKneeZ = -4.0f;
            p.RearHipZ = 38.0f;
            p.RearKneeZ = -110.0f;
            p.ScarfTrailZ = -42.0f;
            break;

        case FighterState::AstralDash:
            p.HipOffsetY = -0.26f;
            p.TorsoLeanZ = -40.0f;
            p.HeadTiltZ = 28.0f;
            p.LeadShoulderZ = 94.0f;
            p.LeadElbowZ = 2.0f;
            p.WeaponPitchZ = -90.0f;
            p.RearShoulderZ = -108.0f;
            p.RearElbowZ = 6.0f;
            p.LeadFootTarget = glm::vec2(0.62f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.54f, 0.0f);
            p.ScarfTrailZ = -62.0f;
            break;

        case FighterState::Block:
            p.HipOffsetY = -0.20f;
            p.TorsoLeanZ = 4.0f;
            p.HeadTiltZ = -4.0f;
            p.LeadShoulderZ = 72.0f;
            p.LeadElbowZ = 92.0f;
            p.WeaponPitchZ = -168.0f;
            p.RearShoulderZ = 56.0f;
            p.RearElbowZ = 88.0f;
            p.LeadFootTarget = glm::vec2(0.46f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.44f, 0.0f);
            p.ScarfTrailZ = 12.0f;
            break;

        case FighterState::HitStun:
            p.HipOffsetY = -0.14f;
            p.TorsoLeanZ = 34.0f;
            p.HeadTiltZ = 24.0f;
            p.LeadShoulderZ = 14.0f;
            p.LeadElbowZ = 28.0f;
            p.WeaponPitchZ = -125.0f;
            p.RearShoulderZ = -78.0f;
            p.RearElbowZ = 45.0f;
            p.LeadFootTarget = glm::vec2(0.38f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.46f, 0.0f);
            p.ScarfTrailZ = 38.0f;
            break;

        case FighterState::Knockdown:
        {
            bool gettingUp = (m_StateTimer > 0.64f);
            p.UseFootIK = false;
            if (!gettingUp)
            {
                p.BodySpinZ = 86.0f;
                p.RootOffsetY = -0.66f;
                p.HipOffsetY = -0.10f;
                p.TorsoLeanZ = 10.0f;
                p.HeadTiltZ = 14.0f;
                p.LeadShoulderZ = 40.0f;
                p.LeadElbowZ = 24.0f;
                p.WeaponPitchZ = -110.0f;
                p.RearShoulderZ = -65.0f;
                p.RearElbowZ = 32.0f;
                p.LeadHipZ = 22.0f;
                p.LeadKneeZ = -26.0f;
                p.RearHipZ = -6.0f;
                p.RearKneeZ = -18.0f;
                p.ScarfTrailZ = 25.0f;
            }
            else
            {
                p.BodySpinZ = 12.0f;
                p.RootOffsetY = 0.0f;
                p.HipOffsetY = -0.34f;
                p.TorsoLeanZ = -28.0f;
                p.LeadShoulderZ = 48.0f;
                p.LeadElbowZ = 30.0f;
                p.WeaponPitchZ = -145.0f;
                p.RearShoulderZ = -22.0f;
                p.RearElbowZ = 35.0f;
                p.LeadHipZ = 58.0f;
                p.LeadKneeZ = -78.0f;
                p.RearHipZ = -28.0f;
                p.RearKneeZ = -55.0f;
            }
            break;
        }

        case FighterState::SuryaAwakening:
            p.UseFootIK = false;
            p.BodySpinZ = 0.0f;
            p.RootOffsetY = 0.0f;
            p.HipOffsetY = 0.0f;
            p.TorsoLeanZ = 16.0f;
            p.HeadTiltZ = -24.0f;
            p.LeadShoulderZ = 48.0f;
            p.LeadElbowZ = 22.0f;
            p.WeaponPitchZ = -140.0f;
            p.RearShoulderZ = -56.0f;
            p.RearElbowZ = 18.0f;
            p.LeadHipZ = 18.0f;
            p.LeadKneeZ = -34.0f;
            p.RearHipZ = -14.0f;
            p.RearKneeZ = -26.0f;
            p.ScarfTrailZ = -24.0f + breathe * 8.0f;
            break;

        case FighterState::KneelDefeat:
            p.UseFootIK = false;
            p.BodySpinZ = 0.0f;
            p.RootOffsetY = -0.22f;
            p.HipOffsetY = -0.36f;
            p.TorsoLeanZ = -28.0f + breathe * 1.5f;
            p.HeadTiltZ = -36.0f;
            p.LeadShoulderZ = -18.0f;
            p.LeadElbowZ = 22.0f;
            p.RearShoulderZ = -26.0f;
            p.RearElbowZ = 18.0f;
            p.LeadHipZ = 56.0f;
            p.LeadKneeZ = -118.0f;
            p.RearHipZ = 34.0f;
            p.RearKneeZ = -122.0f;
            p.ScarfTrailZ = 10.0f;
            break;

        case FighterState::ExecuteFinisher:
        {
            bool windup = (m_StateTimer < 0.55f);
            p.UseFootIK = true;
            p.RootOffsetY = 0.0f;
            if (windup)
            {
                p.HipOffsetY = -0.10f;
                p.TorsoLeanZ = 14.0f;
                p.HeadTiltZ = -6.0f;
                p.LeadShoulderZ = 162.0f;
                p.LeadElbowZ = 18.0f;
                p.WeaponPitchZ = -152.0f;
                p.RearShoulderZ = 72.0f;
                p.RearElbowZ = 36.0f;
                p.LeadFootTarget = glm::vec2(0.46f, 0.0f);
                p.RearFootTarget = glm::vec2(-0.44f, 0.0f);
            }
            else
            {
                p.HipOffsetY = -0.34f;
                p.TorsoLeanZ = -40.0f;
                p.HeadTiltZ = 26.0f;
                p.LeadShoulderZ = 48.0f;
                p.LeadElbowZ = 4.0f;
                p.WeaponPitchZ = -58.0f;
                p.RearShoulderZ = -96.0f;
                p.RearElbowZ = 14.0f;
                p.LeadFootTarget = glm::vec2(0.68f, 0.0f);
                p.RearFootTarget = glm::vec2(-0.56f, 0.0f);
            }
            p.ScarfTrailZ = windup ? -12.0f : -58.0f;
            break;
        }

        case FighterState::Defeated:
        {
            p.UseFootIK = false;
            if (m_StateTimer < 0.45f)
            {
                p.BodySpinZ = 8.0f;
                p.RootOffsetY = -0.05f;
                p.HipOffsetY = -0.42f;
                p.TorsoLeanZ = -26.0f;
                p.HeadTiltZ = -34.0f;
                p.LeadShoulderZ = -6.0f;
                p.LeadElbowZ = 10.0f;
                p.WeaponPitchZ = -175.0f;
                p.RearShoulderZ = -14.0f;
                p.RearElbowZ = 12.0f;
                p.LeadHipZ = 58.0f;
                p.LeadKneeZ = -115.0f;
                p.RearHipZ = 28.0f;
                p.RearKneeZ = -118.0f;
                p.ScarfTrailZ = 16.0f;
            }
            else if (m_StateTimer < 1.05f)
            {
                p.BodySpinZ = 70.0f;
                p.RootOffsetY = -0.54f;
                p.HipOffsetY = -0.14f;
                p.TorsoLeanZ = 12.0f;
                p.HeadTiltZ = 20.0f;
                p.LeadShoulderZ = 24.0f;
                p.LeadElbowZ = 18.0f;
                p.WeaponPitchZ = -135.0f;
                p.RearShoulderZ = -42.0f;
                p.RearElbowZ = 22.0f;
                p.LeadHipZ = 18.0f;
                p.LeadKneeZ = -38.0f;
                p.RearHipZ = -6.0f;
                p.RearKneeZ = -24.0f;
                p.ScarfTrailZ = 28.0f;
            }
            else
            {
                p.BodySpinZ = 88.0f;
                p.RootOffsetY = -0.70f;
                p.HipOffsetY = -0.06f;
                p.TorsoLeanZ = 4.0f;
                p.HeadTiltZ = 14.0f;
                p.LeadShoulderZ = 18.0f;
                p.LeadElbowZ = 14.0f;
                p.WeaponPitchZ = -105.0f;
                p.RearShoulderZ = -32.0f;
                p.RearElbowZ = 16.0f;
                p.LeadHipZ = 10.0f;
                p.LeadKneeZ = -16.0f;
                p.RearHipZ = -4.0f;
                p.RearKneeZ = -12.0f;
                p.ScarfTrailZ = 12.0f;
            }
            break;
        }

        case FighterState::Victory:
        {
            p.UseFootIK = true;
            p.RootOffsetY = 0.0f;
            p.HipOffsetY = -0.06f + breathe * 0.01f;
            p.LeadFootTarget = glm::vec2(0.32f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.30f, 0.0f);

            if (m_StateTimer < 0.55f)
            {
                p.TorsoLeanZ = -8.0f;
                p.HeadTiltZ = 10.0f;
                p.LeadShoulderZ = 42.0f;
                p.LeadElbowZ = 16.0f;
                p.WeaponPitchZ = -145.0f;
                p.RearShoulderZ = -32.0f;
                p.RearElbowZ = 22.0f;
                p.ScarfTrailZ = -8.0f;
            }
            else if (m_StateTimer < 1.55f)
            {
                float spin = glm::clamp((m_StateTimer - 0.55f) / 1.00f, 0.0f, 1.0f);
                p.TorsoLeanZ = 8.0f;
                p.HeadTiltZ = -8.0f;
                p.LeadShoulderZ = glm::mix(42.0f, 152.0f, std::sin(spin * 3.14159f * 0.65f));
                p.LeadElbowZ = 14.0f;
                p.WeaponPitchZ = -145.0f + spin * 360.0f;
                p.RearShoulderZ = -36.0f;
                p.RearElbowZ = 24.0f;
                p.ScarfTrailZ = -18.0f + breathe * 5.0f;
            }
            else if (m_StateTimer < 2.20f)
            {
                p.TorsoLeanZ = -4.0f;
                p.HeadTiltZ = 8.0f;
                p.LeadShoulderZ = -22.0f;
                p.LeadElbowZ = 78.0f;
                p.WeaponPitchZ = 76.0f;
                p.RearShoulderZ = -18.0f;
                p.RearElbowZ = 42.0f;
                p.ScarfTrailZ = -6.0f;
            }
            else
            {
                p.TorsoLeanZ = 2.0f + breathe * 1.0f;
                p.HeadTiltZ = -2.0f;
                p.LeadShoulderZ = -14.0f;
                p.LeadElbowZ = 44.0f;
                p.WeaponPitchZ = 0.0f;
                p.RearShoulderZ = -18.0f - breathe * 2.0f;
                p.RearElbowZ = 16.0f;
                p.ScarfTrailZ = -4.0f + breathe * 3.0f;
            }
            break;
        }
        }

        return p;
    }

    FighterPose Fighter::LerpPose(const FighterPose& a, const FighterPose& b, float t)
    {
        FighterPose r{};
        r.UseFootIK = b.UseFootIK;
        r.BodySpinZ = glm::mix(a.BodySpinZ, b.BodySpinZ, t);
        r.RootOffsetY = glm::mix(a.RootOffsetY, b.RootOffsetY, t);
        r.HipOffsetY = glm::mix(a.HipOffsetY, b.HipOffsetY, t);
        r.TorsoLeanZ = glm::mix(a.TorsoLeanZ, b.TorsoLeanZ, t);
        r.HeadTiltZ = glm::mix(a.HeadTiltZ, b.HeadTiltZ, t);
        r.LeadShoulderZ = glm::mix(a.LeadShoulderZ, b.LeadShoulderZ, t);
        r.LeadElbowZ = glm::mix(a.LeadElbowZ, b.LeadElbowZ, t);
        r.WeaponPitchZ = glm::mix(a.WeaponPitchZ, b.WeaponPitchZ, t);
        r.RearShoulderZ = glm::mix(a.RearShoulderZ, b.RearShoulderZ, t);
        r.RearElbowZ = glm::mix(a.RearElbowZ, b.RearElbowZ, t);
        r.LeadHipZ = glm::mix(a.LeadHipZ, b.LeadHipZ, t);
        r.LeadKneeZ = glm::mix(a.LeadKneeZ, b.LeadKneeZ, t);
        r.RearHipZ = glm::mix(a.RearHipZ, b.RearHipZ, t);
        r.RearKneeZ = glm::mix(a.RearKneeZ, b.RearKneeZ, t);
        r.LeadFootTarget = glm::mix(a.LeadFootTarget, b.LeadFootTarget, t);
        r.RearFootTarget = glm::mix(a.RearFootTarget, b.RearFootTarget, t);
        r.ScarfTrailZ = glm::mix(a.ScarfTrailZ, b.ScarfTrailZ, t);
        return r;
    }
}