#include "Gameplay/Fighter.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Ashburn
{
    namespace
    {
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

        // Analytical 2-Bone Inverse Kinematics for a human leg (knee bends forward in +X)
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
        m_Facing = (facingDir >= 0) ? 1 : -1;
        m_RimColor = rimColor;
        m_EnergyColor = energyColor;
        m_Health = m_MaxHealth;
        m_AstraEnergy = 50.0f;
        m_State = FighterState::Idle;
        m_StateTimer = 0.0f;
        m_VelocityX = 0.0f;
        m_ComboStep = 0;
        m_ComboQueued = false;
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

    void Fighter::Move(float direction, float deltaTime)
    {
        if (m_State == FighterState::SlashCombo || m_State == FighterState::RoundhouseKick ||
            m_State == FighterState::AstralDash || m_State == FighterState::HitStun)
        {
            return;
        }

        if (std::abs(direction) > 0.01f)
        {
            float moveSpeed = (m_Archetype == CharacterArchetype::Arjuna) ? 3.8f : 3.2f;
            m_Position.x += direction * moveSpeed * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -2.55f, 2.55f);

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
            m_State = FighterState::SlashCombo;
            m_ComboStep = 1;
            m_ComboQueued = false;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityX = static_cast<float>(m_Facing) * 3.0f;
        }
        else if (m_State == FighterState::SlashCombo && m_ComboStep < 3 && m_StateTimer > 0.13f)
        {
            m_ComboQueued = true;
        }
    }

    void Fighter::TriggerKick()
    {
        if (m_State == FighterState::Idle || m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_State = FighterState::RoundhouseKick;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;
            m_VelocityX = static_cast<float>(m_Facing) * 2.4f;
        }
    }

    void Fighter::TriggerAstralDash()
    {
        if (m_AstraEnergy < 50.0f) return;

        if (m_State == FighterState::Idle || m_State == FighterState::MoveForward || m_State == FighterState::MoveBackward)
        {
            m_AstraEnergy -= 50.0f;
            m_State = FighterState::AstralDash;
            m_StateTimer = 0.0f;
            m_StrikeActive = false;
            m_HasHitThisAttack = false;

            m_EchoOriginPos = m_Position;
            m_EchoPose = m_CurrentPose;
            m_EchoTimer = 0.50f;
        }
    }

    void Fighter::SetBlocking(bool blocking)
    {
        if (m_State == FighterState::SlashCombo || m_State == FighterState::RoundhouseKick ||
            m_State == FighterState::AstralDash || m_State == FighterState::HitStun)
        {
            return;
        }

        if (blocking) m_State = FighterState::Block;
        else if (m_State == FighterState::Block) m_State = FighterState::Idle;
    }

    void Fighter::GainEnergy(float amount)
    {
        m_AstraEnergy = glm::clamp(m_AstraEnergy + amount, 0.0f, m_MaxAstra);
    }

    void Fighter::TakeHit(float damage, float knockbackDir)
    {
        if (m_State == FighterState::Block)
        {
            m_Health = std::max(0.0f, m_Health - damage * 0.2f);
            m_VelocityX = knockbackDir * 3.0f;
            m_HitFlashTimer = 0.08f;
            GainEnergy(10.0f);
            return;
        }

        m_Health = std::max(0.0f, m_Health - damage);
        m_State = FighterState::HitStun;
        m_ComboStep = 0;
        m_ComboQueued = false;
        m_StateTimer = 0.0f;
        m_StrikeActive = false;
        m_VelocityX = knockbackDir * 5.6f;
        m_HitFlashTimer = 0.14f;
        GainEnergy(14.0f);
    }

    void Fighter::Update(float deltaTime, float timeSeconds, float opponentX)
    {
        if (m_HitFlashTimer > 0.0f) m_HitFlashTimer = std::max(0.0f, m_HitFlashTimer - deltaTime);
        if (m_EchoTimer > 0.0f) m_EchoTimer = std::max(0.0f, m_EchoTimer - deltaTime);

        for (auto& sample : m_TrailSamples) sample.Life -= deltaTime;
        while (!m_TrailSamples.empty() && m_TrailSamples.front().Life <= 0.0f) m_TrailSamples.pop_front();

        if (std::abs(m_VelocityX) > 0.01f)
        {
            m_Position.x += m_VelocityX * deltaTime;
            m_Position.x = glm::clamp(m_Position.x, -5.8f, 5.8f);
            m_VelocityX *= std::pow(0.0005f, deltaTime);
        }

        if (m_State != FighterState::SlashCombo && m_State != FighterState::RoundhouseKick && m_State != FighterState::AstralDash)
        {
            m_Facing = (opponentX >= m_Position.x) ? 1 : -1;
        }

        float prevTimer = m_StateTimer;
        m_StateTimer += deltaTime;

        if (m_State == FighterState::SlashCombo)
        {
            m_StrikeActive = (m_StateTimer >= 0.10f && m_StateTimer <= 0.26f);
            if (m_StateTimer >= 0.28f && m_ComboQueued)
            {
                m_ComboStep++;
                m_ComboQueued = false;
                m_StateTimer = 0.0f;
                m_HasHitThisAttack = false;
                m_VelocityX = static_cast<float>(m_Facing) * (m_ComboStep == 3 ? 4.8f : 3.2f);
            }
            else if (m_StateTimer >= 0.44f)
            {
                m_State = FighterState::Idle;
                m_ComboStep = 0;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::RoundhouseKick)
        {
            m_StrikeActive = (m_StateTimer >= 0.13f && m_StateTimer <= 0.32f);
            if (m_StateTimer >= 0.50f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::AstralDash)
        {
            if (prevTimer < 0.08f && m_StateTimer >= 0.08f)
            {
                m_VelocityX = static_cast<float>(m_Facing) * 12.0f;
            }
            m_StrikeActive = (m_StateTimer >= 0.09f && m_StateTimer <= 0.34f);
            if (m_StateTimer >= 0.50f)
            {
                m_State = FighterState::Idle;
                m_StrikeActive = false;
            }
        }
        else if (m_State == FighterState::HitStun)
        {
            m_StrikeActive = false;
            if (m_StateTimer >= 0.32f) m_State = FighterState::Idle;
        }
        else
        {
            m_StrikeActive = false;
        }

        FighterPose target = GetTargetPose(timeSeconds);
        float blendSpeed = (m_State == FighterState::SlashCombo || m_State == FighterState::RoundhouseKick || m_State == FighterState::AstralDash)
            ? 28.0f
            : 16.0f;
        float t = glm::clamp(blendSpeed * deltaTime, 0.0f, 1.0f);
        m_CurrentPose = LerpPose(m_CurrentPose, target, t);

        ComputeSwordWorldPoints(m_CurrentPose, m_LatestHiltWorld, m_LatestTipWorld);

        if (m_State == FighterState::SlashCombo || m_State == FighterState::AstralDash)
        {
            m_TrailSamples.push_back({ m_LatestHiltWorld, m_LatestTipWorld, 0.22f, 0.22f });
        }

        float dir = static_cast<float>(m_Facing);
        if (m_State == FighterState::SlashCombo || m_State == FighterState::AstralDash)
        {
            m_ActiveStrikeWorldPos = glm::mix(m_LatestHiltWorld, m_LatestTipWorld, 0.65f);
        }
        else if (m_State == FighterState::RoundhouseKick)
        {
            m_ActiveStrikeWorldPos = m_Position + glm::vec3(dir * (m_StrikeReach + 0.15f), 1.05f, 0.0f);
        }
    }

    void Fighter::ComputeSwordWorldPoints(const FighterPose& pose, glm::vec3& outHilt, glm::vec3& outTip) const
    {
        glm::mat4 root = glm::translate(glm::mat4(1.0f), m_Position);
        root = glm::scale(root, glm::vec3(static_cast<float>(m_Facing), 1.0f, 1.0f));

        glm::mat4 pelvis = root * Make2DTransform(glm::vec2(0.0f, 0.86f + pose.HipOffsetY), 0.0f);
        glm::mat4 torso = pelvis * Make2DTransform(glm::vec2(0.0f, 0.04f), pose.TorsoLeanZ);
        glm::mat4 leadShoulder = torso * Make2DTransform(glm::vec2(0.05f, 0.48f), pose.LeadShoulderZ);
        glm::mat4 leadElbow = leadShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.LeadElbowZ);
        glm::mat4 handSocket = leadElbow * Make2DTransform(glm::vec2(0.0f, -0.28f), pose.WeaponPitchZ);

        outHilt = glm::vec3(handSocket * glm::vec4(0.0f, 0.05f, 0.0f, 1.0f));
        outTip = glm::vec3(handSocket * glm::vec4(0.0f, 0.05f + m_BladeLength, 0.0f, 1.0f));
    }

    void Fighter::DrawSilhouette(Shader& silShader, const ShadowAnatomyMeshes& anatomy) const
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
                m = glm::scale(m, glm::vec3(0.075f * alpha, len * 1.15f, 0.01f));

                glm::vec3 arcColor = glm::mix(m_EnergyColor, glm::vec3(1.0f, 0.98f, 0.92f), alpha * 0.85f);
                silShader.SetVec3("uEmissiveColor", arcColor);
                silShader.SetMat4("uModel", m);
                anatomy.Box->Draw();
            }
        }

        if (m_EchoTimer > 0.0f)
        {
            RenderShadowRig(silShader, anatomy, m_EchoOriginPos, m_EchoPose, true);
        }

        RenderShadowRig(silShader, anatomy, m_Position, m_CurrentPose, false);
    }

    void Fighter::RenderShadowRig(
        Shader& silShader,
        const ShadowAnatomyMeshes& anatomy,
        const glm::vec3& rootPos,
        const FighterPose& pose,
        bool isGhostEcho) const
    {
        if (isGhostEcho)
        {
            silShader.SetVec3("uBodyColor", glm::vec3(0.14f, 0.10f, 0.08f));
            silShader.SetFloat("uEmissiveMix", 0.0f);
        }
        else if (m_HitFlashTimer > 0.0f)
        {
            silShader.SetVec3("uBodyColor", glm::vec3(0.98f, 0.90f, 0.72f));
            silShader.SetFloat("uEmissiveMix", 0.0f);
        }
        else
        {
            silShader.SetVec3("uBodyColor", glm::vec3(0.01f, 0.01f, 0.012f));
            silShader.SetFloat("uEmissiveMix", 0.0f);
        }

        bool isKarna = (m_Archetype == CharacterArchetype::RivalWarrior);
        float bulk = isKarna ? 1.12f : 1.0f;

        glm::mat4 root = glm::translate(glm::mat4(1.0f), rootPos);
        root = glm::scale(root, glm::vec3(static_cast<float>(m_Facing), 1.0f, 1.0f));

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

            silShader.SetMat4("uModel", root * Make2DTransform(kneePos, 0.0f, glm::vec2(0.075f * bulk), zOff));
            anatomy.JointCircle->Draw();

            silShader.SetMat4("uModel", root * Make2DTransform(kneePos, calfDeg, glm::vec2(bulk, 1.0f), zOff));
            anatomy.Calf->Draw();

            float footRot = useIK ? 0.0f : (calfDeg * 0.4f);
            silShader.SetMat4("uModel", root * Make2DTransform(anklePos, footRot, glm::vec2(bulk, 1.0f), zOff));
            anatomy.Foot->Draw();
        };

        // 1. Rear Leg
        drawLeg(hipCenter + glm::vec2(-0.04f, -0.02f), pose.RearFootTarget, pose.UseFootIK, pose.RearHipZ, pose.RearKneeZ, -0.02f);

        // 2. Rear Arm
        glm::mat4 torsoMat = root * Make2DTransform(hipCenter + glm::vec2(0.0f, 0.04f), pose.TorsoLeanZ, glm::vec2(1.0f), 0.0f);
        glm::mat4 rearShoulder = torsoMat * Make2DTransform(glm::vec2(-0.04f, 0.48f), pose.RearShoulderZ, glm::vec2(1.0f), -0.03f);
        silShader.SetMat4("uModel", rearShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.UpperArm->Draw();

        glm::mat4 rearElbow = rearShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.RearElbowZ);
        silShader.SetMat4("uModel", rearElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.055f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", rearElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.Forearm->Draw();

        // 3. Lead Leg
        drawLeg(hipCenter + glm::vec2(0.04f, -0.02f), pose.LeadFootTarget, pose.UseFootIK, pose.LeadHipZ, pose.LeadKneeZ, 0.01f);

        // 4. Sculpted Torso, Flowing Dhoti & Scarf
        silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.0f, -0.04f), 0.0f, glm::vec2(bulk, 1.0f), 0.015f));
        anatomy.Dhoti->Draw();

        silShader.SetMat4("uModel", torsoMat * Make2DTransform(glm::vec2(0.0f, 0.0f), 0.0f, glm::vec2(bulk, 1.0f), 0.02f));
        anatomy.Torso->Draw();

        glm::mat4 scarfMat = torsoMat * Make2DTransform(glm::vec2(-0.12f * bulk, 0.46f), pose.ScarfTrailZ, glm::vec2(1.0f), -0.01f);
        silShader.SetMat4("uModel", scarfMat * Make2DTransform(glm::vec2(0.0f, 0.0f), -18.0f, glm::vec2(0.85f, 1.15f)));
        anatomy.Dhoti->Draw();

        // 5. Side-Profile Human Head + Topknot
        glm::mat4 headMat = torsoMat * Make2DTransform(glm::vec2(0.02f, 0.56f), pose.HeadTiltZ, glm::vec2(1.0f), 0.025f);
        silShader.SetMat4("uModel", headMat);
        anatomy.HeadProfile->Draw();

        // 6. Lead Arm + Curved Indian Blade
        glm::mat4 leadShoulder = torsoMat * Make2DTransform(glm::vec2(0.05f, 0.48f), pose.LeadShoulderZ, glm::vec2(1.0f), 0.03f);
        silShader.SetMat4("uModel", leadShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.072f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", leadShoulder * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.UpperArm->Draw();

        glm::mat4 leadElbow = leadShoulder * Make2DTransform(glm::vec2(0.0f, -0.30f), pose.LeadElbowZ);
        silShader.SetMat4("uModel", leadElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(0.055f * bulk)));
        anatomy.JointCircle->Draw();
        silShader.SetMat4("uModel", leadElbow * Make2DTransform(glm::vec2(0.0f), 0.0f, glm::vec2(bulk, 1.0f)));
        anatomy.Forearm->Draw();

        if (m_WeaponMesh != nullptr)
        {
            glm::mat4 handSocket = leadElbow * Make2DTransform(glm::vec2(0.0f, -0.28f), pose.WeaponPitchZ, glm::vec2(1.0f), 0.035f);
            silShader.SetMat4("uModel", handSocket);
            m_WeaponMesh->Draw();
        }
    }

    FighterPose Fighter::GetTargetPose(float timeSeconds) const
    {
        float breathe = std::sin(timeSeconds * 4.2f);
        FighterPose p{};
        p.UseFootIK = true;

        switch (m_State)
        {
        case FighterState::Idle:
            p.HipOffsetY = -0.08f + breathe * 0.014f;
            p.TorsoLeanZ = -7.0f + breathe * 1.5f;
            p.HeadTiltZ = 5.0f - breathe * 1.0f;
            p.LeadShoulderZ = 22.0f + breathe * 2.0f;
            p.LeadElbowZ = 24.0f;
            p.WeaponPitchZ = -122.0f;
            p.RearShoulderZ = 34.0f - breathe * 2.0f;
            p.RearElbowZ = 76.0f;
            p.LeadFootTarget = glm::vec2(0.32f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.30f, 0.0f);
            p.ScarfTrailZ = -10.0f + breathe * 4.0f;
            break;

        case FighterState::MoveForward:
        case FighterState::MoveBackward:
        {
            float phase = timeSeconds * 9.0f;
            float dir = (m_State == FighterState::MoveForward) ? 1.0f : -1.0f;
            float s = std::sin(phase) * dir;
            float c = std::cos(phase);

            float leadLift = std::max(0.0f, c) * 0.11f;
            float rearLift = std::max(0.0f, -c) * 0.11f;

            p.HipOffsetY = -0.09f - std::abs(s) * 0.02f;
            p.TorsoLeanZ = (m_State == FighterState::MoveForward) ? -12.0f : -3.0f;
            p.HeadTiltZ = 8.0f;
            p.LeadShoulderZ = 24.0f + s * 6.0f;
            p.LeadElbowZ = 26.0f;
            p.WeaponPitchZ = -118.0f;
            p.RearShoulderZ = 34.0f - s * 6.0f;
            p.RearElbowZ = 74.0f;

            p.LeadFootTarget = glm::vec2(0.24f + s * 0.22f, leadLift);
            p.RearFootTarget = glm::vec2(-0.24f - s * 0.22f, rearLift);
            p.ScarfTrailZ = (m_State == FighterState::MoveForward) ? (-26.0f + s * 5.0f) : 10.0f;
            break;
        }

        case FighterState::SlashCombo:
            if (m_ComboStep == 1)
            {
                if (m_StateTimer < 0.10f)
                {
                    p.HipOffsetY = -0.10f;
                    p.TorsoLeanZ = 10.0f;
                    p.LeadShoulderZ = 148.0f;
                    p.LeadElbowZ = 42.0f;
                    p.WeaponPitchZ = -10.0f;
                    p.RearShoulderZ = 18.0f;
                    p.RearElbowZ = 88.0f;
                    p.LeadFootTarget = glm::vec2(0.30f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.32f, 0.0f);
                    p.ScarfTrailZ = 16.0f;
                }
                else
                {
                    p.HipOffsetY = -0.18f;
                    p.TorsoLeanZ = -24.0f;
                    p.HeadTiltZ = 16.0f;
                    p.LeadShoulderZ = 44.0f;
                    p.LeadElbowZ = 6.0f;
                    p.WeaponPitchZ = -86.0f;
                    p.RearShoulderZ = -28.0f;
                    p.RearElbowZ = 65.0f;
                    p.LeadFootTarget = glm::vec2(0.46f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.42f, 0.0f);
                    p.ScarfTrailZ = -44.0f;
                }
            }
            else if (m_ComboStep == 2)
            {
                if (m_StateTimer < 0.09f)
                {
                    p.HipOffsetY = -0.18f;
                    p.TorsoLeanZ = -18.0f;
                    p.LeadShoulderZ = 22.0f;
                    p.LeadElbowZ = 24.0f;
                    p.WeaponPitchZ = -75.0f;
                    p.LeadFootTarget = glm::vec2(0.42f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.38f, 0.0f);
                }
                else
                {
                    p.HipOffsetY = -0.06f;
                    p.TorsoLeanZ = -14.0f;
                    p.LeadShoulderZ = 132.0f;
                    p.LeadElbowZ = 6.0f;
                    p.WeaponPitchZ = -62.0f;
                    p.RearShoulderZ = -22.0f;
                    p.RearElbowZ = 70.0f;
                    p.LeadFootTarget = glm::vec2(0.40f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.34f, 0.0f);
                    p.ScarfTrailZ = -48.0f;
                }
            }
            else
            {
                if (m_StateTimer < 0.11f)
                {
                    p.HipOffsetY = -0.02f;
                    p.TorsoLeanZ = 16.0f;
                    p.LeadShoulderZ = 168.0f;
                    p.LeadElbowZ = 16.0f;
                    p.WeaponPitchZ = 12.0f;
                    p.LeadFootTarget = glm::vec2(0.32f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.30f, 0.0f);
                }
                else
                {
                    p.HipOffsetY = -0.22f;
                    p.TorsoLeanZ = -32.0f;
                    p.HeadTiltZ = 22.0f;
                    p.LeadShoulderZ = 58.0f;
                    p.LeadElbowZ = 4.0f;
                    p.WeaponPitchZ = -90.0f;
                    p.RearShoulderZ = -42.0f;
                    p.RearElbowZ = 75.0f;
                    p.LeadFootTarget = glm::vec2(0.52f, 0.0f);
                    p.RearFootTarget = glm::vec2(-0.44f, 0.0f);
                    p.ScarfTrailZ = -58.0f;
                }
            }
            break;

        case FighterState::RoundhouseKick:
            p.UseFootIK = false;
            if (m_StateTimer < 0.13f)
            {
                p.HipOffsetY = -0.08f;
                p.TorsoLeanZ = 14.0f;
                p.LeadShoulderZ = 32.0f;
                p.LeadElbowZ = 72.0f;
                p.RearShoulderZ = 22.0f;
                p.RearElbowZ = 82.0f;
                p.LeadHipZ = 78.0f;
                p.LeadKneeZ = -105.0f;
                p.RearHipZ = -10.0f;
                p.RearKneeZ = -8.0f;
            }
            else
            {
                p.HipOffsetY = -0.05f;
                p.TorsoLeanZ = 28.0f;
                p.HeadTiltZ = -16.0f;
                p.LeadShoulderZ = 24.0f;
                p.LeadElbowZ = 82.0f;
                p.WeaponPitchZ = -35.0f;
                p.RearShoulderZ = -26.0f;
                p.RearElbowZ = 72.0f;
                p.LeadHipZ = 108.0f;
                p.LeadKneeZ = -4.0f;
                p.RearHipZ = -10.0f;
                p.RearKneeZ = -8.0f;
                p.ScarfTrailZ = -36.0f;
            }
            break;

        case FighterState::AstralDash:
            p.HipOffsetY = -0.22f;
            p.TorsoLeanZ = -36.0f;
            p.HeadTiltZ = 24.0f;
            p.LeadShoulderZ = 92.0f;
            p.LeadElbowZ = 0.0f;
            p.WeaponPitchZ = -90.0f;
            p.RearShoulderZ = -48.0f;
            p.RearElbowZ = 18.0f;
            p.LeadFootTarget = glm::vec2(0.54f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.48f, 0.0f);
            p.ScarfTrailZ = -62.0f;
            break;

        case FighterState::Block:
            p.HipOffsetY = -0.12f;
            p.TorsoLeanZ = 4.0f;
            p.HeadTiltZ = -6.0f;
            p.LeadShoulderZ = 62.0f;
            p.LeadElbowZ = 92.0f;
            p.WeaponPitchZ = -8.0f;
            p.RearShoulderZ = 58.0f;
            p.RearElbowZ = 96.0f;
            p.LeadFootTarget = glm::vec2(0.36f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.34f, 0.0f);
            p.ScarfTrailZ = 6.0f;
            break;

        case FighterState::HitStun:
            p.HipOffsetY = -0.10f;
            p.TorsoLeanZ = 28.0f;
            p.HeadTiltZ = 22.0f;
            p.LeadShoulderZ = -14.0f;
            p.LeadElbowZ = 34.0f;
            p.WeaponPitchZ = 15.0f;
            p.RearShoulderZ = -22.0f;
            p.RearElbowZ = 40.0f;
            p.LeadFootTarget = glm::vec2(0.28f, 0.0f);
            p.RearFootTarget = glm::vec2(-0.34f, 0.0f);
            p.ScarfTrailZ = 24.0f;
            break;
        }

        return p;
    }

    FighterPose Fighter::LerpPose(const FighterPose& a, const FighterPose& b, float t)
    {
        FighterPose r{};
        r.UseFootIK = b.UseFootIK;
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