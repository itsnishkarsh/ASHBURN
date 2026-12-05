#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace Ashburn
{
    enum class SoundId
    {
        SwingLight,
        SwingHeavy,
        HitFlesh,
        HitHeavy,
        Punch,
        Punch2,
        Kick,
        SwordClash,
        ParryRing,
        SwordDrop,
        SwordWrap,
        GruntArjuna,
        GruntKarna,
        FootstepDust,
        SuryaBeam,
        FinisherPierce
    };

    enum class AudioMixState
    {
        NormalCombat,
        ResurrectionSilence,
        KarnaAscension,
        KarnaWrath,
        FinisherCutscene
    };

    class SoundEngine
    {
    public:
        bool Initialize()
        {
            if (m_Initialized) return true;

            if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
            {
                std::cerr << "[Audio] SDL_InitSubSystem(AUDIO) failed: " << SDL_GetError() << "\n";
                return false;
            }

            SDL_AudioSpec spec{};
            spec.format = SDL_AUDIO_F32;
            spec.channels = 1;
            spec.freq = kSampleRate;

            for (auto& stream : m_Streams)
            {
                stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
                if (stream) SDL_ResumeAudioStreamDevice(stream);
            }

            m_BgmStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (m_BgmStream)
            {
                SDL_SetAudioStreamGain(m_BgmStream, m_BgmGain * m_MusicVolume);
                SDL_ResumeAudioStreamDevice(m_BgmStream);
            }

            m_KarnaBgStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (m_KarnaBgStream)
            {
                SDL_SetAudioStreamGain(m_KarnaBgStream, 0.0f);
                SDL_ResumeAudioStreamDevice(m_KarnaBgStream);
            }

            GenerateProceduralSounds();

            LoadWavOverride(SoundId::SwingLight,     "Assets/Audio/swing_light.wav");
            LoadWavOverride(SoundId::SwingHeavy,     "Assets/Audio/swing_heavy.wav");
            LoadWavOverride(SoundId::HitFlesh,       "Assets/Audio/hit_flesh.wav");
            LoadWavOverride(SoundId::HitHeavy,       "Assets/Audio/hit_heavy.wav");
            LoadWavOverride(SoundId::Punch,          "Assets/Audio/punch.wav");
            LoadWavOverride(SoundId::Punch2,         "Assets/Audio/punch2.wav");
            LoadWavOverride(SoundId::Kick,           "Assets/Audio/kick.wav");
            LoadWavOverride(SoundId::SwordClash,     "Assets/Audio/sword_clash.wav");
            LoadWavOverride(SoundId::ParryRing,      "Assets/Audio/parry_ring.wav");
            LoadWavOverride(SoundId::SwordDrop,      "Assets/Audio/sword_drop.wav");
            LoadWavOverride(SoundId::SwordWrap,      "Assets/Audio/sword_wrap.wav");
            LoadWavOverride(SoundId::GruntArjuna,    "Assets/Audio/grunt_arjuna.wav");
            LoadWavOverride(SoundId::GruntKarna,     "Assets/Audio/grunt_karna.wav");
            LoadWavOverride(SoundId::FootstepDust,   "Assets/Audio/footstep_dust.wav");
            LoadWavOverride(SoundId::SuryaBeam,      "Assets/Audio/surya_beam.wav");
            LoadWavOverride(SoundId::FinisherPierce, "Assets/Audio/finisher_pierce.wav");

            if (LoadWavFile("Assets/Audio/bgm.wav", m_BgmBuffer))
                std::cout << "[Audio] Loaded looping BGM: Assets/Audio/bgm.wav\n";

            if (LoadWavFile("Assets/Audio/karn_bg.wav", m_KarnaBgBuffer))
                std::cout << "[Audio] Loaded Karna 24s theme: Assets/Audio/karn_bg.wav\n";

            m_Initialized = true;
            return true;
        }

        void AdjustMusicVolume(float delta)
        {
            m_MusicVolume = std::max(0.0f, std::min(1.0f, m_MusicVolume + delta));
            if (m_MusicVolume > 0.01f) m_MusicMuted = false;
        }

        void AdjustSfxVolume(float delta)
        {
            m_SfxVolume = std::max(0.0f, std::min(1.0f, m_SfxVolume + delta));
        }

        void ToggleMusicMute() { m_MusicMuted = !m_MusicMuted; }
        bool IsMusicMuted() const { return m_MusicMuted; }
        float GetMusicVolume() const { return m_MusicMuted ? 0.0f : m_MusicVolume; }
        float GetSfxVolume() const { return m_SfxVolume; }

        void SetMixState(AudioMixState state)
        {
            m_MixState = state;
        }

        void RestartBgm()
        {
            if (!m_Initialized) return;
            StopKarnaTheme();
            m_MixState = AudioMixState::NormalCombat;
            m_BgmGain = 0.28f;
            if (m_BgmStream && !m_BgmBuffer.empty())
            {
                SDL_ClearAudioStream(m_BgmStream);
                SDL_PutAudioStreamData(m_BgmStream, m_BgmBuffer.data(), static_cast<int>(m_BgmBuffer.size() * sizeof(float)));
                SDL_SetAudioStreamGain(m_BgmStream, m_BgmGain * GetMusicVolume());
                SDL_ResumeAudioStreamDevice(m_BgmStream);
            }
        }

        void StartKarnaTheme()
        {
            if (!m_Initialized || !m_KarnaBgStream || m_KarnaBgBuffer.empty()) return;
            m_KarnaBgActive = true;
            m_MixState = AudioMixState::KarnaAscension;
            m_BgmGain = 0.0f;
            if (m_BgmStream)
            {
                SDL_SetAudioStreamGain(m_BgmStream, 0.0f);
                SDL_PauseAudioStreamDevice(m_BgmStream);
            }
            SDL_ClearAudioStream(m_KarnaBgStream);
            SDL_PutAudioStreamData(m_KarnaBgStream, m_KarnaBgBuffer.data(), static_cast<int>(m_KarnaBgBuffer.size() * sizeof(float)));
            SDL_ResumeAudioStreamDevice(m_KarnaBgStream);
        }

        void StopKarnaTheme()
        {
            if (!m_Initialized) return;
            m_KarnaBgActive = false;
            if (m_MixState == AudioMixState::KarnaAscension ||
                m_MixState == AudioMixState::KarnaWrath ||
                m_MixState == AudioMixState::ResurrectionSilence)
            {
                m_MixState = AudioMixState::NormalCombat;
            }
        }

        void UpdateMusic(float deltaTime, bool isPaused)
        {
            if (!m_Initialized) return;

            if (isPaused)
            {
                if (m_BgmStream)     SDL_PauseAudioStreamDevice(m_BgmStream);
                if (m_KarnaBgStream) SDL_PauseAudioStreamDevice(m_KarnaBgStream);
                return;
            }

            if (m_SfxDuckTimer > 0.0f)
                m_SfxDuckTimer = std::max(0.0f, m_SfxDuckTimer - deltaTime);

            float duckFactor = (m_SfxDuckTimer > 0.0f) ? 0.65f : 1.0f;
            float musicMaster = GetMusicVolume();

            float targetBgmGain = 0.28f * duckFactor;
            float targetKarnaGain = 0.0f;

            if (m_MixState == AudioMixState::ResurrectionSilence)
            {
                targetBgmGain = 0.0f;
                targetKarnaGain = 0.0f;
            }
            else if (m_MixState == AudioMixState::KarnaAscension)
            {
                targetBgmGain = 0.0f;
                targetKarnaGain = 0.88f;
            }
            else if (m_MixState == AudioMixState::KarnaWrath)
            {
                targetBgmGain = 0.0f;
                targetKarnaGain = 0.66f * duckFactor;
            }
            else if (m_MixState == AudioMixState::FinisherCutscene)
            {
                targetBgmGain = 0.06f * duckFactor;
                targetKarnaGain = 0.0f;
            }

            float bgmSpeed = (targetBgmGain < m_BgmGain) ? 6.0f : 1.4f;
            float karnaSpeed = (targetKarnaGain > m_KarnaGain) ? 4.0f : 1.2f;

            m_BgmGain   += (targetBgmGain   - m_BgmGain)   * (1.0f - std::exp(-bgmSpeed * deltaTime));
            m_KarnaGain += (targetKarnaGain - m_KarnaGain) * (1.0f - std::exp(-karnaSpeed * deltaTime));

            if (m_BgmStream && !m_BgmBuffer.empty())
            {
                float finalBgm = m_BgmGain * musicMaster;
                SDL_SetAudioStreamGain(m_BgmStream, finalBgm);

                if (finalBgm <= 0.002f && targetBgmGain == 0.0f)
                {
                    SDL_PauseAudioStreamDevice(m_BgmStream);
                }
                else
                {
                    SDL_ResumeAudioStreamDevice(m_BgmStream);
                    if (SDL_GetAudioStreamQueued(m_BgmStream) < static_cast<int>(kSampleRate * sizeof(float)))
                    {
                        SDL_PutAudioStreamData(m_BgmStream, m_BgmBuffer.data(), static_cast<int>(m_BgmBuffer.size() * sizeof(float)));
                    }
                }
            }

            if (m_KarnaBgStream)
            {
                float finalKarna = m_KarnaGain * musicMaster;
                SDL_SetAudioStreamGain(m_KarnaBgStream, finalKarna);

                if (m_KarnaBgActive && SDL_GetAudioStreamQueued(m_KarnaBgStream) <= 0)
                {
                    m_KarnaBgActive = false;
                }

                if (finalKarna > 0.005f || m_KarnaBgActive)
                {
                    SDL_ResumeAudioStreamDevice(m_KarnaBgStream);
                }
                else
                {
                    SDL_ClearAudioStream(m_KarnaBgStream);
                }
            }
        }

        void Play(SoundId id, float volume = 1.0f)
        {
            if (!m_Initialized || m_SfxVolume <= 0.001f) return;

            if (id == SoundId::SuryaBeam && m_KarnaBgActive && !m_KarnaBgBuffer.empty())
                return;

            if (id == SoundId::HitHeavy || id == SoundId::SwordClash ||
                id == SoundId::ParryRing || id == SoundId::FinisherPierce)
            {
                m_SfxDuckTimer = (id == SoundId::FinisherPierce) ? 1.20f : 0.30f;
            }

            auto it = m_Clips.find(id);
            if (it == m_Clips.end() || it->second.empty()) return;
            PlayBuffer(it->second, volume * m_SfxVolume);
        }

        void Shutdown()
        {
            if (!m_Initialized) return;
            for (auto& stream : m_Streams)
            {
                if (stream) { SDL_DestroyAudioStream(stream); stream = nullptr; }
            }
            if (m_BgmStream)     { SDL_DestroyAudioStream(m_BgmStream);     m_BgmStream = nullptr; }
            if (m_KarnaBgStream) { SDL_DestroyAudioStream(m_KarnaBgStream); m_KarnaBgStream = nullptr; }
            m_Clips.clear();
            m_BgmBuffer.clear();
            m_KarnaBgBuffer.clear();
            m_Initialized = false;
        }

    private:
        static constexpr int kSampleRate = 44100;
        std::array<SDL_AudioStream*, 10> m_Streams{};
        size_t m_NextStream = 0;

        SDL_AudioStream* m_BgmStream = nullptr;
        SDL_AudioStream* m_KarnaBgStream = nullptr;
        std::vector<float> m_BgmBuffer;
        std::vector<float> m_KarnaBgBuffer;

        AudioMixState m_MixState = AudioMixState::NormalCombat;
        bool m_KarnaBgActive = false;
        float m_BgmGain = 0.28f;
        float m_KarnaGain = 0.0f;
        float m_SfxDuckTimer = 0.0f;

        float m_MusicVolume = 0.80f;
        float m_SfxVolume = 0.90f;
        bool m_MusicMuted = false;

        std::unordered_map<SoundId, std::vector<float>> m_Clips;
        bool m_Initialized = false;

        void PlayBuffer(const std::vector<float>& src, float volume)
        {
            SDL_AudioStream* stream = m_Streams[m_NextStream];
            m_NextStream = (m_NextStream + 1) % m_Streams.size();
            if (!stream) return;

            SDL_ClearAudioStream(stream);
            SDL_SetAudioStreamGain(stream, volume);
            SDL_PutAudioStreamData(stream, src.data(), static_cast<int>(src.size() * sizeof(float)));
        }

        bool LoadWavFile(const std::string& path, std::vector<float>& outSamples)
        {
            SDL_AudioSpec srcSpec{};
            Uint8* srcData = nullptr;
            Uint32 srcLen = 0;

            if (!SDL_LoadWAV(path.c_str(), &srcSpec, &srcData, &srcLen))
                return false;

            SDL_AudioSpec dstSpec{};
            dstSpec.format = SDL_AUDIO_F32;
            dstSpec.channels = 1;
            dstSpec.freq = kSampleRate;

            Uint8* dstData = nullptr;
            int dstLen = 0;
            bool ok = SDL_ConvertAudioSamples(&srcSpec, srcData, static_cast<int>(srcLen), &dstSpec, &dstData, &dstLen);
            SDL_free(srcData);

            if (!ok || !dstData || dstLen <= 0)
            {
                if (dstData) SDL_free(dstData);
                return false;
            }

            outSamples.resize(static_cast<size_t>(dstLen) / sizeof(float));
            std::memcpy(outSamples.data(), dstData, static_cast<size_t>(dstLen));
            SDL_free(dstData);
            return true;
        }

        void LoadWavOverride(SoundId id, const std::string& path)
        {
            std::vector<float> samples;
            if (LoadWavFile(path, samples))
            {
                m_Clips[id] = std::move(samples);
                std::cout << "[Audio] Loaded custom sound: " << path << "\n";
            }
        }

        static float RandNoise(uint32_t& seed)
        {
            seed = seed * 1664525u + 1013904223u;
            return (static_cast<float>((seed >> 8) & 0xFFFF) / 32768.0f) - 1.0f;
        }

        void GenerateProceduralSounds()
        {
            uint32_t seed = 1337u;
            const float pi2 = 6.2831853f;

            // Clean, soft air whoosh (light)
            {
                int n = static_cast<int>(kSampleRate * 0.13f);
                std::vector<float> buf(n);
                float lp = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::sin(t * 3.14159f) * (1.0f - t * 0.5f);
                    float cutoff = 0.06f + (1.0f - t) * 0.18f;
                    lp += cutoff * (RandNoise(seed) - lp);
                    buf[i] = lp * env * 0.30f;
                }
                m_Clips[SoundId::SwingLight] = std::move(buf);
            }
            // Clean, deeper air whoosh (heavy)
            {
                int n = static_cast<int>(kSampleRate * 0.21f);
                std::vector<float> buf(n);
                float lp = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::sin(t * 3.14159f);
                    float cutoff = 0.04f + (1.0f - t) * 0.14f;
                    lp += cutoff * (RandNoise(seed) - lp);
                    buf[i] = lp * env * 0.38f;
                }
                m_Clips[SoundId::SwingHeavy] = std::move(buf);
            }
            {
                int n = static_cast<int>(kSampleRate * 0.14f);
                std::vector<float> buf(n);
                for (int i = 0; i < n; ++i)
                {
                    float sec = static_cast<float>(i) / kSampleRate;
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::exp(-t * 9.0f);
                    float thud = std::sin(pi2 * (120.0f * std::exp(-t * 4.0f)) * sec);
                    float snap = RandNoise(seed) * std::exp(-t * 18.0f);
                    buf[i] = (thud * 0.65f + snap * 0.45f) * env * 0.72f;
                }
                m_Clips[SoundId::HitFlesh] = buf;
                m_Clips[SoundId::Punch]    = buf;
                m_Clips[SoundId::Punch2]   = buf;
                m_Clips[SoundId::Kick]     = std::move(buf);
            }
            {
                int n = static_cast<int>(kSampleRate * 0.24f);
                std::vector<float> buf(n);
                for (int i = 0; i < n; ++i)
                {
                    float sec = static_cast<float>(i) / kSampleRate;
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::exp(-t * 6.5f);
                    float boom = std::sin(pi2 * (95.0f * std::exp(-t * 3.5f)) * sec);
                    float crunch = RandNoise(seed) * std::exp(-t * 12.0f);
                    buf[i] = (boom * 0.78f + crunch * 0.42f) * env * 0.85f;
                }
                m_Clips[SoundId::HitHeavy] = std::move(buf);
            }
            {
                int n = static_cast<int>(kSampleRate * 0.28f);
                std::vector<float> buf(n);
                for (int i = 0; i < n; ++i)
                {
                    float sec = static_cast<float>(i) / kSampleRate;
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::exp(-t * 8.5f);
                    float metal = std::sin(pi2 * 1480.0f * sec) * 0.35f
                                + std::sin(pi2 * 2310.0f * sec) * 0.30f
                                + std::sin(pi2 * 3890.0f * sec) * 0.20f
                                + RandNoise(seed) * std::exp(-t * 24.0f) * 0.40f;
                    buf[i] = metal * env * 0.55f;
                }
                m_Clips[SoundId::SwordClash] = buf;
                m_Clips[SoundId::SwordDrop]  = std::move(buf);
            }
            {
                int n = static_cast<int>(kSampleRate * 0.45f);
                std::vector<float> buf(n);
                for (int i = 0; i < n; ++i)
                {
                    float sec = static_cast<float>(i) / kSampleRate;
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float env = std::exp(-t * 5.2f);
                    float ring = std::sin(pi2 * 1760.0f * sec) * 0.42f
                               + std::sin(pi2 * 2637.0f * sec) * 0.35f
                               + std::sin(pi2 * 4186.0f * sec) * 0.22f;
                    buf[i] = ring * env * 0.58f;
                }
                m_Clips[SoundId::ParryRing] = buf;
                m_Clips[SoundId::SwordWrap] = std::move(buf);
            }
            {
                int n = static_cast<int>(kSampleRate * 0.65f);
                std::vector<float> buf(n);
                for (int i = 0; i < n; ++i)
                {
                    float sec = static_cast<float>(i) / kSampleRate;
                    float t = static_cast<float>(i) / static_cast<float>(n);
                    float steel = (std::sin(pi2 * 2100.0f * sec) * 0.35f + std::sin(pi2 * 3400.0f * sec) * 0.25f) * std::exp(-t * 14.0f);
                    float tear  = RandNoise(seed) * std::exp(-t * 8.0f) * 0.55f;
                    float boom  = std::sin(pi2 * (72.0f * std::exp(-t * 2.5f)) * sec) * std::exp(-t * 4.5f) * 0.85f;
                    buf[i] = std::max(-1.0f, std::min(1.0f, (steel + tear + boom) * 0.85f));
                }
                m_Clips[SoundId::FinisherPierce] = std::move(buf);
            }
        }
    };
}