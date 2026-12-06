#pragma once

#include "audio/SdlAudioSink.h"
#include "core/CoreRegistry.h"
#include "core/EmulationSession.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QKeyEvent;
class QQmlEngine;
class QJSEngine;

// The bridge between the UI and the emulator: opens games, owns the session,
// maps keyboard input, and exposes state to QML as the GameController singleton.
class GameController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool fastForward READ fastForward NOTIFY fastForwardChanged)
    Q_PROPERTY(int slot READ slot WRITE setSlot NOTIFY slotChanged)
    Q_PROPERTY(ScaleMode scaleMode READ scaleMode WRITE setScaleMode NOTIFY scaleModeChanged)
    Q_PROPERTY(QString title READ title NOTIFY runningChanged)
    Q_PROPERTY(QString coreName READ coreName NOTIFY runningChanged)
    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)
    Q_PROPERTY(int coreCount READ coreCount NOTIFY coresChanged)
    Q_PROPERTY(QString coresSummary READ coresSummary NOTIFY coresChanged)
    Q_PROPERTY(QStringList romNameFilters READ romNameFilters NOTIFY coresChanged)
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool fullscreenOnStart READ fullscreenOnStart WRITE setFullscreenOnStart NOTIFY fullscreenOnStartChanged)
    // Ask "Leave game?" when Esc (or Back + Start) is pressed in a game.
    Q_PROPERTY(bool confirmLeave READ confirmLeave WRITE setConfirmLeave NOTIFY confirmLeaveChanged)

public:
    enum ScaleMode { Integer, Fit, Stretch };
    Q_ENUM(ScaleMode)

    // Deliberately not default-constructible: QML would otherwise construct its
    // own instance instead of calling create() to get the one from main().
    explicit GameController(QObject *parent);
    ~GameController() override;

    // QML singleton factory: hands QML the instance created in main().
    static GameController *create(QQmlEngine *, QJSEngine *);
    static GameController *instance() { return s_instance; }

    void scanCores(const QStringList &dirs);
    void setCoreOverride(const QString &corePath) { m_coreOverride = corePath; }

    // systemId picks the core; when empty it's worked out from the file.
    // databaseName (No-Intro / Redump name, if known) helps find the game's cheats.
    // discs: every disc of a multi-disc game stored one file per disc (pathOrUrl
    // is one of them); they're started together so the next-disc hotkey works.
    Q_INVOKABLE void openRom(const QString &pathOrUrl, const QString &systemId = QString(),
                             const QString &databaseName = QString(), const QStringList &discs = QStringList());
    // The running game's system id and database name ("" when unknown).
    QString systemId() const { return m_systemId; }
    QString databaseName() const { return m_databaseName; }
    Q_INVOKABLE void closeGame();
    // Saves a state in the current slot, then leaves the game once it's written.
    Q_INVOKABLE void saveStateAndClose();
    // The "back to library" hotkey: asks first when confirmLeave is on.
    void requestLeave();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void saveState();
    Q_INVOKABLE void loadState();
    Q_INVOKABLE void releaseAllKeys();
    Q_INVOKABLE void showToast(const QString &text, int ms = 2500);

    gt::EmulationSession *session() { return &m_session; }

    bool running() const { return m_running; }
    bool loading() const { return m_loading; }
    bool paused() const { return m_paused; }
    bool fastForward() const { return m_fastForward; }
    int slot() const { return m_slot; }
    void setSlot(int slot);
    ScaleMode scaleMode() const { return m_scaleMode; }
    void setScaleMode(ScaleMode mode);
    QString title() const { return m_title; }
    QString coreName() const { return m_session.coreName(); }
    QString toast() const { return m_toast; }
    int coreCount() const { return int(m_registry.cores().size()); }
    QString coresSummary() const;
    QStringList romNameFilters() const;
    int volume() const { return m_volume; }
    void setVolume(int volume);
    bool fullscreenOnStart() const { return m_fullscreenOnStart; }
    void setFullscreenOnStart(bool enabled);
    bool confirmLeave() const { return m_confirmLeave; }
    void setConfirmLeave(bool enabled);
    void setFastForward(bool enabled);

signals:
    void gameStarting(const QString &romPath); // just before the core loads (per-game settings)
    void gameStarted(const QString &romPath);
    void gameStopped(const QString &romPath, qint64 playedSeconds);
    void volumeChanged();
    void fullscreenOnStartChanged();
    void confirmLeaveChanged();
    void leaveRequested(); // show the "Leave game?" box
    void runningChanged();
    void loadingChanged();
    void pausedChanged();
    void fastForwardChanged();
    void slotChanged();
    void scaleModeChanged();
    void toastChanged();
    void coresChanged();
    void fullscreenToggleRequested();
    void cheatsRequested(); // F9: open the cheat menu

private:
    void setRunning(bool running);
    void setLoading(bool loading);
    void finishPlaySession();

    static GameController *s_instance;

    // Playtime of the current session, excluding time spent paused.
    QString m_romPath;
    QElapsedTimer m_playClock;
    qint64 m_playedMs = 0;
    bool m_sessionActive = false;

    int m_volume = 100;
    bool m_fullscreenOnStart = false;
    bool m_confirmLeave = true;

    gt::CoreRegistry m_registry;
    gt::EmulationSession m_session;
    SdlAudioSink m_audio;
    QTimer m_toastTimer;
    QString m_coreOverride;
    quint64 m_launchId = 0; // bumped per launch, so a slow unpack can't start a stale game

    bool m_running = false;
    bool m_loading = false;
    bool m_paused = false;
    bool m_fastForward = false;
    int m_slot = 0;
    ScaleMode m_scaleMode = Integer;
    QString m_title;
    QString m_systemId;
    QString m_databaseName;
    QString m_toast;
};
