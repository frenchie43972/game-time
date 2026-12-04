#pragma once

#include "core/InputState.h"

#include <QHash>

#include <cstdint>

namespace gt {

// Combines several input sources (the keyboard, each gamepad) into the
// controller ports the core reads. A button is down while any source holding
// that port presses it, so letting go of a key doesn't cancel the same button
// held on a pad.
class InputMixer {
public:
    enum Source : int { Keyboard = 0, FirstPad = 1 }; // pads: FirstPad + index

    void setButton(int source, int port, unsigned id, bool down);
    void releaseSource(int source);
    void clear() { m_sources.clear(); }

    uint32_t buttons(int port) const;

    // Writes the combined buttons into `state`, touching only bits that differ.
    void apply(InputState &state) const;

private:
    struct Entry {
        int port = 0;
        uint32_t buttons = 0;
    };
    QHash<int, Entry> m_sources;
};

} // namespace gt
