#pragma once

#include "input/Gamepads.h"
#include "input/InputMap.h"
#include "input/InputMixer.h"

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class GameController;
class QKeyEvent;
class QQmlEngine;
class QJSEngine;
class QWindow;

// Keyboard and gamepad input (QML singleton "Input").
//
// In a game, keys and pad buttons go through the bindings to the controller
// ports or to hotkeys. Outside a game (and while an in-game menu is open) pads
// drive the interface instead: the D-pad and stick send arrow keys, A is Enter,
// B is Esc, LB / RB are Page Up / Page Down.
class InputController : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Input)
    QML_SINGLETON

    Q_PROPERTY(QVariantList bindings READ bindings NOTIFY bindingsChanged)
    Q_PROPERTY(QStringList gamepads READ gamepads NOTIFY gamepadsChanged)
    Q_PROPERTY(QString padCaptureAction READ padCaptureAction NOTIFY padCaptureChanged)
    Q_PROPERTY(bool uiNavigation READ uiNavigation WRITE setUiNavigation NOTIFY uiNavigationChanged)
    Q_PROPERTY(bool rewinding READ rewinding NOTIFY rewindingChanged)
    Q_PROPERTY(QString hint READ hint NOTIFY bindingsChanged)

public:
    InputController(GameController *game, QObject *parent);
    ~InputController() override;

    static InputController *create(QQmlEngine *, QJSEngine *);
    static InputController *instance() { return s_instance; }

    // From GameView. Returns true if the key was used.
    bool handleKey(QKeyEvent *event, bool pressed);

    Q_INVOKABLE void bindKey(const QString &actionId, int qtKey);
    Q_INVOKABLE void clearKey(const QString &actionId);
    Q_INVOKABLE void capturePad(const QString &actionId); // the next pad button pressed is bound
    Q_INVOKABLE void cancelPadCapture();
    Q_INVOKABLE void clearPad(const QString &actionId);
    Q_INVOKABLE void resetDefaults();
    Q_INVOKABLE void releaseKeyboard(); // focus lost: nothing stays held
    Q_INVOKABLE QString keyFor(const QString &actionId) const;

    QVariantList bindings() const;
    QStringList gamepads() const;
    QString padCaptureAction() const;
    bool uiNavigation() const { return m_uiNavigation; }
    void setUiNavigation(bool enabled);
    bool rewinding() const { return m_rewinding; }
    QString hint() const;

    const gt::InputMap &map() const { return m_map; }

signals:
    void bindingsChanged();
    void gamepadsChanged();
    void padCaptureChanged();
    void uiNavigationChanged();
    void rewindingChanged();
    void gameMenuRequested();
    // A pad button pressed while the pads drive the interface (PadControl id, e.g. "start").
    void padButtonInUi(const QString &control);

private:
    void onPadControl(int pad, int control, bool down);
    void onPadsChanged();
    void trigger(gt::Action action);
    void hold(gt::Action action, bool down);
    void setRewinding(bool on);
    void applyInput();
    void sendUiKey(int qtKey, bool down);
    void save();
    void releasePads();

    static InputController *s_instance;

    GameController *m_game;
    gt::InputMap m_map;
    gt::InputMixer m_mixer;
    Gamepads m_pads;
    bool m_uiNavigation = false;
    bool m_rewinding = false;

    int m_captureAction = -1;          // gt::Action waiting for a pad button
    QSet<quint64> m_swallowed;          // (pad, control) presses whose release must be ignored
    QHash<quint64, int> m_activeHotkeys; // (pad, control) -> hold hotkey started with it
    QSet<int> m_heldKeys;               // keyboard hold hotkeys currently down (gt::Action)
    QHash<quint64, int> m_uiKeys;       // (pad, control) -> Qt key sent to the interface
    QTimer m_repeat;                    // repeats D-pad navigation while held
    int m_repeatKey = 0;
};
