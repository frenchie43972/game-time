#include "SdlAudioSink.h"

#include <QtGlobal>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kTargetLatency = 0.064; // seconds of audio to keep queued
constexpr double kMaxLatency = 0.25;     // beyond this, drop the backlog
constexpr double kMaxRateAdjust = 0.005; // ±0.5% pitch change is inaudible
constexpr int kBytesPerFrame = 4;        // stereo int16
} // namespace

SdlAudioSink::~SdlAudioSink()
{
    close();
}

bool SdlAudioSink::open(double sampleRate)
{
    close();
    m_rate = int(std::lround(sampleRate));
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, m_rate};
    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!m_stream) {
        qWarning("Couldn't open audio device: %s", SDL_GetError());
        return false;
    }
    SDL_ResumeAudioStreamDevice(m_stream); // streams opened this way start paused
    m_appliedVolume = -1.0f;               // re-apply volume to the new stream
    return true;
}

void SdlAudioSink::close()
{
    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }
}

void SdlAudioSink::push(const int16_t *samples, size_t frames)
{
    if (!m_stream || frames == 0)
        return;

    const float volume = m_volume.load();
    if (volume != m_appliedVolume) {
        SDL_SetAudioStreamGain(m_stream, volume);
        m_appliedVolume = volume;
    }

    SDL_PutAudioStreamData(m_stream, samples, int(frames * kBytesPerFrame));

    const double queued = double(SDL_GetAudioStreamQueued(m_stream)) / kBytesPerFrame;
    if (queued > m_rate * kMaxLatency) {
        SDL_ClearAudioStream(m_stream);
        return;
    }
    const double target = m_rate * kTargetLatency;
    const double error = std::clamp((queued - target) / target, -1.0, 1.0);
    // More than the target queued -> play slightly faster, and vice versa.
    SDL_SetAudioStreamFrequencyRatio(m_stream, float(1.0 + kMaxRateAdjust * error));
}

void SdlAudioSink::clear()
{
    if (m_stream)
        SDL_ClearAudioStream(m_stream);
}

void SdlAudioSink::setPaused(bool paused)
{
    if (!m_stream)
        return;
    if (paused)
        SDL_PauseAudioStreamDevice(m_stream);
    else
        SDL_ResumeAudioStreamDevice(m_stream);
}
