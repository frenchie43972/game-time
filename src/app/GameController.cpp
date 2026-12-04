#include "GameController.h"

#include <QFileInfo>
#include <QJSEngine>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QUrl>

#include <algorithm>

Q_LOGGING_CATEGORY(lcInput, "gametime.input", QtWarningMsg) // enable: QT_LOGGING_RULES=gametime.input=true

GameController *GameController::s_instance = nullptr;

GameController::GameController(QObject *parent)
    : QObject(parent)
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    // Default keyboard layout for controller port 1.
    m_keyMap = {
        {Qt::Key_Up, RETRO_DEVICE_ID_JOYPAD_UP},
        {Qt::Key_Down, RETRO_DEVICE_ID_JOYPAD_DOWN},
        {Qt::Key_Left, RETRO_DEVICE_ID_JOYPAD_LEFT},
        {Qt::Key_Right, RETRO_DEVICE_ID_JOYPAD_RIGHT},
        {Qt::Key_X, RETRO_DEVICE_ID_JOYPAD_A},
        {Qt::Key_Z, RETRO_DEVICE_ID_JOYPAD_B},
        {Qt::Key_S, RETRO_DEVICE_ID_JOYPAD_X},
        {Qt::Key_A, RETRO_DEVICE_ID_JOYPAD_Y},
        {Qt::Key_Q, RETRO_DEVICE_ID_JOYPAD_L},
        {Qt::Key_W, RETRO_DEVICE_ID_JOYPAD_R},
        {Qt::Key_Return, RETRO_DEVICE_ID_JOYPAD_START},
        {Qt::Key_Enter, RETRO_DEVICE_ID_JOYPAD_START},
        {Qt::Key_Shift, RETRO_DEVICE_ID_JOYPAD_SELECT},
    };

    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        m_toast.clear();
        emit toastChanged();
    });

    connect(&m_session, &gt::EmulationSession::started, this, [this] {
        setLoading(false);
        setRunning(true);
        showToast(QStringLiteral("%1  ·  %2").arg(m_title, m_session.coreName()));
    });
    connect(&m_session, &gt::EmulationSession::failed, this, [this](const QString &error) {
        setLoading(false);
        setRunning(false);
        showToast(QStringLiteral("Couldn't start game: %1").arg(error), 6000);
    });
    connect(&m_session, &gt::EmulationSession::stopped, this, [this] { setRunning(false); });
    connect(&m_session, &gt::EmulationSession::message, this, [this](const QString &text) { showToast(text); });
}

GameController::~GameController()
{
    m_session.stop();
    s_instance = nullptr;
}

GameController *GameController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void GameController::scanCores(const QStringList &dirs)
{
    m_registry.scan(dirs);
    emit coresChanged();
}

// --- Game lifecycle ----------------------------------------------------------

void GameController::openRom(const QString &pathOrUrl)
{
    const QUrl url(pathOrUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
    const QFileInfo file(path);
    if (!file.isFile()) {
        showToast(QStringLiteral("File not found: %1").arg(path), 5000);
        return;
    }

    QString corePath = m_coreOverride;
    if (corePath.isEmpty()) {
        const QString ext = file.suffix().toLower();
        if (ext == u"zip" || ext == u"7z") {
            showToast(QStringLiteral("Zipped games aren't supported yet. Extract the file and open it again."), 5000);
            return;
        }
        const gt::CoreEntry *core = m_registry.findForExtension(ext);
        if (!core) {
            showToast(QStringLiteral("No installed core can play .%1 files").arg(ext), 5000);
            return;
        }
        corePath = core->path;
    }

    closeGame();
    m_title = file.completeBaseName();
    setPaused(false);
    setFastForward(false);
    setLoading(true);
    m_session.start(corePath, file.absoluteFilePath(), &m_audio);
}

void GameController::closeGame()
{
    if (!m_running && !m_loading)
        return;
    m_session.stop(); // writes the battery save
    setLoading(false);
    setRunning(false);
    setPaused(false);
    setFastForward(false);
}

void GameController::togglePause()
{
    if (!m_running)
        return;
    setPaused(!m_paused);
    showToast(m_paused ? QStringLiteral("Paused") : QStringLiteral("Resumed"));
}

void GameController::reset()
{
    if (m_running)
        m_session.reset();
}

void GameController::saveState()
{
    if (m_running)
        m_session.saveState(m_slot);
}

void GameController::loadState()
{
    if (m_running)
        m_session.loadState(m_slot);
}

void GameController::releaseAllKeys()
{
    m_session.input().clear();
    setFastForward(false);
}

// --- Keyboard ----------------------------------------------------------------

bool GameController::handleKey(QKeyEvent *event, bool pressed)
{
    if (!m_running)
        return false;

    const int key = event->key();
    const bool repeat = event->isAutoRepeat();
    const auto mods = event->modifiers();
    qCDebug(lcInput, "key 0x%x %s%s mods=0x%x", key, pressed ? "down" : "up", repeat ? " (repeat)" : "",
            unsigned(mods));

    // Hotkeys act on the initial key press only.
    if (pressed && !repeat) {
        if ((key == Qt::Key_Return || key == Qt::Key_Enter) && (mods & Qt::AltModifier)) {
            emit fullscreenToggleRequested();
            return true;
        }
        if (key == Qt::Key_R && (mods & Qt::ControlModifier)) {
            reset();
            return true;
        }
        switch (key) {
        case Qt::Key_Escape: closeGame(); return true;
        case Qt::Key_F2: saveState(); return true;
        case Qt::Key_F4: loadState(); return true;
        case Qt::Key_F6: setSlot((m_slot + gt::EmulationSession::kStateSlots - 1) % gt::EmulationSession::kStateSlots); return true;
        case Qt::Key_F7: setSlot((m_slot + 1) % gt::EmulationSession::kStateSlots); return true;
        case Qt::Key_F3: setScaleMode(ScaleMode((m_scaleMode + 1) % 3)); return true;
        case Qt::Key_F11: emit fullscreenToggleRequested(); return true;
        case Qt::Key_P: togglePause(); return true;
        default: break;
        }
    }

    if (key == Qt::Key_Tab) { // hold to fast-forward
        if (!repeat)
            setFastForward(pressed);
        return true;
    }

    const auto it = m_keyMap.constFind(key);
    if (it != m_keyMap.cend()) {
        if (!repeat)
            m_session.input().setButton(0, it.value(), pressed);
        return true;
    }
    return false;
}

// --- Properties --------------------------------------------------------------

void GameController::setSlot(int slot)
{
    slot = std::clamp(slot, 0, gt::EmulationSession::kStateSlots - 1);
    if (slot == m_slot)
        return;
    m_slot = slot;
    emit slotChanged();
    showToast(QStringLiteral("State slot %1").arg(slot));
}

void GameController::setScaleMode(ScaleMode mode)
{
    if (mode == m_scaleMode)
        return;
    m_scaleMode = mode;
    emit scaleModeChanged();
    static const char *const names[] = {"Integer scaling", "Fit to window", "Stretch"};
    showToast(QString::fromLatin1(names[mode]));
}

QString GameController::coresSummary() const
{
    QStringList parts;
    for (const gt::CoreEntry &core : m_registry.cores())
        parts << QStringLiteral("%1 (%2)").arg(core.info.name, core.info.extensions.join(u", "));
    return parts.join(QStringLiteral("  ·  "));
}

QStringList GameController::romNameFilters() const
{
    QStringList patterns;
    for (const QString &ext : m_registry.allExtensions())
        patterns << QStringLiteral("*.") + ext;
    return {QStringLiteral("Games (%1)").arg(patterns.join(u' ')), QStringLiteral("All files (*)")};
}

void GameController::showToast(const QString &text, int ms)
{
    m_toast = text;
    emit toastChanged();
    m_toastTimer.start(ms);
}

void GameController::setPaused(bool paused)
{
    if (paused == m_paused)
        return;
    m_paused = paused;
    m_session.setPaused(paused);
    emit pausedChanged();
}

void GameController::setFastForward(bool enabled)
{
    if (enabled == m_fastForward)
        return;
    m_fastForward = enabled;
    m_session.setFastForward(enabled);
    emit fastForwardChanged();
}

void GameController::setRunning(bool running)
{
    if (running == m_running)
        return;
    m_running = running;
    if (!running)
        m_session.input().clear();
    emit runningChanged();
}

void GameController::setLoading(bool loading)
{
    if (loading == m_loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}
