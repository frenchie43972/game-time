#include "input/InputMap.h"

#include <QKeySequence>
#include <QSettings>

#include <libretro.h>

namespace gt {

namespace {

const std::array<ActionInfo, kActionCount> kActions = {{
    {"up", "Up", false, false, RETRO_DEVICE_ID_JOYPAD_UP},
    {"down", "Down", false, false, RETRO_DEVICE_ID_JOYPAD_DOWN},
    {"left", "Left", false, false, RETRO_DEVICE_ID_JOYPAD_LEFT},
    {"right", "Right", false, false, RETRO_DEVICE_ID_JOYPAD_RIGHT},
    {"a", "A", false, false, RETRO_DEVICE_ID_JOYPAD_A},
    {"b", "B", false, false, RETRO_DEVICE_ID_JOYPAD_B},
    {"x", "X", false, false, RETRO_DEVICE_ID_JOYPAD_X},
    {"y", "Y", false, false, RETRO_DEVICE_ID_JOYPAD_Y},
    {"l", "L", false, false, RETRO_DEVICE_ID_JOYPAD_L},
    {"r", "R", false, false, RETRO_DEVICE_ID_JOYPAD_R},
    {"l2", "L2", false, false, RETRO_DEVICE_ID_JOYPAD_L2},
    {"r2", "R2", false, false, RETRO_DEVICE_ID_JOYPAD_R2},
    {"l3", "L3 (left stick click)", false, false, RETRO_DEVICE_ID_JOYPAD_L3},
    {"r3", "R3 (right stick click)", false, false, RETRO_DEVICE_ID_JOYPAD_R3},
    {"start", "Start", false, false, RETRO_DEVICE_ID_JOYPAD_START},
    {"select", "Select", false, false, RETRO_DEVICE_ID_JOYPAD_SELECT},
    // Right stick from keys (N64 C buttons); a gamepad's real right stick works too.
    {"rstick_up", "Right stick up (N64 C↑)", false, false, 16},
    {"rstick_down", "Right stick down (N64 C↓)", false, false, 17},
    {"rstick_left", "Right stick left (N64 C←)", false, false, 18},
    {"rstick_right", "Right stick right (N64 C→)", false, false, 19},
    {"save_state", "Save state", true, false, -1},
    {"load_state", "Load state", true, false, -1},
    {"prev_slot", "Previous state slot", true, false, -1},
    {"next_slot", "Next state slot", true, false, -1},
    {"fast_forward", "Fast-forward (hold)", true, true, -1},
    {"rewind", "Rewind (hold)", true, true, -1},
    {"pause", "Pause", true, false, -1},
    {"next_disc", "Next disc", true, false, -1},
    {"scale_mode", "Scaling mode", true, false, -1},
    {"fullscreen", "Full screen", true, false, -1},
    {"game_menu", "Game settings menu", true, false, -1},
    {"cheats", "Cheats", true, false, -1},
    {"quit", "Back to library", true, false, -1},
}};

struct PadName {
    const char *id;
    const char *label;
};

const std::array<PadName, kPadControlCount> kPadNames = {{
    {"south", "A"},
    {"east", "B"},
    {"west", "X"},
    {"north", "Y"},
    {"back", "Back"},
    {"guide", "Guide"},
    {"start", "Start"},
    {"left_stick", "LS click"},
    {"right_stick", "RS click"},
    {"left_shoulder", "LB"},
    {"right_shoulder", "RB"},
    {"dpad_up", "D-pad up"},
    {"dpad_down", "D-pad down"},
    {"dpad_left", "D-pad left"},
    {"dpad_right", "D-pad right"},
    {"left_trigger", "LT"},
    {"right_trigger", "RT"},
}};

} // namespace

const ActionInfo &actionInfo(Action action)
{
    return kActions[size_t(action)];
}

std::optional<Action> actionFromId(QStringView id)
{
    for (int i = 0; i < kActionCount; ++i)
        if (id == QLatin1StringView(kActions[size_t(i)].id))
            return Action(i);
    return std::nullopt;
}

const char *padControlId(PadControl control)
{
    if (control == PadControl::None || control == PadControl::Count)
        return "none";
    return kPadNames[size_t(control)].id;
}

QString padControlLabel(PadControl control)
{
    if (control == PadControl::None || control == PadControl::Count)
        return {};
    return QString::fromLatin1(kPadNames[size_t(control)].label);
}

PadControl padControlFromId(QStringView id)
{
    for (int i = 0; i < kPadControlCount; ++i)
        if (id == QLatin1StringView(kPadNames[size_t(i)].id))
            return PadControl(i);
    return PadControl::None;
}

QString keyLabel(int qtKey)
{
    switch (qtKey) {
    case 0: return {};
    case Qt::Key_Return: return QStringLiteral("Enter");
    case Qt::Key_Escape: return QStringLiteral("Esc");
    case Qt::Key_Shift: return QStringLiteral("Shift");
    case Qt::Key_Control: return QStringLiteral("Ctrl");
    case Qt::Key_Alt: return QStringLiteral("Alt");
    case Qt::Key_Up: return QStringLiteral("↑");
    case Qt::Key_Down: return QStringLiteral("↓");
    case Qt::Key_Left: return QStringLiteral("←");
    case Qt::Key_Right: return QStringLiteral("→");
    default: return QKeySequence(qtKey).toString(QKeySequence::NativeText);
    }
}

void InputMap::resetDefaults()
{
    m_keys.fill(0);
    m_pad.fill(PadControl::None);

    const auto bind = [this](Action a, int key, PadControl pad) {
        m_keys[size_t(a)] = key;
        m_pad[size_t(a)] = pad;
    };
    using P = PadControl;
    // Controller buttons. Pad layout follows the SNES: A on the right, B at the bottom.
    bind(Action::Up, Qt::Key_Up, P::DpadUp);
    bind(Action::Down, Qt::Key_Down, P::DpadDown);
    bind(Action::Left, Qt::Key_Left, P::DpadLeft);
    bind(Action::Right, Qt::Key_Right, P::DpadRight);
    bind(Action::A, Qt::Key_X, P::East);
    bind(Action::B, Qt::Key_Z, P::South);
    bind(Action::X, Qt::Key_S, P::North);
    bind(Action::Y, Qt::Key_A, P::West);
    bind(Action::L, Qt::Key_Q, P::LeftShoulder);
    bind(Action::R, Qt::Key_W, P::RightShoulder);
    bind(Action::L2, Qt::Key_E, P::LeftTrigger);
    bind(Action::R2, Qt::Key_R, P::RightTrigger);
    bind(Action::L3, 0, P::LeftStick);
    bind(Action::R3, 0, P::RightStick);
    bind(Action::Start, Qt::Key_Return, P::Start);
    bind(Action::Select, Qt::Key_Shift, P::Back);
    bind(Action::RStickUp, Qt::Key_I, P::None);
    bind(Action::RStickDown, Qt::Key_K, P::None);
    bind(Action::RStickLeft, Qt::Key_J, P::None);
    bind(Action::RStickRight, Qt::Key_L, P::None);
    // Hotkeys. On a pad these need Back held.
    bind(Action::SaveState, Qt::Key_F2, P::North);
    bind(Action::LoadState, Qt::Key_F4, P::West);
    bind(Action::PrevSlot, Qt::Key_F6, P::DpadLeft);
    bind(Action::NextSlot, Qt::Key_F7, P::DpadRight);
    bind(Action::FastForward, Qt::Key_Tab, P::RightShoulder);
    bind(Action::Rewind, Qt::Key_Backspace, P::LeftShoulder);
    bind(Action::Pause, Qt::Key_P, P::South);
    bind(Action::NextDisc, Qt::Key_F8, P::DpadDown);
    bind(Action::ScaleMode, Qt::Key_F3, P::None);
    bind(Action::Fullscreen, Qt::Key_F11, P::DpadUp);
    bind(Action::GameMenu, Qt::Key_F10, P::East);
    bind(Action::Cheats, Qt::Key_F9, P::None);
    bind(Action::Quit, Qt::Key_Escape, P::Start);
}

std::optional<Action> InputMap::setKey(Action action, int qtKey)
{
    if (qtKey == Qt::Key_Enter)
        qtKey = Qt::Key_Return; // the keypad Enter counts as Enter
    std::optional<Action> previous;
    if (qtKey != 0) {
        for (int i = 0; i < kActionCount; ++i) {
            if (Action(i) != action && m_keys[size_t(i)] == qtKey) {
                m_keys[size_t(i)] = 0;
                previous = Action(i);
            }
        }
    }
    m_keys[size_t(action)] = qtKey;
    return previous;
}

std::optional<Action> InputMap::setPadControl(Action action, PadControl control)
{
    std::optional<Action> previous;
    const bool hotkey = actionInfo(action).hotkey;
    if (control != PadControl::None) {
        for (int i = 0; i < kActionCount; ++i) {
            if (Action(i) != action && actionInfo(Action(i)).hotkey == hotkey && m_pad[size_t(i)] == control) {
                m_pad[size_t(i)] = PadControl::None;
                previous = Action(i);
            }
        }
    }
    m_pad[size_t(action)] = control;
    return previous;
}

std::optional<Action> InputMap::actionForKey(int qtKey) const
{
    if (qtKey == Qt::Key_Enter)
        qtKey = Qt::Key_Return;
    if (qtKey == 0)
        return std::nullopt;
    for (int i = 0; i < kActionCount; ++i)
        if (m_keys[size_t(i)] == qtKey)
            return Action(i);
    return std::nullopt;
}

std::optional<Action> InputMap::buttonForPad(PadControl control) const
{
    if (control == PadControl::None)
        return std::nullopt;
    for (int i = 0; i < kActionCount; ++i)
        if (!kActions[size_t(i)].hotkey && m_pad[size_t(i)] == control)
            return Action(i);
    return std::nullopt;
}

std::optional<Action> InputMap::hotkeyForPad(PadControl control) const
{
    if (control == PadControl::None || control == kHotkeyModifier)
        return std::nullopt;
    for (int i = 0; i < kActionCount; ++i)
        if (kActions[size_t(i)].hotkey && m_pad[size_t(i)] == control)
            return Action(i);
    return std::nullopt;
}

void InputMap::load(QSettings &settings)
{
    resetDefaults();
    settings.beginGroup(QStringLiteral("input"));
    for (int i = 0; i < kActionCount; ++i) {
        const QString id = QString::fromLatin1(kActions[size_t(i)].id);
        const QVariant key = settings.value(QStringLiteral("key_") + id);
        if (key.isValid())
            m_keys[size_t(i)] = key.toInt();
        const QVariant pad = settings.value(QStringLiteral("pad_") + id);
        if (pad.isValid())
            m_pad[size_t(i)] = padControlFromId(pad.toString());
    }
    settings.endGroup();
}

void InputMap::save(QSettings &settings) const
{
    settings.beginGroup(QStringLiteral("input"));
    for (int i = 0; i < kActionCount; ++i) {
        const QString id = QString::fromLatin1(kActions[size_t(i)].id);
        settings.setValue(QStringLiteral("key_") + id, m_keys[size_t(i)]);
        settings.setValue(QStringLiteral("pad_") + id, QString::fromLatin1(padControlId(m_pad[size_t(i)])));
    }
    settings.endGroup();
}

} // namespace gt
