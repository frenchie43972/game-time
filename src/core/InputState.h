#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace gt {

// Controller state for each port. Written by the UI thread, read by the emulation thread.
//
// Buttons are a bitmask of libretro joypad IDs (RETRO_DEVICE_ID_JOYPAD_*, bits
// 0-15) plus four virtual bits for pushing the right stick from keys (N64 C
// buttons). Sticks hold raw analog values from a gamepad.
class InputState {
public:
    static constexpr int kPorts = 2;
    static constexpr unsigned kButtonBits = 20;
    // Virtual buttons: the right stick pushed fully in one direction.
    static constexpr unsigned kRightStickUp = 16;
    static constexpr unsigned kRightStickDown = 17;
    static constexpr unsigned kRightStickLeft = 18;
    static constexpr unsigned kRightStickRight = 19;

    void setButton(int port, unsigned id, bool down)
    {
        if (port < 0 || port >= kPorts || id >= kButtonBits)
            return;
        const auto bit = uint32_t(1u << id);
        if (down)
            m_buttons[size_t(port)].fetch_or(bit, std::memory_order_relaxed);
        else
            m_buttons[size_t(port)].fetch_and(~bit, std::memory_order_relaxed);
    }

    uint32_t buttons(int port) const
    {
        if (port < 0 || port >= kPorts)
            return 0;
        return m_buttons[size_t(port)].load(std::memory_order_relaxed);
    }

    bool button(int port, unsigned id) const { return id < kButtonBits && (buttons(port) >> id) & 1u; }

    // stick: 0 left, 1 right. axis: 0 x (right is positive), 1 y (down is positive).
    void setAxis(int port, int stick, int axis, int16_t value)
    {
        if (port >= 0 && port < kPorts && stick >= 0 && stick < 2 && axis >= 0 && axis < 2)
            m_axes[size_t(port * 4 + stick * 2 + axis)].store(value, std::memory_order_relaxed);
    }
    int16_t axis(int port, int stick, int axis) const
    {
        if (port < 0 || port >= kPorts || stick < 0 || stick > 1 || axis < 0 || axis > 1)
            return 0;
        return m_axes[size_t(port * 4 + stick * 2 + axis)].load(std::memory_order_relaxed);
    }

    // Systems with an analog stick and little use for a D-pad (N64): the D-pad
    // (arrow keys) pushes the left stick instead of pressing the D-pad.
    void setDpadAsLeftStick(bool on) { m_dpadAsStick.store(on, std::memory_order_relaxed); }
    bool dpadAsLeftStick() const { return m_dpadAsStick.load(std::memory_order_relaxed); }

    // Stick value the core sees: the gamepad's stick, or full deflection from
    // digital buttons (D-pad for the left stick in N64 mode, the virtual
    // right-stick buttons for the right one) when the stick is at rest.
    int16_t stickValue(int port, int stick, int axis) const
    {
        constexpr int kRest = 8000;
        const int16_t raw = this->axis(port, stick, axis);
        if (raw > kRest || raw < -kRest)
            return raw;
        unsigned minus = 0, plus = 0;
        if (stick == 0) {
            if (!dpadAsLeftStick())
                return raw;
            minus = axis == 0 ? 6 : 4; // RETRO_DEVICE_ID_JOYPAD_LEFT / UP
            plus = axis == 0 ? 7 : 5;  // RIGHT / DOWN
        } else {
            minus = axis == 0 ? kRightStickLeft : kRightStickUp;
            plus = axis == 0 ? kRightStickRight : kRightStickDown;
        }
        const int digital = (button(port, plus) ? 0x7fff : 0) - (button(port, minus) ? 0x7fff : 0);
        return digital != 0 ? int16_t(digital) : raw;
    }

    void clear()
    {
        for (auto &b : m_buttons)
            b.store(0, std::memory_order_relaxed);
        for (auto &a : m_axes)
            a.store(0, std::memory_order_relaxed);
    }

private:
    std::array<std::atomic<uint32_t>, kPorts> m_buttons{};
    std::array<std::atomic<int16_t>, kPorts * 4> m_axes{};
    std::atomic<bool> m_dpadAsStick{false};
};

} // namespace gt
