#include "input/InputMixer.h"

namespace gt {

void InputMixer::setButton(int source, int port, unsigned id, bool down)
{
    if (id >= 16)
        return;
    Entry &e = m_sources[source];
    if (e.port != port) { // a source moved to another port: drop what it held on the old one
        e.buttons = 0;
        e.port = port;
    }
    const auto bit = uint16_t(1u << id);
    e.buttons = down ? uint16_t(e.buttons | bit) : uint16_t(e.buttons & ~bit);
}

void InputMixer::releaseSource(int source)
{
    m_sources.remove(source);
}

uint16_t InputMixer::buttons(int port) const
{
    uint16_t mask = 0;
    for (const Entry &e : m_sources)
        if (e.port == port)
            mask |= e.buttons;
    return mask;
}

void InputMixer::apply(InputState &state) const
{
    for (int port = 0; port < InputState::kPorts; ++port) {
        const uint16_t want = buttons(port);
        const uint16_t have = state.buttons(port);
        const uint16_t diff = want ^ have;
        for (unsigned id = 0; id < 16; ++id)
            if (diff & (1u << id))
                state.setButton(port, id, (want >> id) & 1u);
    }
}

} // namespace gt
