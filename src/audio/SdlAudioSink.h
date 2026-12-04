#pragma once

#include "core/AudioSink.h"

#include <atomic>

struct SDL_AudioStream;

// Plays emulated audio through SDL3.
//
// Dynamic rate control: the emulator and the sound card run on different
// clocks, so the playback speed is nudged by up to ±0.5% to keep the queue
// near its target. Too little queued -> crackles; too much -> audio lag.
class SdlAudioSink final : public gt::AudioSink {
public:
    ~SdlAudioSink() override;

    bool open(double sampleRate) override;
    void close() override;
    void push(const int16_t *samples, size_t frames) override;
    void clear() override;
    void setPaused(bool paused) override;

    // 0.0 (silent) to 1.0. Safe to call from any thread; applied on the next push.
    void setVolume(float volume) { m_volume = volume; }

private:
    SDL_AudioStream *m_stream = nullptr;
    int m_rate = 0;
    std::atomic<float> m_volume{1.0f};
    float m_appliedVolume = -1.0f;
};
