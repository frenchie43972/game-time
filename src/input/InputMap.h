#pragma once

#include <QList>
#include <QString>
#include <QStringView>

#include <array>
#include <cstdint>
#include <optional>

class QSettings;

namespace gt {

// Everything a key or gamepad button can be bound to: the virtual controller's
// buttons, then the hotkeys. Order matters (it's the order the UI lists them in).
enum class Action : int {
    Up, Down, Left, Right, A, B, X, Y, L, R, L2, R2, L3, R3, Start, Select,
    RStickUp, RStickDown, RStickLeft, RStickRight,
    SaveState, LoadState, PrevSlot, NextSlot, FastForward, Rewind, Pause, NextDisc,
    ScaleMode, Fullscreen, GameMenu, Cheats, Quit,
    Count
};

// Gamepad controls in SDL's standard layout (Xbox names: South = A, East = B,
// West = X, North = Y). Triggers count as buttons once pressed halfway.
enum class PadControl : int {
    None = -1,
    South, East, West, North, Back, Guide, Start, LeftStick, RightStick,
    LeftShoulder, RightShoulder, DpadUp, DpadDown, DpadLeft, DpadRight,
    LeftTrigger, RightTrigger,
    Count
};

struct ActionInfo {
    const char *id;     // stable name used in settings.ini, e.g. "save_state"
    const char *label;  // shown in Settings > Controls
    bool hotkey;        // false: a button on the virtual controller
    bool hold;          // acts while held (fast-forward, rewind) instead of once per press
    int joypadId;       // RETRO_DEVICE_ID_JOYPAD_* for controller buttons, -1 for hotkeys
};

constexpr int kActionCount = int(Action::Count);
constexpr int kPadControlCount = int(PadControl::Count);

const ActionInfo &actionInfo(Action action);
std::optional<Action> actionFromId(QStringView id);
const char *padControlId(PadControl control); // "south", "left_trigger", ...
QString padControlLabel(PadControl control);  // "A", "LT", "D-pad up", ...
PadControl padControlFromId(QStringView id);
QString keyLabel(int qtKey);                  // "F2", "Enter", ...

// Keyboard and gamepad bindings, with defaults and persistence.
//
// Each action has at most one key and one gamepad control. On the keyboard a
// key belongs to one action. On a gamepad, controller buttons and hotkeys are
// separate: a hotkey fires only while the hotkey button (Back / Select / Share)
// is held, so the same pad button can be "B" in the game and "load state" with
// Back held.
class InputMap {
public:
    static constexpr PadControl kHotkeyModifier = PadControl::Back;

    InputMap() { resetDefaults(); }

    void resetDefaults();

    int key(Action action) const { return m_keys[size_t(action)]; }
    PadControl padControl(Action action) const { return m_pad[size_t(action)]; }

    // Bind a key (0 unbinds). Returns the action that had this key before, if any.
    std::optional<Action> setKey(Action action, int qtKey);
    // Bind a pad control (None unbinds). Returns the action in the same group
    // (controller buttons or hotkeys) that had it before, if any.
    std::optional<Action> setPadControl(Action action, PadControl control);

    std::optional<Action> actionForKey(int qtKey) const;
    // Controller buttons bound to this pad control.
    std::optional<Action> buttonForPad(PadControl control) const;
    // Hotkey bound to this pad control (fires with the hotkey button held).
    std::optional<Action> hotkeyForPad(PadControl control) const;

    // Reads/writes the [input] group. Missing entries keep their defaults.
    void load(QSettings &settings);
    void save(QSettings &settings) const;

    bool operator==(const InputMap &other) const = default;

private:
    std::array<int, kActionCount> m_keys{};
    std::array<PadControl, kActionCount> m_pad{};
};

} // namespace gt
