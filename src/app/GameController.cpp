#include "GameController.h"

#include <QFileInfo>
#include <QJSEngine>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QSettings>
#include <QUrl>

#include "core/Paths.h"
#include "library/Bios.h"
#include "library/DiscProbe.h"
#include "library/Systems.h"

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
        {Qt::Key_E, RETRO_DEVICE_ID_JOYPAD_L2},
        {Qt::Key_R, RETRO_DEVICE_ID_JOYPAD_R2},
        {Qt::Key_Return, RETRO_DEVICE_ID_JOYPAD_START},
        {Qt::Key_Enter, RETRO_DEVICE_ID_JOYPAD_START},
        {Qt::Key_Shift, RETRO_DEVICE_ID_JOYPAD_SELECT},
    };

    const QSettings settings(gt::paths::settingsFile(), QSettings::IniFormat);
    m_scaleMode = ScaleMode(std::clamp(settings.value("video/scaleMode", int(Integer)).toInt(), 0, 2));
    m_fullscreenOnStart = settings.value("video/fullscreenOnStart", false).toBool();
    m_volume = std::clamp(settings.value("audio/volume", 100).toInt(), 0, 100);
    m_audio.setVolume(float(m_volume) / 100.0f);

    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        m_toast.clear();
        emit toastChanged();
    });

    connect(&m_session, &gt::EmulationSession::started, this, [this] {
        setLoading(false);
        setRunning(true);
        m_sessionActive = true;
        m_playedMs = 0;
        m_playClock.start();
        emit gameStarted(m_romPath);
        showToast(QStringLiteral("%1  ·  %2").arg(m_title, m_session.coreName()));
    });
    connect(&m_session, &gt::EmulationSession::failed, this, [this](const QString &error) {
        setLoading(false);
        setRunning(false);
        showToast(QStringLiteral("Couldn't start game: %1").arg(error), 6000);
    });
    connect(&m_session, &gt::EmulationSession::stopped, this, [this] {
        finishPlaySession();
        setRunning(false);
    });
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

// Which system a file is for when it's opened directly (not from the library).
static const gt::SystemInfo *detectSystem(const QFileInfo &file)
{
    const QString ext = file.suffix().toLower();
    if (const gt::SystemInfo *s = gt::systemForExtension(ext))
        return s;
    if (ext == u"zip")
        return gt::systemById(QStringLiteral("neogeo"));
    if (ext == u"chd")
        return gt::systemById(QStringLiteral("psx"));
    const gt::DiscInfo disc = gt::probeDisc(file.absoluteFilePath());
    if (!disc.system.isEmpty())
        return gt::systemById(disc.system);
    if (ext == u"bin" && file.size() <= 16ll * 1024 * 1024)
        return gt::systemById(QStringLiteral("genesis"));
    return nullptr;
}

void GameController::openRom(const QString &pathOrUrl, const QString &systemId)
{
    const QUrl url(pathOrUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
    const QFileInfo file(path);
    if (!file.isFile()) {
        showToast(QStringLiteral("File not found: %1").arg(path), 5000);
        return;
    }

    const gt::SystemInfo *system = systemId.isEmpty() ? detectSystem(file) : gt::systemById(systemId);
    QString corePath = m_coreOverride;
    if (corePath.isEmpty()) {
        const gt::CoreEntry *core = system ? m_registry.findByName(system->core) : nullptr;
        if (!core && !system)
            core = m_registry.findForExtension(file.suffix().toLower());
        if (!core) {
            showToast(system ? QStringLiteral("No core installed for %1. Put %2_libretro.dll in the cores folder.")
                                   .arg(system->name, system->core)
                             : QStringLiteral("Game Time doesn't know how to play .%1 files").arg(file.suffix()),
                      6000);
            return;
        }
        corePath = core->path;

        // Systems that can't start without a BIOS: say so instead of failing obscurely.
        if (const gt::BiosRequirement *bios = gt::biosRequirementFor(system ? system->id : QString())) {
            const gt::BiosStatus status = gt::checkBios(*bios, gt::paths::biosDir());
            if (status.state == gt::BiosState::Missing && bios->requiredForAll) {
                showToast(QStringLiteral("%1 games need the %2. Add it in Settings → BIOS files.")
                              .arg(system->name, bios->description),
                          7000);
                return;
            }
        }
    }

    closeGame();
    m_title = file.completeBaseName();
    m_romPath = file.absoluteFilePath();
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
    finishPlaySession();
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
        case Qt::Key_F8: if (m_running) m_session.nextDisc(); return true;
        case Qt::Key_F9: emit cheatsRequested(); return true;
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
    QSettings(gt::paths::settingsFile(), QSettings::IniFormat).setValue("video/scaleMode", int(mode));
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
    if (m_sessionActive) { // paused time doesn't count as playtime
        if (paused) {
            m_playedMs += m_playClock.elapsed();
            m_playClock.invalidate();
        } else {
            m_playClock.start();
        }
    }
    emit pausedChanged();
}

void GameController::finishPlaySession()
{
    if (!m_sessionActive)
        return;
    m_sessionActive = false;
    if (m_playClock.isValid())
        m_playedMs += m_playClock.elapsed();
    m_playClock.invalidate();
    emit gameStopped(m_romPath, m_playedMs / 1000);
}

void GameController::setVolume(int volume)
{
    volume = std::clamp(volume, 0, 100);
    if (volume == m_volume)
        return;
    m_volume = volume;
    m_audio.setVolume(float(volume) / 100.0f);
    QSettings(gt::paths::settingsFile(), QSettings::IniFormat).setValue("audio/volume", volume);
    emit volumeChanged();
}

void GameController::setFullscreenOnStart(bool enabled)
{
    if (enabled == m_fullscreenOnStart)
        return;
    m_fullscreenOnStart = enabled;
    QSettings(gt::paths::settingsFile(), QSettings::IniFormat).setValue("video/fullscreenOnStart", enabled);
    emit fullscreenOnStartChanged();
}

QVariantList GameController::keyBindings() const
{
    const auto row = [](const char *action, const char *keys) {
        return QVariantMap{{"action", QString::fromUtf8(action)}, {"keys", QString::fromUtf8(keys)}};
    };
    return {
        row("D-pad", "Arrow keys"), row("A", "X"), row("B", "Z"), row("X", "S"), row("Y", "A"),
        row("L / R", "Q / W"), row("L2 / R2", "E / R"), row("Start", "Enter"), row("Select", "Shift"),
        row("Save / load state", "F2 / F4"), row("State slot", "F6 / F7"), row("Fast-forward (hold)", "Tab"), row("Next disc", "F8"),
        row("Cheats", "F9"),
        row("Pause", "P"), row("Reset", "Ctrl+R"), row("Scaling mode", "F3"),
        row("Full screen", "F11 or Alt+Enter"), row("Back to library", "Esc"),
    };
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
