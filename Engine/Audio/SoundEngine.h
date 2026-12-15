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
        SwingLight, SwingHeavy, HitFlesh, HitHeavy, Punch, Punch2, Kick,
        SwordClash, ParryRing, SwordDrop, SwordWrap,
        GruntArjuna, GruntKarna, FootstepDust, SuryaBeam, PashupataCharge, FinisherPierce
    };

    enum class AudioMixState
    {
        NormalCombat,
        ResurrectionSilence,
        KarnaAscension,
        KarnaWrath,
        ArjunaPashupata,
        BothWrath,
        FinisherCutscene
    };

    class SoundEngine
    {
    public:
        bool Initialize()
        {
            if (m_Initialized) return true;

#ifdef __EMSCRIPTEN__
            // Larger buffer prevents WebAudio underruns/crackling on the browser main thread
            SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "2048");
#endif

            if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
            {
                std::cerr << "[Audio] SDL_InitSubSystem(AUDIO) failed: " << SDL_GetError() << "\n";
                return false;
            }

            SDL_AudioSpec spec{};
            spec.format = SDL_AUDIO_F32;
            spec.channels = 1;
            spec.freq = kSampleRate;

            // Open ONE shared playback device instead of 19 separate devices
            m_DeviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
            if (m_DeviceId == 0)
            {
                std::cerr << "[Audio] SDL_OpenAudioDevice failed: " << SDL_GetError() << "\n";
                return false;
            }

            auto createBoundStream = [&](float initialGain) -> SDL_AudioStream* {
                SDL_AudioStream* s = SDL_CreateAudioStream(&spec, &spec);
                if (s)
                {
                    SDL_SetAudioStreamGain(s, initialGain);
                    SDL_BindAudioStream(m_DeviceId, s);
                }
                return s;
            };

            for (auto& stream : m_Streams)
                stream = createBoundStream(1.0f);

            m_BgmStream      = createBoundStream(m_BgmGain * m_MusicVolume);
            m_KarnaBgStream  = createBoundStream(0.0f);
            m_ArjunaBgStream = createBoundStream(0.0f);
            m_VoiceStream    = createBoundStream(1.0f);
            m_CrowdStream    = createBoundStream(0.0f);

            SDL_ResumeAudioDevice(m_DeviceId);

            GenerateProceduralSounds();

            // SwingLight & SwingHeavy intentionally stay on the procedural air whoosh
            // so sword_clash.wav only plays on actual blade contact.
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

            if (!m_HasCustom[SoundId::ParryRing] && m_HasCustom[SoundId::SwordClash])
                m_Clips[SoundId::ParryRing] = m_Clips[SoundId::SwordClash];

            if (LoadWavFile("Assets/Audio/bgm.wav", m_BgmBuffer))
                std::cout << "[Audio] Loaded looping BGM: Assets/Audio/bgm.wav\n";
            if (LoadWavFile("Assets/Audio/karn_bg.wav", m_KarnaBgBuffer))
                std::cout << "[Audio] Loaded Karna theme: Assets/Audio/karn_bg.wav\n";
            if (LoadWavFile("Assets/Audio/arjuna_bg.wav", m_ArjunaBgBuffer))
                std::cout << "[Audio] Loaded Arjuna theme: Assets/Audio/arjuna_bg.wav\n";

            m_Initialized = true;
            return true;
        }

        void AdjustMusicVolume(float delta)
        {
            m_MusicVolume = std::max(0.0f, std::min(1.0f, m_MusicVolume + delta));
            if (m_MusicVolume > 0.01f) m_MusicMuted = false;
            ApplyMusicGainsNow();
        }

        void AdjustSfxVolume(float delta)
        {
            m_SfxVolume = std::max(0.0f, std::min(1.0f, m_SfxVolume + delta));
        }

        void ToggleMusicMute()
        {
            m_MusicMuted = !m_MusicMuted;
            ApplyMusicGainsNow();
        }

        bool IsMusicMuted() const       { return m_MusicMuted; }
        float GetMusicVolume() const    { return (m_MusicMuted || m_StoryMuteBgm) ? 0.0f : m_MusicVolume; }
        float GetRawMusicVolume() const { return m_MusicVolume; }
        float GetSfxVolume() const      { return m_SfxVolume; }
        bool HasCustomSound(SoundId id) const { auto it = m_HasCustom.find(id); return it != m_HasCustom.end() && it->second; }

        void SetMixState(AudioMixState state) { m_MixState = state; }

        void PlayVoiceFile(const std::string& path)
        {
            if (!m_Initialized || !m_VoiceStream) return;
            StopVoice();
            std::vector<float> samples;
            if (LoadWavFile(path, samples) && !samples.empty())
            {
                m_SfxDuckTimer = static_cast<float>(samples.size()) / static_cast<float>(kSampleRate);
                SDL_SetAudioStreamGain(m_VoiceStream, 2.20f * m_SfxVolume);
                SDL_PutAudioStreamData(m_VoiceStream, samples.data(), static_cast<int>(samples.size() * sizeof(float)));
            }
        }

        bool IsVoicePlaying() const { return m_Initialized && m_VoiceStream != nullptr && SDL_GetAudioStreamQueued(m_VoiceStream) > 0; }

        void StopVoice()
        {
            if (m_VoiceStream) SDL_ClearAudioStream(m_VoiceStream);
            m_SfxDuckTimer = 0.0f;
        }

        void SetStoryMuteBgm(bool mute) { m_StoryMuteBgm = mute; if (mute) { if (m_BgmStream) { SDL_SetAudioStreamGain(m_BgmStream, 0.0f); SDL_ClearAudioStream(m_BgmStream); } if (m_KarnaBgStream) { SDL_SetAudioStreamGain(m_KarnaBgStream, 0.0f); SDL_ClearAudioStream(m_KarnaBgStream); } if (m_ArjunaBgStream) { SDL_SetAudioStreamGain(m_ArjunaBgStream, 0.0f); SDL_ClearAudioStream(m_ArjunaBgStream); } } }

        void AppendCrowdLoopChunk()
        {
            if (!m_Initialized || !m_CrowdStream || m_CrowdBuffer.empty()) return;
            // Smooth ~40ms end-to-start crossfade so looping 35s crowd audio has no audible break
            const size_t xfade = std::min<size_t>(static_cast<size_t>(kSampleRate * 0.04f), m_CrowdBuffer.size() / 8);
            std::vector<float> chunk = m_CrowdBuffer;
            for (size_t i = 0; i < xfade; ++i)
            {
                float t = static_cast<float>(i) / static_cast<float>(xfade);
                size_t endIdx = chunk.size() - xfade + i;
                chunk[endIdx] = chunk[endIdx] * (1.0f - t) + m_CrowdBuffer[i] * t;
            }
            SDL_PutAudioStreamData(m_CrowdStream, chunk.data(), static_cast<int>(chunk.size() * sizeof(float)));
        }

        void StartStoryCrowd(const std::string& path, float initialGain = 0.05f)
        {
            if (!m_Initialized || !m_CrowdStream) return;
            StopStoryCrowd();
            if (LoadWavFile(path, m_CrowdBuffer) && !m_CrowdBuffer.empty())
            {
                m_CurrentCrowdGain = initialGain;
                SDL_SetAudioStreamGain(m_CrowdStream, m_CurrentCrowdGain * m_SfxVolume);
                AppendCrowdLoopChunk();
                AppendCrowdLoopChunk();
            }
        }

        void SetStoryCrowdGain(float targetGain)
        {
            if (!m_Initialized || !m_CrowdStream) return;
            if (!m_CrowdBuffer.empty() && SDL_GetAudioStreamQueued(m_CrowdStream) < static_cast<int>(kSampleRate * sizeof(float) * 4))
            {
                AppendCrowdLoopChunk();
            }
            m_CurrentCrowdGain += (targetGain - m_CurrentCrowdGain) * 0.08f;
            SDL_SetAudioStreamGain(m_CrowdStream, m_CurrentCrowdGain * m_SfxVolume);
        }

        void StopStoryCrowd()
        {
            if (m_CrowdStream) SDL_ClearAudioStream(m_CrowdStream);
            m_CrowdBuffer.clear();
            m_CurrentCrowdGain = 0.0f;
        }

        void RestartBgm()
        {
            if (!m_Initialized) return;
            StopKarnaTheme();
            StopArjunaTheme(false);
            m_MixState = AudioMixState::NormalCombat;
            m_BgmGain = 0.45f;
            if (m_BgmStream && !m_BgmBuffer.empty())
            {
                SDL_ClearAudioStream(m_BgmStream);
                SDL_PutAudioStreamData(m_BgmStream, m_BgmBuffer.data(), static_cast<int>(m_BgmBuffer.size() * sizeof(float)));
                SDL_SetAudioStreamGain(m_BgmStream, m_StoryMuteBgm ? 0.0f : (m_BgmGain * GetMusicVolume()));
            }
        }

        void StartKarnaTheme()
        {
            if (!m_Initialized || !m_KarnaBgStream || m_KarnaBgBuffer.empty()) return;
            m_KarnaBgActive = true;
            m_MixState = AudioMixState::KarnaAscension;
            m_BgmGain = 0.0f;
            if (m_BgmStream) { SDL_SetAudioStreamGain(m_BgmStream, m_StoryMuteBgm ? 0.0f : (0.0f)); }
            
            // Explicitly silence and clear Arjuna's theme so they never overlap
            if (m_ArjunaBgStream)
            {
                SDL_SetAudioStreamGain(m_ArjunaBgStream, m_StoryMuteBgm ? 0.0f : (0.0f));
                SDL_ClearAudioStream(m_ArjunaBgStream);
            }
            m_ArjunaBgActive = false;

            SDL_ClearAudioStream(m_KarnaBgStream);
            SDL_PutAudioStreamData(m_KarnaBgStream, m_KarnaBgBuffer.data(), static_cast<int>(m_KarnaBgBuffer.size() * sizeof(float)));
            SDL_SetAudioStreamGain(m_KarnaBgStream, m_StoryMuteBgm ? 0.0f : (0.85f * GetMusicVolume()));
        }

        void StopKarnaTheme()
        {
            if (!m_Initialized) return;
            m_KarnaBgActive = false;
            if (m_KarnaBgStream)
            {
                SDL_SetAudioStreamGain(m_KarnaBgStream, m_StoryMuteBgm ? 0.0f : (0.0f));
                SDL_ClearAudioStream(m_KarnaBgStream);
            }
            if (m_MixState == AudioMixState::KarnaAscension || m_MixState == AudioMixState::KarnaWrath || m_MixState == AudioMixState::ResurrectionSilence)
                m_MixState = m_ArjunaBgActive ? AudioMixState::ArjunaPashupata : AudioMixState::NormalCombat;
        }

        void StartArjunaTheme()
        {
            if (!m_Initialized) return;
            m_MixState = AudioMixState::ArjunaPashupata;
            
            // Explicitly silence and clear Karna's theme so they never overlap
            if (m_KarnaBgStream)
            {
                SDL_SetAudioStreamGain(m_KarnaBgStream, m_StoryMuteBgm ? 0.0f : (0.0f));
                SDL_ClearAudioStream(m_KarnaBgStream);
            }
            m_KarnaBgActive = false;

            if (m_ArjunaBgStream && !m_ArjunaBgBuffer.empty())
            {
                m_ArjunaBgActive = true;
                SDL_ClearAudioStream(m_ArjunaBgStream);
                SDL_PutAudioStreamData(m_ArjunaBgStream, m_ArjunaBgBuffer.data(), static_cast<int>(m_ArjunaBgBuffer.size() * sizeof(float)));
                SDL_SetAudioStreamGain(m_ArjunaBgStream, m_StoryMuteBgm ? 0.0f : (0.85f * GetMusicVolume()));
            }
            else
            {
                Play(SoundId::PashupataCharge, 0.90f);
            }
        }

        void StopArjunaTheme(bool karnaWrathStillActive = false)
        {
            if (!m_Initialized) return;
            m_ArjunaBgActive = false;
            if (m_ArjunaBgStream)
            {
                SDL_SetAudioStreamGain(m_ArjunaBgStream, m_StoryMuteBgm ? 0.0f : (0.0f));
                SDL_ClearAudioStream(m_ArjunaBgStream);
            }
            if (m_MixState == AudioMixState::ArjunaPashupata || m_MixState == AudioMixState::BothWrath)
                m_MixState = karnaWrathStillActive ? AudioMixState::KarnaWrath : AudioMixState::NormalCombat;
        }

        void UpdateMusic(float deltaTime, bool isPaused)
        {
            if (!m_Initialized || m_DeviceId == 0) return;
            if (m_StoryMuteBgm) { if (m_BgmStream) { SDL_SetAudioStreamGain(m_BgmStream, 0.0f); SDL_ClearAudioStream(m_BgmStream); } if (m_KarnaBgStream) { SDL_SetAudioStreamGain(m_KarnaBgStream, 0.0f); SDL_ClearAudioStream(m_KarnaBgStream); } if (m_ArjunaBgStream) { SDL_SetAudioStreamGain(m_ArjunaBgStream, 0.0f); SDL_ClearAudioStream(m_ArjunaBgStream); } return; }

            if (isPaused)
            {
                SDL_PauseAudioDevice(m_DeviceId);
                return;
            }
            SDL_ResumeAudioDevice(m_DeviceId);

            if (m_SfxDuckTimer > 0.0f) m_SfxDuckTimer = std::max(0.0f, m_SfxDuckTimer - deltaTime);
            float duckFactor = (m_SfxDuckTimer > 0.0f) ? 0.65f : 1.0f;
            float musicMaster = GetMusicVolume();

            float targetBgmGain    = 0.45f * duckFactor;
            float targetKarnaGain  = 0.0f;
            float targetArjunaGain = 0.0f;

            if (m_MixState == AudioMixState::ResurrectionSilence)    { targetBgmGain = 0.0f; }
            else if (m_MixState == AudioMixState::KarnaAscension)    { targetBgmGain = 0.0f; targetKarnaGain = 0.85f; }
            else if (m_MixState == AudioMixState::KarnaWrath)        { targetBgmGain = 0.0f; targetKarnaGain = 0.65f * duckFactor; }
            else if (m_MixState == AudioMixState::ArjunaPashupata)   { targetBgmGain = 0.0f; targetArjunaGain = 0.85f * duckFactor; }
            else if (m_MixState == AudioMixState::BothWrath)         { targetBgmGain = 0.52f * duckFactor; targetKarnaGain = 0.0f; targetArjunaGain = 0.0f; }
            else if (m_MixState == AudioMixState::FinisherCutscene)  { targetBgmGain = 0.12f * duckFactor; }

            m_BgmGain    += (targetBgmGain    - m_BgmGain)    * (1.0f - std::exp(-5.0f * deltaTime));
            m_KarnaGain  += (targetKarnaGain  - m_KarnaGain)  * (1.0f - std::exp(-3.5f * deltaTime));
            m_ArjunaGain += (targetArjunaGain - m_ArjunaGain) * (1.0f - std::exp(-4.5f * deltaTime));

            if (m_BgmStream && !m_BgmBuffer.empty())
            {
                float finalBgm = m_BgmGain * musicMaster;
                SDL_SetAudioStreamGain(m_BgmStream, m_StoryMuteBgm ? 0.0f : (finalBgm));
                if (finalBgm > 0.002f && SDL_GetAudioStreamQueued(m_BgmStream) < static_cast<int>(kSampleRate * sizeof(float)))
                    SDL_PutAudioStreamData(m_BgmStream, m_BgmBuffer.data(), static_cast<int>(m_BgmBuffer.size() * sizeof(float)));
            }

            if (m_KarnaBgStream)
            {
                float finalKarna = m_KarnaGain * musicMaster;
                SDL_SetAudioStreamGain(m_KarnaBgStream, m_StoryMuteBgm ? 0.0f : (finalKarna));
                if (m_KarnaBgActive && SDL_GetAudioStreamQueued(m_KarnaBgStream) <= 0) m_KarnaBgActive = false;
                if (finalKarna <= 0.005f && !m_KarnaBgActive) SDL_ClearAudioStream(m_KarnaBgStream);
            }

            if (m_ArjunaBgStream)
            {
                float finalArjuna = m_ArjunaGain * musicMaster;
                SDL_SetAudioStreamGain(m_ArjunaBgStream, m_StoryMuteBgm ? 0.0f : (finalArjuna));
                if (m_ArjunaBgActive && SDL_GetAudioStreamQueued(m_ArjunaBgStream) <= 0) m_ArjunaBgActive = false;
                if (finalArjuna <= 0.005f && !m_ArjunaBgActive) SDL_ClearAudioStream(m_ArjunaBgStream);
            }
        }

        void Play(SoundId id, float volume = 1.0f)
        {
            if (!m_Initialized || m_SfxVolume <= 0.001f) return;
            if (id == SoundId::SuryaBeam && m_KarnaBgActive && !m_KarnaBgBuffer.empty()) return;
            if (id == SoundId::HitHeavy || id == SoundId::SwordClash || id == SoundId::ParryRing || id == SoundId::FinisherPierce)
                m_SfxDuckTimer = (id == SoundId::FinisherPierce) ? 1.20f : 0.30f;

            auto it = m_Clips.find(id);
            if (it == m_Clips.end() || it->second.empty()) return;
            PlayBuffer(it->second, volume * m_SfxVolume);
        }

        void Shutdown()
        {
            if (!m_Initialized) return;
            for (auto& stream : m_Streams) { if (stream) { SDL_DestroyAudioStream(stream); stream = nullptr; } }
            if (m_BgmStream)      { SDL_DestroyAudioStream(m_BgmStream);      m_BgmStream = nullptr; }
            if (m_KarnaBgStream)  { SDL_DestroyAudioStream(m_KarnaBgStream);  m_KarnaBgStream = nullptr; }
            if (m_ArjunaBgStream) { SDL_DestroyAudioStream(m_ArjunaBgStream); m_ArjunaBgStream = nullptr; }
            if (m_VoiceStream)    { SDL_DestroyAudioStream(m_VoiceStream);    m_VoiceStream = nullptr; }
            if (m_CrowdStream)    { SDL_DestroyAudioStream(m_CrowdStream);    m_CrowdStream = nullptr; }
            if (m_DeviceId != 0)  { SDL_CloseAudioDevice(m_DeviceId);         m_DeviceId = 0; }
            m_Clips.clear(); m_HasCustom.clear();
            m_BgmBuffer.clear(); m_KarnaBgBuffer.clear(); m_ArjunaBgBuffer.clear(); m_CrowdBuffer.clear();
            m_Initialized = false;
        }

    private:
        static constexpr int kSampleRate = 44100;
#ifdef __EMSCRIPTEN__
        static constexpr size_t kSfxPoolSize = 6;
#else
        static constexpr size_t kSfxPoolSize = 16;
#endif
        SDL_AudioDeviceID m_DeviceId = 0;
        std::array<SDL_AudioStream*, kSfxPoolSize> m_Streams{};
        size_t m_NextStream = 0;

        SDL_AudioStream* m_BgmStream = nullptr;
        SDL_AudioStream* m_KarnaBgStream = nullptr;
        SDL_AudioStream* m_ArjunaBgStream = nullptr;
        SDL_AudioStream* m_VoiceStream = nullptr;
        SDL_AudioStream* m_CrowdStream = nullptr;
        bool m_StoryMuteBgm = false;
        float m_CurrentCrowdGain = 0.0f;
        std::vector<float> m_BgmBuffer, m_KarnaBgBuffer, m_ArjunaBgBuffer, m_CrowdBuffer;

        AudioMixState m_MixState = AudioMixState::NormalCombat;
        bool m_KarnaBgActive = false, m_ArjunaBgActive = false;
        float m_BgmGain = 0.45f, m_KarnaGain = 0.0f, m_ArjunaGain = 0.0f, m_SfxDuckTimer = 0.0f;
        float m_MusicVolume = 0.80f, m_SfxVolume = 1.00f;
        bool m_MusicMuted = false;

        std::unordered_map<SoundId, std::vector<float>> m_Clips;
        std::unordered_map<SoundId, bool> m_HasCustom;
        bool m_Initialized = false;

        void ApplyMusicGainsNow()
        {
            float master = GetMusicVolume();
            if (m_BgmStream)      SDL_SetAudioStreamGain(m_BgmStream, m_StoryMuteBgm ? 0.0f : (m_BgmGain * master));
            if (m_KarnaBgStream)  SDL_SetAudioStreamGain(m_KarnaBgStream, m_StoryMuteBgm ? 0.0f : (m_KarnaGain * master));
            if (m_ArjunaBgStream) SDL_SetAudioStreamGain(m_ArjunaBgStream, m_StoryMuteBgm ? 0.0f : (m_ArjunaGain * master));
        }

        void PlayBuffer(const std::vector<float>& src, float volume)
        {
            SDL_AudioStream* stream = nullptr;
            for (size_t i = 0; i < m_Streams.size(); ++i)
            {
                size_t idx = (m_NextStream + i) % m_Streams.size();
                if (m_Streams[idx] && SDL_GetAudioStreamQueued(m_Streams[idx]) == 0)
                {
                    stream = m_Streams[idx];
                    m_NextStream = (idx + 1) % m_Streams.size();
                    break;
                }
            }
            if (!stream)
            {
                stream = m_Streams[m_NextStream];
                m_NextStream = (m_NextStream + 1) % m_Streams.size();
            }
            if (!stream) return;

            SDL_ClearAudioStream(stream);
            SDL_SetAudioStreamGain(stream, volume);
            SDL_PutAudioStreamData(stream, src.data(), static_cast<int>(src.size() * sizeof(float)));
        }

        bool LoadWavFile(const std::string& path, std::vector<float>& outSamples)
        {
            SDL_AudioSpec srcSpec{}; Uint8* srcData = nullptr; Uint32 srcLen = 0;
            if (!SDL_LoadWAV(path.c_str(), &srcSpec, &srcData, &srcLen)) return false;

            SDL_AudioSpec dstSpec{ SDL_AUDIO_F32, 1, kSampleRate };
            Uint8* dstData = nullptr; int dstLen = 0;
            bool ok = SDL_ConvertAudioSamples(&srcSpec, srcData, static_cast<int>(srcLen), &dstSpec, &dstData, &dstLen);
            SDL_free(srcData);
            if (!ok || !dstData || dstLen <= 0) { if (dstData) SDL_free(dstData); return false; }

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
                m_HasCustom[id] = true;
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

            // Crisp air whoosh for light swings (J / K / Backflip)
            { int n = static_cast<int>(kSampleRate * 0.14f); std::vector<float> buf(n); float lp = 0.0f;
              for (int i = 0; i < n; ++i) { float t = (float)i / n; lp += (0.05f + (1.0f - t) * 0.22f) * (RandNoise(seed) - lp); buf[i] = lp * std::sin(t * 3.14159f) * (1.0f - t * 0.4f) * 0.48f; }
              m_Clips[SoundId::SwingLight] = std::move(buf); }
            // Deeper air whoosh for heavy swings
            { int n = static_cast<int>(kSampleRate * 0.22f); std::vector<float> buf(n); float lp = 0.0f;
              for (int i = 0; i < n; ++i) { float t = (float)i / n; lp += (0.03f + (1.0f - t) * 0.15f) * (RandNoise(seed) - lp); buf[i] = lp * std::sin(t * 3.14159f) * 0.55f; }
              m_Clips[SoundId::SwingHeavy] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 0.14f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n; buf[i] = (std::sin(pi2 * (120.0f * std::exp(-t * 4.0f)) * sec) * 0.65f + RandNoise(seed) * std::exp(-t * 18.0f) * 0.45f) * std::exp(-t * 9.0f) * 0.72f; }
              m_Clips[SoundId::HitFlesh] = buf; m_Clips[SoundId::Punch] = buf; m_Clips[SoundId::Punch2] = buf; m_Clips[SoundId::Kick] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 0.24f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n; buf[i] = (std::sin(pi2 * (95.0f * std::exp(-t * 3.5f)) * sec) * 0.78f + RandNoise(seed) * std::exp(-t * 12.0f) * 0.42f) * std::exp(-t * 6.5f) * 0.85f; }
              m_Clips[SoundId::HitHeavy] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 0.28f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n; buf[i] = (std::sin(pi2 * 1480.0f * sec) * 0.35f + std::sin(pi2 * 2310.0f * sec) * 0.30f + RandNoise(seed) * std::exp(-t * 24.0f) * 0.40f) * std::exp(-t * 8.5f) * 0.55f; }
              m_Clips[SoundId::SwordClash] = buf; m_Clips[SoundId::SwordDrop] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 0.45f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n; buf[i] = (std::sin(pi2 * 1760.0f * sec) * 0.42f + std::sin(pi2 * 2637.0f * sec) * 0.35f) * std::exp(-t * 5.2f) * 0.58f; }
              m_Clips[SoundId::ParryRing] = buf; m_Clips[SoundId::SwordWrap] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 1.30f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n, f0 = 155.0f + t * 230.0f; buf[i] = (std::sin(pi2 * f0 * sec) * 0.40f + std::sin(pi2 * f0 * 1.5f * sec) * 0.28f) * std::sin(t * 3.14159f) * 0.58f; }
              m_Clips[SoundId::PashupataCharge] = std::move(buf); }
            { int n = static_cast<int>(kSampleRate * 0.65f); std::vector<float> buf(n);
              for (int i = 0; i < n; ++i) { float sec = (float)i / kSampleRate, t = (float)i / n;
                float v = (std::sin(pi2 * 2100.0f * sec) * 0.35f * std::exp(-t * 14.0f) + RandNoise(seed) * std::exp(-t * 8.0f) * 0.55f + std::sin(pi2 * (72.0f * std::exp(-t * 2.5f)) * sec) * std::exp(-t * 4.5f) * 0.85f) * 0.85f;
                buf[i] = std::max(-1.0f, std::min(1.0f, v)); }
              m_Clips[SoundId::FinisherPierce] = std::move(buf); }
        }
    };
}
