#include "input/Gamepads.h"

#include <QLoggingCategory>

#include <SDL3/SDL.h>

Q_LOGGING_CATEGORY(lcPad, "gametime.gamepad")

using gt::PadControl;

namespace {

constexpr int kTriggerOn = 16000;  // of 32767
constexpr int kTriggerOff = 8000;
constexpr int kStickOn = 20000;
constexpr int kStickOff = 12000;

constexpr uint32_t bit(PadControl c) { return 1u << unsigned(c); }

PadControl fromSdlButton(int button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return PadControl::South;
    case SDL_GAMEPAD_BUTTON_EAST: return PadControl::East;
    case SDL_GAMEPAD_BUTTON_WEST: return PadControl::West;
    case SDL_GAMEPAD_BUTTON_NORTH: return PadControl::North;
    case SDL_GAMEPAD_BUTTON_BACK: return PadControl::Back;
    case SDL_GAMEPAD_BUTTON_GUIDE: return PadControl::Guide;
    case SDL_GAMEPAD_BUTTON_START: return PadControl::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return PadControl::LeftStick;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return PadControl::RightStick;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return PadControl::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PadControl::RightShoulder;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return PadControl::DpadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return PadControl::DpadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return PadControl::DpadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return PadControl::DpadRight;
    default: return PadControl::None;
    }
}

// Analog value with hysteresis: on above `on`, off below `off`.
bool threshold(bool was, int value, int on, int off)
{
    return was ? value > off : value > on;
}

} // namespace

Gamepads::Gamepads(QObject *parent)
    : QObject(parent)
{
    // Qt owns the window, so SDL never sees it focused: accept pad input anyway.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_WasInit(SDL_INIT_GAMEPAD) && !SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        qCWarning(lcPad, "SDL gamepad init failed: %s", SDL_GetError());

    int n = 0;
    if (SDL_JoystickID *ids = SDL_GetGamepads(&n)) {
        for (int i = 0; i < n; ++i)
            open(ids[i]);
        SDL_free(ids);
    }

    m_timer.setInterval(4);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Gamepads::poll);
    m_timer.start();
}

Gamepads::~Gamepads()
{
    for (Pad &pad : m_pads)
        SDL_CloseGamepad(pad.handle);
}

QStringList Gamepads::names() const
{
    QStringList list;
    for (const Pad &pad : m_pads)
        list << pad.name;
    return list;
}

int Gamepads::indexOf(uint32_t id) const
{
    for (int i = 0; i < m_pads.size(); ++i)
        if (m_pads[i].id == id)
            return i;
    return -1;
}

void Gamepads::open(uint32_t id)
{
    if (indexOf(id) >= 0)
        return;
    SDL_Gamepad *handle = SDL_OpenGamepad(id);
    if (!handle) {
        qCWarning(lcPad, "Couldn't open gamepad %u: %s", id, SDL_GetError());
        return;
    }
    Pad pad;
    pad.id = id;
    pad.handle = handle;
    const char *name = SDL_GetGamepadName(handle);
    pad.name = QString::fromUtf8(name ? name : "Gamepad");
    qCInfo(lcPad, "Connected: %s", qPrintable(pad.name));
    m_pads.append(pad);
    emit padsChanged();
}

void Gamepads::close(uint32_t id)
{
    const int index = indexOf(id);
    if (index < 0)
        return;
    Pad &pad = m_pads[index];
    // Release whatever it held so nothing stays pressed.
    pad.buttons = pad.stick = 0;
    update(pad, index);
    for (int stick = 0; stick < 2; ++stick)
        for (int axis = 0; axis < 2; ++axis)
            emit axisChanged(index, stick, axis, 0);
    qCInfo(lcPad, "Disconnected: %s", qPrintable(pad.name));
    SDL_CloseGamepad(pad.handle);
    m_pads.removeAt(index);
    emit padsChanged();
}

void Gamepads::poll()
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_GAMEPAD_ADDED: open(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: close(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const int index = indexOf(e.gbutton.which);
            const PadControl c = fromSdlButton(e.gbutton.button);
            if (index < 0 || c == PadControl::None)
                break;
            Pad &pad = m_pads[index];
            pad.buttons = e.gbutton.down ? (pad.buttons | bit(c)) : (pad.buttons & ~bit(c));
            update(pad, index);
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const int index = indexOf(e.gaxis.which);
            if (index < 0)
                break;
            Pad &pad = m_pads[index];
            const int v = e.gaxis.value;
            const auto set = [](uint32_t &bits, PadControl c, bool on) { bits = on ? (bits | bit(c)) : (bits & ~bit(c)); };
            switch (e.gaxis.axis) {
            case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
                set(pad.buttons, PadControl::LeftTrigger, threshold(pad.buttons & bit(PadControl::LeftTrigger), v, kTriggerOn, kTriggerOff));
                break;
            case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
                set(pad.buttons, PadControl::RightTrigger, threshold(pad.buttons & bit(PadControl::RightTrigger), v, kTriggerOn, kTriggerOff));
                break;
            case SDL_GAMEPAD_AXIS_RIGHTX: emit axisChanged(index, 1, 0, v); break;
            case SDL_GAMEPAD_AXIS_RIGHTY: emit axisChanged(index, 1, 1, v); break;
            case SDL_GAMEPAD_AXIS_LEFTX:
                emit axisChanged(index, 0, 0, v);
                set(pad.stick, PadControl::DpadRight, threshold(pad.stick & bit(PadControl::DpadRight), v, kStickOn, kStickOff));
                set(pad.stick, PadControl::DpadLeft, threshold(pad.stick & bit(PadControl::DpadLeft), -v, kStickOn, kStickOff));
                break;
            case SDL_GAMEPAD_AXIS_LEFTY: // SDL: positive is down
                emit axisChanged(index, 0, 1, v);
                set(pad.stick, PadControl::DpadDown, threshold(pad.stick & bit(PadControl::DpadDown), v, kStickOn, kStickOff));
                set(pad.stick, PadControl::DpadUp, threshold(pad.stick & bit(PadControl::DpadUp), -v, kStickOn, kStickOff));
                break;
            default: break;
            }
            update(pad, index);
            break;
        }
        default: break;
        }
    }
}

void Gamepads::update(Pad &pad, int index)
{
    const uint32_t now = pad.buttons | pad.stick;
    const uint32_t changed = now ^ pad.reported;
    pad.reported = now;
    for (int c = 0; c < gt::kPadControlCount; ++c)
        if (changed & (1u << c))
            emit controlChanged(index, c, (now >> c) & 1u);
}
