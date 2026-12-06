#include "GameController.h"

#include <QFileInfo>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QSettings>
#include <QUrl>

#include "core/Paths.h"
#include "library/Archive.h"
#include "library/Bios.h"
#include "library/DiscProbe.h"
#include "library/DiscSet.h"
#include "library/Systems.h"

#include <algorithm>
#include <thread>

GameController *GameController::s_instance = nullptr;

GameController::GameController(QObject *parent)
    : QObject(parent)
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    const QSettings settings(gt::paths::settingsFile(), QSettings::IniFormat);
    m_scaleMode = ScaleMode(std::clamp(settings.value("video/scaleMode", int(Integer)).toInt(), 0, 2));
    m_fullscreenOnStart = settings.value("video/fullscreenOnStart", false).toBool();
    m_confirmLeave = settings.value("general/confirmLeave", true).toBool();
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
    if (gt::isArchiveExtension(ext)) {
        const gt::ArchiveGame game = gt::inspectArchive(file.absoluteFilePath());
        if (!game.system.isEmpty())
            return gt::systemById(game.system);
        return ext == u"zip" ? gt::systemById(QStringLiteral("neogeo")) : nullptr; // Neo Geo romsets
    }
    if (ext == u"chd")
        return gt::systemById(QStringLiteral("psx"));
    const gt::DiscInfo disc = gt::probeDisc(file.absoluteFilePath());
    if (!disc.system.isEmpty())
        return gt::systemById(disc.system);
    if (ext == u"bin" && file.size() <= 16ll * 1024 * 1024)
        return gt::systemById(QStringLiteral("genesis"));
    return nullptr;
}

void GameController::openRom(const QString &pathOrUrl, const QString &systemId, const QString &databaseName,
                             const QStringList &discs)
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
    m_systemId = system ? system->id : QString();
    m_databaseName = databaseName;
    setPaused(false);
    setFastForward(false);
    setLoading(true);
    const quint64 launch = ++m_launchId;
    // N64 games are played with the stick: arrow keys / D-pad push it.
    m_session.input().setDpadAsLeftStick(system && system->id == u"n64");

    // Games in .zip / .7z files are unpacked to a cache first (Neo Geo romsets
    // stay zipped: the arcade core reads them itself).
    const bool unpack = gt::isArchiveExtension(file.suffix()) && !(system && system->media == gt::MediaKind::Arcade);
    const bool discSet = discs.size() > 1;
    if (!unpack && !discSet) {
        emit gameStarting(m_romPath);
        m_session.start(corePath, m_romPath, &m_audio);
        return;
    }
    const QString setName = gt::withoutDiscNumber(databaseName.isEmpty() ? file.completeBaseName() : databaseName);
    showToast(discSet ? QStringLiteral("Getting %1 discs ready…").arg(discs.size())
                      : QStringLiteral("Unpacking %1…").arg(file.fileName()),
              120000);
    std::thread([this, launch, corePath, files = discSet ? discs : QStringList{m_romPath}, discSet, setName] {
        QString error;
        QStringList games;
        for (const QString &path : files) {
            QString game = path;
            if (gt::isArchiveExtension(QFileInfo(path).suffix())) {
                const gt::ArchiveGame inside = gt::inspectArchive(path);
                const QString dir = gt::unpackToCache(path, gt::paths::dataRoot() + QStringLiteral("/cache/unpacked"), &error);
                game = dir.isEmpty() ? QString() : gt::pickGameFile(dir, inside.member);
            }
            if (game.isEmpty()) {
                games.clear();
                if (discSet && error.isEmpty())
                    error = QStringLiteral("no game found inside %1").arg(QFileInfo(path).fileName());
                break;
            }
            games << game;
        }
        // Several discs: a playlist, so the core can swap between them.
        QString game = games.value(0);
        if (discSet && !games.isEmpty()) {
            game = gt::writeDiscPlaylist(gt::paths::dataRoot() + QStringLiteral("/cache/discsets"), setName, games);
            if (game.isEmpty())
                error = QStringLiteral("couldn't write the disc list");
        }
        QMetaObject::invokeMethod(this, [this, launch, corePath, game, error] {
            if (launch != m_launchId || !m_loading)
                return; // cancelled, or another game was started meanwhile
            if (game.isEmpty()) {
                setLoading(false);
                showToast(error.isEmpty() ? QStringLiteral("No game found inside %1").arg(QFileInfo(m_romPath).fileName())
                                          : QStringLiteral("Couldn't unpack the game: %1").arg(error),
                          6000);
                return;
            }
            showToast(QString());
            m_title = QFileInfo(game).completeBaseName(); // "Super Mario 64", not "Super_Mario_64"
            emit gameStarting(m_romPath);
            m_session.start(corePath, game, &m_audio);
        });
    }).detach();
}

void GameController::closeGame()
{
    ++m_launchId; // drops a game that's still being unpacked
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

void GameController::requestLeave()
{
    if (m_running && m_confirmLeave)
        emit leaveRequested();
    else
        closeGame();
}

void GameController::saveStateAndClose()
{
    if (!m_running) {
        closeGame();
        return;
    }
    m_session.saveState(m_slot);
    // Commands run in order on the emulation thread: once this one runs, the
    // state is on disk and the game can stop.
    m_session.runOnCore([this](gt::LibretroCore &) {
        QMetaObject::invokeMethod(this, [this] { closeGame(); }, Qt::QueuedConnection);
    });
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

void GameController::setConfirmLeave(bool enabled)
{
    if (enabled == m_confirmLeave)
        return;
    m_confirmLeave = enabled;
    QSettings(gt::paths::settingsFile(), QSettings::IniFormat).setValue("general/confirmLeave", enabled);
    emit confirmLeaveChanged();
}

void GameController::setFullscreenOnStart(bool enabled)
{
    if (enabled == m_fullscreenOnStart)
        return;
    m_fullscreenOnStart = enabled;
    QSettings(gt::paths::settingsFile(), QSettings::IniFormat).setValue("video/fullscreenOnStart", enabled);
    emit fullscreenOnStartChanged();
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
