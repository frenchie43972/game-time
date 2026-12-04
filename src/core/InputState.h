#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace gt {

// Button state for each controller port, as a bitmask of libretro joypad IDs
// (RETRO_DEVICE_ID_JOYPAD_*). Written by the UI thread, read by the emulation thread.
class InputState {
public:
    static constexpr int kPorts = 2;

    void setButton(int port, unsigned id, bool down)
    {
        if (port < 0 || port >= kPorts || id >= 16)
            return;
        const auto bit = uint16_t(1u << id);
        if (down)
            m_buttons[size_t(port)].fetch_or(bit, std::memory_order_relaxed);
        else
            m_buttons[size_t(port)].fetch_and(uint16_t(~bit), std::memory_order_relaxed);
    }

    uint16_t buttons(int port) const
    {
        if (port < 0 || port >= kPorts)
            return 0;
        return m_buttons[size_t(port)].load(std::memory_order_relaxed);
    }

    bool button(int port, unsigned id) const { return id < 16 && (buttons(port) >> id) & 1u; }

    void clear()
    {
        for (auto &b : m_buttons)
            b.store(0, std::memory_order_relaxed);
    }

private:
    std::array<std::atomic<uint16_t>, kPorts> m_buttons{};
};

} // namespace gt
