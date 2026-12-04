#include "input/InputMixer.h"

namespace gt {

void InputMixer::setButton(int source, int port, unsigned id, bool down)
{
    if (id >= InputState::kButtonBits)
        return;
    Entry &e = m_sources[source];
    if (e.port != port) { // a source moved to another port: drop what it held on the old one
        e.buttons = 0;
        e.port = port;
    }
    const auto bit = uint32_t(1u << id);
    e.buttons = down ? (e.buttons | bit) : (e.buttons & ~bit);
}

void InputMixer::releaseSource(int source)
{
    m_sources.remove(source);
}

uint32_t InputMixer::buttons(int port) const
{
    uint32_t mask = 0;
    for (const Entry &e : m_sources)
        if (e.port == port)
            mask |= e.buttons;
    return mask;
}

void InputMixer::apply(InputState &state) const
{
    for (int port = 0; port < InputState::kPorts; ++port) {
        const uint32_t want = buttons(port);
        const uint32_t have = state.buttons(port);
        const uint32_t diff = want ^ have;
        for (unsigned id = 0; id < InputState::kButtonBits; ++id)
            if (diff & (1u << id))
                state.setButton(port, id, (want >> id) & 1u);
    }
}

} // namespace gt
