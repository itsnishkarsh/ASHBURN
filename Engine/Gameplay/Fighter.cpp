#include "Gameplay/Fighter.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Ashburn
{
    namespace
    {
        glm::mat4 MakeTransform(const glm::vec3& pos, float rotZDeg, const glm::vec3& scale)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
            m = glm::rotate(m, glm::radians(rotZDeg), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::scale(m, scale);
            return m;
        }

        glm::mat4 MakeJoint(const glm::vec3& pivotPos, float rotZDeg)
        {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), pivotPos);
            m = glm::rotate(m, glm::radians(rotZDeg), glm::vec3(0.0f, 0.0f, 1.0f));
            return m;
        }
    }

    void Fighter::Initialize(const std::string& name, const glm::vec3& startPos, int facingDir, const glm::vec3& baseColor)
    {
        m_Name = name;
        m_Position = startPos;
        m_Facing = (facingDir >= 0) ? 1 : -1;
        m_BaseColor = baseColor;
        m_Health = m_MaxHealth;
        m_State = FighterState::Idle;
        m_StateTimer = 0.0f;
        m_CurrentPose = GetTargetPose(0.0f);
    }

    void Fighter::Move(float direction, float deltaTime)
    {
        if (m_State == FighterState::Punch || m_State == FighterState::Kick || m_State == FighterState::HitStun)
        {
            return;
        }

        if (std::abs(direction) > 0.01f)
        {
            float moveSpeed = 3.2f;
            m_Position.x += direction * moveSpeed * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -5.5f, 5.5f);

            bool movingTowardEnemy = (direction * static_cast<float>(m_Facing)) > 0.0f;
            m_State = movingTowardEnemy ? FighterState::MoveForward : FighterState::MoveBackward;
        }
        else if (m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_State = FighterState::Idle;
        }
    }

    void Fighter::TriggerPunch()
    {
        if (m_State == FighterState::Idle || m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_State = FighterState::Punch;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
        }
    }

    void Fighter::TriggerKick()
    {
        if (m_State == FighterState::Idle || m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_State = FighterState::Kick;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
        }
    }

    void Fighter::SetBlocking(bool blocking)
    {
        if (m_State == FighterState::Punch || m_State == FighterState::Kick || m_State == FighterState::HitStun)
        {
            return;
        }

        if (blocking)
        {
            m_State = FighterState::Block;
        }
        else if (m_State == FighterState::Block)
        {
            m_State = FighterState::Idle;
        }
    }

    void Fighter::TakeHit(float damage, float knockbackDir)
    {
        if (m_State == FighterState::Block)
        {
            // Blocked attacks deal 20% chip damage and light pushback
            m_Health = std::max(0.0f, m_Health - damage * 0.2f);
            m_VelocityX = knockbackDir * 2.5f;
            m_HitFlashTimer = 0.08f;
            return;
        }

        m_Health = std::max(0.0f, m_Health - damage);
        m_State = FighterState::HitStun;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_VelocityX = knockbackDir * 5.0f;
        m_HitFlashTimer = 0.16f;
    }

    void Fighter::Update(float deltaTime, float timeSeconds, float opponentX)
    {
        if (m_HitFlashTimer > 0.0f)
        {
            m_HitFlashTimer = std::max(0.0f, m_HitFlashTimer - deltaTime);
        }

        // Apply knockback decay
        if (std::abs(m_VelocityX) > 0.01f)
        {
            m_Position.x += m_VelocityX * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -5.5f, 5.5f);
            m_VelocityX *= std::pow(0.001f, deltaTime);
        }

        // Always face the opponent when not mid-attack
        if (m_State != FighterState::Punch && m_State != FighterState::Kick)
        {
            m_Facing = (opponentX >= m_Position.x) ? 1 : -1;
        }

        m_StateTimer += deltaTime;

        if (m_State == FighterState::Punch)
        {
            // Active hit window between 0.12s and 0.26s; total duration 0.40s
            m_StrikeActive = (m_StateTimer >= 0.12f && m_StateTimer <= 0.26f);
            if (m_StateTimer >= 0.40f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::Kick)
        {
            // Active hit window between 0.16s and 0.34s; total duration 0.52s
            m_StrikeActive = (m_StateTimer >= 0.16f && m_StateTimer <= 0.34f);
            if (m_StateTimer >= 0.52f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::HitStun)
        {
            m_StrikeActive = false;
            if (m_StateTimer >= 0.32f)
            {
                m_State = FighterState::Idle;
            }
        }
        else
        {
            m_StrikeActive = false;
        }

        // Smoothly blend toward target martial arts pose
        FighterPose target = GetTargetPose(timeSeconds);
        float blendSpeed = (m_State == FighterState::Punch || m_State == FighterState::Kick) ? 22.0f : 12.0f;
        float t = glm::clamp(blendSpeed * deltaTime, 0.0f, 1.0f);
        m_CurrentPose = LerpPose(m_CurrentPose, target, t);

        // Compute world-space strike point for active hitbox detection
        float dir = static_cast<float>(m_Facing);
        if (m_State == FighterState::Punch)
        {
            m_ActiveStrikeWorldPos = m_Position + glm::vec3(dir * 0.95f, 1.35f, 0.0f);
        }
        else if (m_State == FighterState::Kick)
        {
            m_ActiveStrikeWorldPos = m_Position + glm::vec3(dir * 1.15f, 0.95f, 0.0f);
        }
    }

    void Fighter::Draw(Shader& shader, const Mesh& partMesh, const Texture& whiteTex) const
    {
        whiteTex.Bind(0);

        // Flash bright crimson/white briefly when hit
        glm::vec3 activeTint = (m_HitFlashTimer > 0.0f)
            ? glm::vec3(0.95f, 0.25f, 0.20f)
            : m_BaseColor;

        shader.SetVec3("uTintColor", activeTint);

        // Root matrix flips X cleanly based on m_Facing (+1 right, -1 left)
        glm::mat4 root = glm::translate(glm::mat4(1.0f), m_Position);
        root = glm::scale(root, glm::vec3(static_cast<float>(m_Facing), 1.0f, 1.0f));

        // Pelvis / Hip Hub (0.85m above ground)
        glm::mat4 pelvisJoint = root * MakeJoint(glm::vec3(0.0f, 0.85f, 0.0f), 0.0f);
        shader.SetMat4("uModel", pelvisJoint * MakeTransform(glm::vec3(0.0f, 0.0f, 0.0f), 0.0f, glm::vec3(0.34f, 0.18f, 0.26f)));
        partMesh.Draw();

        // Torso
        glm::mat4 torsoJoint = pelvisJoint * MakeJoint(glm::vec3(0.0f, 0.08f, 0.0f), m_CurrentPose.TorsoLeanZ);
        shader.SetMat4("uModel", torsoJoint * MakeTransform(glm::vec3(0.0f, 0.26f, 0.0f), 0.0f, glm::vec3(0.38f, 0.52f, 0.28f)));
        partMesh.Draw();

        // Head
        glm::mat4 headJoint = torsoJoint * MakeJoint(glm::vec3(0.02f, 0.55f, 0.0f), m_CurrentPose.HeadTiltZ);
        shader.SetMat4("uModel", headJoint * MakeTransform(glm::vec3(0.0f, 0.13f, 0.0f), 0.0f, glm::vec3(0.24f, 0.26f, 0.24f)));
        partMesh.Draw();

        // Lead Arm (Front arm closer to camera Z = +0.18)
        glm::mat4 leadShoulder = torsoJoint * MakeJoint(glm::vec3(0.06f, 0.45f, 0.18f), m_CurrentPose.LeadShoulderZ);
        shader.SetMat4("uModel", leadShoulder * MakeTransform(glm::vec3(0.0f, -0.16f, 0.0f), 0.0f, glm::vec3(0.13f, 0.32f, 0.13f)));
        partMesh.Draw();

        glm::mat4 leadElbow = leadShoulder * MakeJoint(glm::vec3(0.0f, -0.32f, 0.0f), m_CurrentPose.LeadElbowZ);
        shader.SetMat4("uModel", leadElbow * MakeTransform(glm::vec3(0.0f, -0.16f, 0.0f), 0.0f, glm::vec3(0.11f, 0.32f, 0.11f)));
        partMesh.Draw();

        // Rear Arm (Back arm Z = -0.18)
        glm::mat4 rearShoulder = torsoJoint * MakeJoint(glm::vec3(-0.04f, 0.45f, -0.18f), m_CurrentPose.RearShoulderZ);
        shader.SetMat4("uModel", rearShoulder * MakeTransform(glm::vec3(0.0f, -0.16f, 0.0f), 0.0f, glm::vec3(0.13f, 0.32f, 0.13f)));
        partMesh.Draw();

        glm::mat4 rearElbow = rearShoulder * MakeJoint(glm::vec3(0.0f, -0.32f, 0.0f), m_CurrentPose.RearElbowZ);
        shader.SetMat4("uModel", rearElbow * MakeTransform(glm::vec3(0.0f, -0.16f, 0.0f), 0.0f, glm::vec3(0.11f, 0.32f, 0.11f)));
        partMesh.Draw();

        // Lead Leg (Front leg Z = +0.10)
        glm::mat4 leadHip = pelvisJoint * MakeJoint(glm::vec3(0.04f, -0.05f, 0.10f), m_CurrentPose.LeadHipZ);
        shader.SetMat4("uModel", leadHip * MakeTransform(glm::vec3(0.0f, -0.20f, 0.0f), 0.0f, glm::vec3(0.16f, 0.40f, 0.16f)));
        partMesh.Draw();

        glm::mat4 leadKnee = leadHip * MakeJoint(glm::vec3(0.0f, -0.40f, 0.0f), m_CurrentPose.LeadKneeZ);
        shader.SetMat4("uModel", leadKnee * MakeTransform(glm::vec3(0.0f, -0.20f, 0.0f), 0.0f, glm::vec3(0.13f, 0.40f, 0.13f)));
        partMesh.Draw();

        // Rear Leg (Back leg Z = -0.10)
        glm::mat4 rearHip = pelvisJoint * MakeJoint(glm::vec3(-0.04f, -0.05f, -0.10f), m_CurrentPose.RearHipZ);
        shader.SetMat4("uModel", rearHip * MakeTransform(glm::vec3(0.0f, -0.20f, 0.0f), 0.0f, glm::vec3(0.16f, 0.40f, 0.16f)));
        partMesh.Draw();

        glm::mat4 rearKnee = rearHip * MakeJoint(glm::vec3(0.0f, -0.40f, 0.0f), m_CurrentPose.RearKneeZ);
        shader.SetMat4("uModel", rearKnee * MakeTransform(glm::vec3(0.0f, -0.20f, 0.0f), 0.0f, glm::vec3(0.13f, 0.40f, 0.13f)));
        partMesh.Draw();
    }

    FighterPose Fighter::GetTargetPose(float timeSeconds) const
    {
        float breathe = std::sin(timeSeconds * 4.5f);
        float walkCycle = std::sin(timeSeconds * 11.0f);

        FighterPose p{};

        switch (m_State)
        {
        case FighterState::Idle:
            // Classic martial arts fighting guard stance
            p.TorsoLeanZ = -8.0f + breathe * 2.0f;
            p.HeadTiltZ = 6.0f - breathe * 1.5f;
            p.LeadShoulderZ = 42.0f + breathe * 4.0f;
            p.LeadElbowZ = 85.0f;
            p.RearShoulderZ = 25.0f - breathe * 3.0f;
            p.RearElbowZ = 105.0f;
            p.LeadHipZ = 22.0f;
            p.LeadKneeZ = -24.0f;
            p.RearHipZ = -22.0f;
            p.RearKneeZ = -16.0f;
            break;

        case FighterState::MoveForward:
        case FighterState::MoveBackward:
            p.TorsoLeanZ = (m_State == FighterState::MoveForward) ? -12.0f : 6.0f;
            p.HeadTiltZ = 8.0f;
            p.LeadShoulderZ = 48.0f + walkCycle * 10.0f;
            p.LeadElbowZ = 85.0f;
            p.RearShoulderZ = 25.0f - walkCycle * 10.0f;
            p.RearElbowZ = 95.0f;
            p.LeadHipZ = 18.0f + walkCycle * 28.0f;
            p.LeadKneeZ = -25.0f - std::abs(walkCycle) * 15.0f;
            p.RearHipZ = -18.0f - walkCycle * 28.0f;
            p.RearKneeZ = -20.0f - std::abs(walkCycle) * 15.0f;
            break;

        case FighterState::Punch:
            // Snap jab / straight cross extension
            p.TorsoLeanZ = -22.0f;
            p.HeadTiltZ = 15.0f;
            p.LeadShoulderZ = 92.0f;
            p.LeadElbowZ = 6.0f;
            p.RearShoulderZ = -25.0f;
            p.RearElbowZ = 110.0f;
            p.LeadHipZ = 30.0f;
            p.LeadKneeZ = -32.0f;
            p.RearHipZ = -28.0f;
            p.RearKneeZ = -12.0f;
            break;

        case FighterState::Kick:
            // High roundhouse / side kick
            p.TorsoLeanZ = 24.0f;
            p.HeadTiltZ = -14.0f;
            p.LeadShoulderZ = 35.0f;
            p.LeadElbowZ = 95.0f;
            p.RearShoulderZ = -20.0f;
            p.RearElbowZ = 85.0f;
            p.LeadHipZ = 98.0f;
            p.LeadKneeZ = -8.0f;
            p.RearHipZ = -10.0f;
            p.RearKneeZ = -15.0f;
            break;

        case FighterState::Block:
            // High double-forearm guard
            p.TorsoLeanZ = 6.0f;
            p.HeadTiltZ = -8.0f;
            p.LeadShoulderZ = 75.0f;
            p.LeadElbowZ = 95.0f;
            p.RearShoulderZ = 68.0f;
            p.RearElbowZ = 100.0f;
            p.LeadHipZ = 25.0f;
            p.LeadKneeZ = -30.0f;
            p.RearHipZ = -25.0f;
            p.RearKneeZ = -25.0f;
            break;

        case FighterState::HitStun:
            // Recoil backward on impact
            p.TorsoLeanZ = 32.0f;
            p.HeadTiltZ = 25.0f;
            p.LeadShoulderZ = -15.0f;
            p.LeadElbowZ = 35.0f;
            p.RearShoulderZ = -25.0f;
            p.RearElbowZ = 40.0f;
            p.LeadHipZ = 15.0f;
            p.LeadKneeZ = -25.0f;
            p.RearHipZ = -10.0f;
            p.RearKneeZ = -20.0f;
            break;
        }

        return p;
    }

    FighterPose Fighter::LerpPose(const FighterPose& a, const FighterPose& b, float t)
    {
        FighterPose r{};
        r.TorsoLeanZ = glm::mix(a.TorsoLeanZ, b.TorsoLeanZ, t);
        r.HeadTiltZ = glm::mix(a.HeadTiltZ, b.HeadTiltZ, t);
        r.LeadShoulderZ = glm::mix(a.LeadShoulderZ, b.LeadShoulderZ, t);
        r.LeadElbowZ = glm::mix(a.LeadElbowZ, b.LeadElbowZ, t);
        r.RearShoulderZ = glm::mix(a.RearShoulderZ, b.RearShoulderZ, t);
        r.RearElbowZ = glm::mix(a.RearElbowZ, b.RearElbowZ, t);
        r.LeadHipZ = glm::mix(a.LeadHipZ, b.LeadHipZ, t);
        r.LeadKneeZ = glm::mix(a.LeadKneeZ, b.LeadKneeZ, t);
        r.RearHipZ = glm::mix(a.RearHipZ, b.RearHipZ, t);
        r.RearKneeZ = glm::mix(a.RearKneeZ, b.RearKneeZ, t);
        return r;
    }
}