#pragma once

#include "input/InputMap.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include <cstdint>

struct SDL_Gamepad;

// Reads gamepads through SDL3: hot-plug, buttons, triggers, and the left stick
// (which doubles as the D-pad). Polled from the UI thread.
//
// Pads are numbered in the order they were connected; that order is the
// player number (pad 0 is player 1).
class Gamepads : public QObject {
    Q_OBJECT

public:
    explicit Gamepads(QObject *parent = nullptr);
    ~Gamepads() override;

    int count() const { return int(m_pads.size()); }
    QStringList names() const;
    bool isHeld(int pad, gt::PadControl control) const
    {
        return pad >= 0 && pad < m_pads.size() && control != gt::PadControl::None
               && ((m_pads[pad].reported >> unsigned(control)) & 1u);
    }

signals:
    // control is a gt::PadControl.
    void controlChanged(int pad, int control, bool down);
    // Raw stick position. stick: 0 left, 1 right; axis: 0 x, 1 y (down is positive).
    void axisChanged(int pad, int stick, int axis, int value);
    void padsChanged();

private:
    struct Pad {
        uint32_t id = 0; // SDL_JoystickID
        SDL_Gamepad *handle = nullptr;
        QString name;
        uint32_t buttons = 0; // bits by PadControl
        uint32_t stick = 0;   // D-pad bits from the left stick
        uint32_t reported = 0;
    };

    void poll();
    void open(uint32_t id);
    void close(uint32_t id);
    void update(Pad &pad, int index);
    int indexOf(uint32_t id) const;

    QTimer m_timer;
    QList<Pad> m_pads;
};
