#include "InputController.h"

#include "GameController.h"
#include "GameSettingsController.h"
#include "core/Paths.h"

#include <QGuiApplication>
#include <QJSEngine>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QSettings>
#include <QWindow>

Q_LOGGING_CATEGORY(lcInput, "gametime.input", QtWarningMsg) // enable: QT_LOGGING_RULES=gametime.input=true

using gt::Action;
using gt::PadControl;

InputController *InputController::s_instance = nullptr;

namespace {

quint64 padKey(int pad, int control)
{
    return (quint64(quint32(pad)) << 32) | quint32(control);
}

int padPort(int pad)
{
    return pad < gt::InputState::kPorts ? pad : gt::InputState::kPorts - 1;
}

} // namespace

InputController::InputController(GameController *game, QObject *parent)
    : QObject(parent)
    , m_game(game)
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    QSettings settings(gt::paths::settingsFile(), QSettings::IniFormat);
    m_map.load(settings);

    connect(&m_pads, &Gamepads::controlChanged, this, &InputController::onPadControl);
    connect(&m_pads, &Gamepads::axisChanged, this, [this](int pad, int stick, int axis, int value) {
        m_game->session()->input().setAxis(padPort(pad), stick, axis, int16_t(value));
    });
    connect(&m_pads, &Gamepads::padsChanged, this, &InputController::onPadsChanged);

    // A new game starts with nothing held.
    connect(m_game, &GameController::runningChanged, this, [this] {
        m_mixer.clear();
        m_activeHotkeys.clear();
        m_heldKeys.clear();
        setRewinding(false);
    });

    m_repeat.setInterval(110);
    connect(&m_repeat, &QTimer::timeout, this, [this] {
        m_repeat.setInterval(110);
        if (m_repeatKey)
            sendUiKey(m_repeatKey, true);
    });
}

InputController::~InputController()
{
    s_instance = nullptr;
}

InputController *InputController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

// --- Keyboard ------------------------------------------------------------------

bool InputController::handleKey(QKeyEvent *event, bool pressed)
{
    if (!m_game->running())
        return false;

    const int key = event->key();
    const bool repeat = event->isAutoRepeat();
    const auto mods = event->modifiers();
    qCDebug(lcInput, "key 0x%x %s%s mods=0x%x", key, pressed ? "down" : "up", repeat ? " (repeat)" : "",
            unsigned(mods));

    // Fixed shortcuts that use modifiers.
    if (pressed && !repeat) {
        if ((key == Qt::Key_Return || key == Qt::Key_Enter) && (mods & Qt::AltModifier)) {
            emit m_game->fullscreenToggleRequested();
            return true;
        }
        if (key == Qt::Key_R && (mods & Qt::ControlModifier)) {
            m_game->reset();
            return true;
        }
    }

    const std::optional<Action> action = m_map.actionForKey(key);
    if (!action)
        return false;
    if (repeat)
        return true;

    const gt::ActionInfo &info = gt::actionInfo(*action);
    if (!info.hotkey) {
        m_mixer.setButton(gt::InputMixer::Keyboard, 0, unsigned(info.joypadId), pressed);
        applyInput();
    } else if (info.hold) {
        if (pressed)
            m_heldKeys.insert(int(*action));
        else
            m_heldKeys.remove(int(*action));
        hold(*action, pressed);
    } else if (pressed) {
        trigger(*action);
    }
    return true;
}

void InputController::releaseKeyboard()
{
    m_mixer.releaseSource(gt::InputMixer::Keyboard);
    applyInput();
    for (int a : std::as_const(m_heldKeys))
        hold(Action(a), false);
    m_heldKeys.clear();
}

// --- Gamepads --------------------------------------------------------------------

void InputController::onPadsChanged()
{
    releasePads();
    emit gamepadsChanged();
    const QStringList names = m_pads.names();
    if (m_game)
        m_game->showToast(names.isEmpty() ? QStringLiteral("No gamepads connected")
                                          : QStringLiteral("Gamepads: %1").arg(names.join(QStringLiteral(", "))));
}

void InputController::releasePads()
{
    for (int i = 0; i < 16; ++i)
        m_mixer.releaseSource(gt::InputMixer::FirstPad + i);
    applyInput();
    for (auto it = m_activeHotkeys.cbegin(); it != m_activeHotkeys.cend(); ++it)
        hold(Action(it.value()), false);
    m_activeHotkeys.clear();
    m_swallowed.clear();
    m_uiKeys.clear();
    m_repeat.stop();
    m_repeatKey = 0;
}

void InputController::onPadControl(int pad, int control, bool down)
{
    const auto c = PadControl(control);
    const quint64 id = padKey(pad, control);

    // Remapping: the next press is the new binding.
    if (down && m_captureAction >= 0) {
        const auto action = Action(m_captureAction);
        const std::optional<Action> moved = m_map.setPadControl(action, c);
        m_captureAction = -1;
        m_swallowed.insert(id);
        save();
        emit padCaptureChanged();
        if (moved)
            m_game->showToast(QStringLiteral("%1 moved from %2 to %3")
                                  .arg(gt::padControlLabel(c), QString::fromLatin1(gt::actionInfo(*moved).label),
                                       QString::fromLatin1(gt::actionInfo(action).label)));
        return;
    }
    if (!down && m_swallowed.remove(id))
        return;

    // Hotkeys that started with this control end when it's let go.
    if (!down) {
        if (const auto it = m_activeHotkeys.find(id); it != m_activeHotkeys.end()) {
            hold(Action(it.value()), false);
            m_activeHotkeys.erase(it);
            return;
        }
        if (const auto it = m_uiKeys.find(id); it != m_uiKeys.end()) {
            if (m_repeatKey == it.value()) {
                m_repeat.stop();
                m_repeatKey = 0;
            }
            sendUiKey(it.value(), false);
            m_uiKeys.erase(it);
            return;
        }
    }

    // The interface: library, settings, couch mode, in-game menus.
    if (!m_game->running() || m_uiNavigation) {
        if (!down)
            return;
        int key = 0;
        switch (c) {
        case PadControl::DpadUp: key = Qt::Key_Up; break;
        case PadControl::DpadDown: key = Qt::Key_Down; break;
        case PadControl::DpadLeft: key = Qt::Key_Left; break;
        case PadControl::DpadRight: key = Qt::Key_Right; break;
        case PadControl::South: key = Qt::Key_Return; break;
        case PadControl::East: key = Qt::Key_Escape; break;
        case PadControl::LeftShoulder: key = Qt::Key_PageUp; break;
        case PadControl::RightShoulder: key = Qt::Key_PageDown; break;
        default: break;
        }
        emit padButtonInUi(QString::fromLatin1(gt::padControlId(c)));
        if (key) {
            m_uiKeys.insert(id, key);
            sendUiKey(key, true);
            if (key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Left || key == Qt::Key_Right) {
                m_repeatKey = key;
                m_repeat.start(380); // first repeat after a pause, then faster
            }
        }
        return;
    }

    // In a game: hotkeys with the hotkey button held, otherwise controller buttons.
    if (down && c != gt::InputMap::kHotkeyModifier) {
        const bool modifierHeld = m_pads.isHeld(pad, gt::InputMap::kHotkeyModifier);
        if (modifierHeld) {
            if (const std::optional<Action> hotkey = m_map.hotkeyForPad(c)) {
                if (gt::actionInfo(*hotkey).hold) {
                    m_activeHotkeys.insert(id, int(*hotkey));
                    hold(*hotkey, true);
                } else {
                    m_swallowed.insert(id);
                    trigger(*hotkey);
                }
                return;
            }
        }
    }
    if (const std::optional<Action> button = m_map.buttonForPad(c)) {
        m_mixer.setButton(gt::InputMixer::FirstPad + pad, padPort(pad), unsigned(gt::actionInfo(*button).joypadId), down);
        applyInput();
    }
}

void InputController::sendUiKey(int qtKey, bool down)
{
    QWindow *window = QGuiApplication::focusWindow();
    if (!window) {
        const QWindowList windows = QGuiApplication::topLevelWindows();
        for (QWindow *w : windows)
            if (w->isVisible()) {
                window = w;
                break;
            }
    }
    if (!window)
        return;
    QKeyEvent event(down ? QEvent::KeyPress : QEvent::KeyRelease, qtKey, Qt::NoModifier);
    QCoreApplication::sendEvent(window, &event);
}

// --- Actions ---------------------------------------------------------------------

void InputController::trigger(Action action)
{
    constexpr int kSlots = gt::EmulationSession::kStateSlots;
    switch (action) {
    case Action::SaveState: m_game->saveState(); break;
    case Action::LoadState: m_game->loadState(); break;
    case Action::PrevSlot: m_game->setSlot((m_game->slot() + kSlots - 1) % kSlots); break;
    case Action::NextSlot: m_game->setSlot((m_game->slot() + 1) % kSlots); break;
    case Action::Pause: m_game->togglePause(); break;
    case Action::NextDisc: m_game->session()->nextDisc(); break;
    case Action::ScaleMode: GameSettingsController::instance()->cycleScaleMode(); break;
    case Action::Fullscreen: emit m_game->fullscreenToggleRequested(); break;
    case Action::GameMenu: emit gameMenuRequested(); break;
    case Action::Cheats: emit m_game->cheatsRequested(); break;
    case Action::Quit: m_game->closeGame(); break;
    default: break;
    }
}

void InputController::hold(Action action, bool down)
{
    if (action == Action::FastForward)
        m_game->setFastForward(down);
    else if (action == Action::Rewind)
        setRewinding(down);
}

void InputController::setRewinding(bool on)
{
    if (m_game->running())
        m_game->session()->setRewinding(on);
    else
        on = false;
    if (on == m_rewinding)
        return;
    m_rewinding = on;
    emit rewindingChanged();
}

void InputController::applyInput()
{
    m_mixer.apply(m_game->session()->input());
}

// --- Bindings ----------------------------------------------------------------------

QVariantList InputController::bindings() const
{
    QVariantList list;
    for (int i = 0; i < gt::kActionCount; ++i) {
        const auto a = Action(i);
        const gt::ActionInfo &info = gt::actionInfo(a);
        const PadControl pad = m_map.padControl(a);
        QString padText = gt::padControlLabel(pad);
        if (info.hotkey && !padText.isEmpty())
            padText = gt::padControlLabel(gt::InputMap::kHotkeyModifier) + QStringLiteral(" + ") + padText;
        list << QVariantMap{
            {QStringLiteral("id"), QString::fromLatin1(info.id)},
            {QStringLiteral("label"), QString::fromLatin1(info.label)},
            {QStringLiteral("hotkey"), info.hotkey},
            {QStringLiteral("key"), gt::keyLabel(m_map.key(a))},
            {QStringLiteral("pad"), padText},
        };
    }
    return list;
}

QString InputController::keyFor(const QString &actionId) const
{
    const std::optional<Action> a = gt::actionFromId(actionId);
    return a ? gt::keyLabel(m_map.key(*a)) : QString();
}

QString InputController::hint() const
{
    const auto k = [this](Action a) {
        const QString s = gt::keyLabel(m_map.key(a));
        return s.isEmpty() ? QStringLiteral("—") : s;
    };
    return QStringLiteral("%1%2%3%4  D-pad  ·  %5 / %6  B / A  ·  %7 / %8  Y / X  ·  %9 / %10  L / R  ·  %11  Start  ·  %12  Select\n")
               .arg(k(Action::Up), k(Action::Down), k(Action::Left), k(Action::Right), k(Action::B), k(Action::A),
                    k(Action::Y), k(Action::X), k(Action::L), k(Action::R), k(Action::Start), k(Action::Select))
         + QStringLiteral("%1 / %2  save / load state  ·  %3  fast-forward  ·  %4  rewind  ·  %5  pause  ·  %6  game settings  ·  %7  cheats  ·  %8  library")
               .arg(k(Action::SaveState), k(Action::LoadState), k(Action::FastForward), k(Action::Rewind),
                    k(Action::Pause), k(Action::GameMenu), k(Action::Cheats), k(Action::Quit));
}

QStringList InputController::gamepads() const
{
    QStringList list;
    const QStringList names = m_pads.names();
    for (int i = 0; i < names.size(); ++i)
        list << QStringLiteral("Player %1: %2").arg(padPort(i) + 1).arg(names[i]);
    return list;
}

QString InputController::padCaptureAction() const
{
    return m_captureAction >= 0 ? QString::fromLatin1(gt::actionInfo(Action(m_captureAction)).id) : QString();
}

void InputController::bindKey(const QString &actionId, int qtKey)
{
    const std::optional<Action> action = gt::actionFromId(actionId);
    if (!action)
        return;
    const std::optional<Action> moved = m_map.setKey(*action, qtKey);
    save();
    if (moved)
        m_game->showToast(QStringLiteral("%1 moved from %2 to %3")
                              .arg(gt::keyLabel(qtKey), QString::fromLatin1(gt::actionInfo(*moved).label),
                                   QString::fromLatin1(gt::actionInfo(*action).label)));
}

void InputController::clearKey(const QString &actionId)
{
    if (const std::optional<Action> action = gt::actionFromId(actionId)) {
        m_map.setKey(*action, 0);
        save();
    }
}

void InputController::capturePad(const QString &actionId)
{
    const std::optional<Action> action = gt::actionFromId(actionId);
    m_captureAction = action ? int(*action) : -1;
    emit padCaptureChanged();
}

void InputController::cancelPadCapture()
{
    if (m_captureAction < 0)
        return;
    m_captureAction = -1;
    emit padCaptureChanged();
}

void InputController::clearPad(const QString &actionId)
{
    if (const std::optional<Action> action = gt::actionFromId(actionId)) {
        m_map.setPadControl(*action, PadControl::None);
        save();
    }
}

void InputController::resetDefaults()
{
    m_map.resetDefaults();
    save();
}

void InputController::save()
{
    QSettings settings(gt::paths::settingsFile(), QSettings::IniFormat);
    m_map.save(settings);
    emit bindingsChanged();
}

void InputController::setUiNavigation(bool enabled)
{
    if (enabled == m_uiNavigation)
        return;
    m_uiNavigation = enabled;
    releasePads(); // buttons held in the game shouldn't stay held while a menu is open
    emit uiNavigationChanged();
}
