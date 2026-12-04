#pragma once

#include <cstddef>
#include <cstdint>

namespace gt {

// Where emulated audio goes. Implemented with SDL in the app; faked in tests.
// All methods are called from the emulation thread.
class AudioSink {
public:
    virtual ~AudioSink() = default;

    virtual bool open(double sampleRate) = 0;
    virtual void close() = 0;
    // Interleaved stereo int16 samples; `frames` = number of L/R pairs.
    virtual void push(const int16_t *samples, size_t frames) = 0;
    virtual void clear() = 0;
    virtual void setPaused(bool paused) = 0;
};

} // namespace gt
