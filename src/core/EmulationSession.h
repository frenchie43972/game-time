#pragma once

#include "core/AudioSink.h"
#include "core/GlRenderer.h"
#include "core/InputState.h"
#include "core/LibretroCore.h"
#include "core/Rewind.h"

#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace gt {

// Runs one game on a dedicated emulation thread.
//
// Every call into the core (load, run, save state, unload) happens on that
// thread. Public methods are called from the UI thread and are thread-safe;
// signals are delivered to the UI thread.
class EmulationSession : public QObject, private CoreFrontend {
    Q_OBJECT

public:
    static constexpr int kFastForwardSpeed = 4; // frames per tick while fast-forwarding
    static constexpr int kStateSlots = 10;

    explicit EmulationSession(QObject *parent = nullptr);
    ~EmulationSession() override;

    // Starts the emulation thread. Emits started() or failed().
    void start(const QString &corePath, const QString &romPath, AudioSink *audio);
    // Saves battery RAM, unloads the core, and joins the thread. Blocking.
    void stop();
    bool isRunning() const { return m_running.load(); }

    void setPaused(bool paused);
    bool isPaused() const { return m_paused.load(); }
    void setFastForward(bool enabled);
    bool isFastForward() const { return m_fastForward.load(); }

    void reset();
    void saveState(int slot);
    void loadState(int slot);
    void nextDisc(); // multi-disc games: swap to the next disc

    // Runs fn on the emulation thread with the loaded core; dropped if no game is running.
    void runOnCore(std::function<void(LibretroCore &)> fn);
    // Called on the emulation thread before each frame (cheats that write RAM).
    // Cleared when a game starts.
    void setFrameHook(std::function<void(LibretroCore &)> hook);

    InputState &input() { return m_input; }

    // Rewind (Phase 5). setRewind() may be called any time; it takes effect on
    // the emulation thread. While setRewinding(true) the game runs backwards.
    void setRewind(bool enabled, int seconds);
    void setRewinding(bool rewinding);
    bool isRewinding() const { return m_rewinding.load(); }

    // Core options. Overrides are applied when the next game starts.
    void setCoreOptionOverrides(const QMap<QByteArray, QByteArray> &values) { m_coreOptionOverrides = values; }
    QList<CoreOption> coreOptions() const;
    void setCoreOption(const QByteArray &key, const QByteArray &value);

    // Copies the latest frame into `out` if it's newer than `serial`.
    bool takeFrame(QImage &out, quint64 &serial);
    QImage currentFrame() const;
    // Display aspect ratio (width / height) the core asked for.
    double aspectRatio() const;

    // Valid after started().
    QString coreName() const { return m_coreName; }
    QString gameName() const { return m_gameName; }
    QString statePath(int slot) const;
    QString sramPath() const;

signals:
    void started();
    void failed(const QString &error);
    void stopped();
    void frameReady();
    void message(const QString &text);
    void coreOptionsChanged();

private:
    void threadMain(QString corePath, QString romPath);
    void post(std::function<void()> fn);
    void drainCommands();
    void loadSram();
    void saveSram(bool force);
    void updateAspect(const retro_system_av_info &av);

    // CoreFrontend (emulation thread)
    void videoFrame(const void *data, unsigned width, unsigned height, size_t pitch,
                    retro_pixel_format format) override;
    size_t audioBatch(const int16_t *data, size_t frames) override;
    void inputPoll() override {}
    int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id) override;
    void avInfoChanged(const retro_system_av_info &av) override;
    void coreMessage(const QString &text) override;
    bool fastForwarding() const override { return m_fastForward.load(); }
    bool hwRenderSupported(const retro_hw_render_callback &request) override;
    bool hwCreate(const retro_hw_render_callback &request, unsigned width, unsigned height, QString *error) override;
    void hwMakeCurrent() override { m_gl.makeCurrent(); }
    void hwDestroy() override { m_gl.destroy(); }
    uintptr_t hwFramebuffer() override { return m_gl.framebuffer(); }
    retro_proc_address_t hwProcAddress(const char *symbol) override { return m_gl.procAddress(symbol); }
    void publishFrame();
    void runRewindTick();
    void refreshCoreOptions();

    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_paused{false};
    std::atomic<bool> m_fastForward{false};

    std::mutex m_commandMutex;
    std::condition_variable m_commandCv;
    std::deque<std::function<void()>> m_commands;

    mutable std::mutex m_frameMutex;
    QImage m_frame;            // latest complete frame (shared with UI)
    quint64 m_frameSerial = 0;
    double m_aspect = 4.0 / 3.0;
    std::atomic<bool> m_frameNotified{false};

    // Emulation thread only
    std::unique_ptr<LibretroCore> m_core;
    QImage m_backFrame;
    GlRenderer m_gl; // GPU cores (N64); surface made on the GUI thread in start()
    AudioSink *m_audio = nullptr;
    QByteArray m_lastSram;
    InputState m_input;
    std::function<void(LibretroCore &)> m_frameHook;

    // Rewind and core options
    Rewinder m_rewinder;                         // emulation thread only
    std::atomic<bool> m_rewinding{false};
    std::atomic<bool> m_rewindEnabled{true};
    std::atomic<int> m_rewindSeconds{20};
    std::atomic<bool> m_rewindConfigDirty{true};
    bool m_rewindWasHeld = false;                // emulation thread only
    double m_fps = 60.0;
    QMap<QByteArray, QByteArray> m_coreOptionOverrides; // UI thread, read at start
    mutable std::mutex m_optionsMutex;
    QList<CoreOption> m_coreOptions;

    // Set before started() is emitted; read-only afterwards.
    QString m_coreName;
    QString m_gameName;
    QStringList m_sramFallbacks; // playlist discs: their old battery saves, if the set has none yet
};

} // namespace gt
