#include "core/EmulationSession.h"

#include "core/Paths.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSaveFile>

#include <chrono>
#include <cstring>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <timeapi.h>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcCore)

namespace gt {

using Clock = std::chrono::steady_clock;

EmulationSession::EmulationSession(QObject *parent)
    : QObject(parent)
{
}

EmulationSession::~EmulationSession()
{
    stop();
}

// --- Control (UI thread) ---------------------------------------------------

void EmulationSession::start(const QString &corePath, const QString &romPath, AudioSink *audio)
{
    stop();

    m_stopRequested = false;
    m_paused = false;
    m_fastForward = false;
    m_rewinding = false;
    m_rewindConfigDirty = true;
    m_input.clear();
    m_audio = audio;
    m_frameHook = nullptr;
    m_coreName.clear();
    m_gameName = QFileInfo(romPath).completeBaseName();
    m_sramFallbacks.clear();
    if (QFileInfo(romPath).suffix().compare(u"m3u", Qt::CaseInsensitive) == 0) {
        QFile playlist(romPath);
        if (playlist.open(QIODevice::ReadOnly | QIODevice::Text))
            for (const QByteArray &line : playlist.readAll().split('\n')) {
                const QString entry = QString::fromUtf8(line).trimmed();
                if (!entry.isEmpty() && !entry.startsWith(u'#'))
                    m_sramFallbacks << QFileInfo(entry).completeBaseName();
            }
    }
    {
        std::lock_guard lock(m_frameMutex);
        m_frame = QImage();
        m_frameSerial = 0;
        m_aspect = 4.0 / 3.0;
    }
    m_frameNotified = false;
    m_gl.prepareSurface(); // GUI thread: only used if the core renders with OpenGL

    m_thread = std::thread(&EmulationSession::threadMain, this, corePath, romPath);
}

void EmulationSession::stop()
{
    if (!m_thread.joinable())
        return;
    m_stopRequested = true;
    m_commandCv.notify_all();
    m_thread.join();
    std::lock_guard lock(m_commandMutex);
    m_commands.clear();
}

void EmulationSession::setPaused(bool paused)
{
    m_paused = paused;
    m_commandCv.notify_all();
}

void EmulationSession::setFastForward(bool enabled)
{
    m_fastForward = enabled;
}

void EmulationSession::setRewind(bool enabled, int seconds)
{
    m_rewindEnabled = enabled;
    m_rewindSeconds = seconds;
    m_rewindConfigDirty = true;
}

void EmulationSession::setRewinding(bool rewinding)
{
    m_rewinding = rewinding;
}

QList<CoreOption> EmulationSession::coreOptions() const
{
    std::lock_guard lock(m_optionsMutex);
    return m_coreOptions;
}

void EmulationSession::setCoreOption(const QByteArray &key, const QByteArray &value)
{
    post([this, key, value] {
        if (m_core->setVariable(key, value))
            refreshCoreOptions();
    });
}

void EmulationSession::refreshCoreOptions()
{
    {
        std::lock_guard lock(m_optionsMutex);
        m_coreOptions = m_core ? m_core->options() : QList<CoreOption>{};
    }
    emit coreOptionsChanged();
}

void EmulationSession::reset()
{
    post([this] {
        m_core->reset();
        emit message(QStringLiteral("Reset"));
    });
}

void EmulationSession::nextDisc()
{
    post([this] {
        const int count = m_core->discCount();
        if (count <= 1) {
            emit message(count == 0 ? QStringLiteral("This game can't change discs")
                                    : QStringLiteral("This game has only one disc. Open its .m3u playlist to play multi-disc games."));
            return;
        }
        const int next = (m_core->currentDisc() + 1) % count;
        emit message(m_core->switchDisc(next) ? QStringLiteral("Disc %1 of %2").arg(next + 1).arg(count)
                                              : QStringLiteral("Couldn't change discs"));
    });
}

void EmulationSession::saveState(int slot)
{
    post([this, slot] {
        const QByteArray state = m_core->serialize();
        if (state.isEmpty()) {
            emit message(QStringLiteral("This core doesn't support save states"));
            return;
        }
        const QString path = statePath(slot);
        paths::ensureDir(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(state) != state.size() || !file.commit()) {
            emit message(QStringLiteral("Couldn't save state %1: %2").arg(slot).arg(file.errorString()));
            return;
        }
        const QImage thumb = currentFrame();
        if (!thumb.isNull())
            thumb.save(path + QStringLiteral(".png"));
        emit message(QStringLiteral("Saved state %1").arg(slot));
    });
}

void EmulationSession::loadState(int slot)
{
    post([this, slot] {
        QFile file(statePath(slot));
        if (!file.open(QIODevice::ReadOnly)) {
            emit message(QStringLiteral("State %1 is empty").arg(slot));
            return;
        }
        if (!m_core->unserialize(file.readAll())) {
            emit message(QStringLiteral("Couldn't load state %1").arg(slot));
            return;
        }
        if (m_audio)
            m_audio->clear();
        emit message(QStringLiteral("Loaded state %1").arg(slot));
    });
}

void EmulationSession::runOnCore(std::function<void(LibretroCore &)> fn)
{
    post([this, fn = std::move(fn)] { fn(*m_core); });
}

void EmulationSession::setFrameHook(std::function<void(LibretroCore &)> hook)
{
    post([this, hook = std::move(hook)] { m_frameHook = hook; });
}

bool EmulationSession::takeFrame(QImage &out, quint64 &serial)
{
    std::lock_guard lock(m_frameMutex);
    m_frameNotified = false;
    if (m_frameSerial == serial || m_frame.isNull())
        return false;
    out = m_frame; // implicitly shared; the emulation thread writes to its own buffer
    serial = m_frameSerial;
    return true;
}

QImage EmulationSession::currentFrame() const
{
    std::lock_guard lock(m_frameMutex);
    return m_frame;
}

double EmulationSession::aspectRatio() const
{
    std::lock_guard lock(m_frameMutex);
    return m_aspect;
}

QString EmulationSession::statePath(int slot) const
{
    return QStringLiteral("%1/%2/%3.state%4")
        .arg(paths::statesDir(), m_coreName, m_gameName)
        .arg(slot);
}

QString EmulationSession::sramPath() const
{
    return QStringLiteral("%1/%2/%3.srm").arg(paths::savesDir(), m_coreName, m_gameName);
}

void EmulationSession::post(std::function<void()> fn)
{
    if (!m_running)
        return;
    {
        std::lock_guard lock(m_commandMutex);
        m_commands.push_back(std::move(fn));
    }
    m_commandCv.notify_all();
}

// --- Emulation thread --------------------------------------------------------

void EmulationSession::threadMain(QString corePath, QString romPath)
{
#ifdef _WIN32
    timeBeginPeriod(1); // 1 ms sleep granularity for frame pacing
#endif

    auto core = std::make_unique<LibretroCore>();
    const bool ok = core->load(corePath)
                    && (core->setVariableOverrides(m_coreOptionOverrides), true)
                    && core->initialize(this, paths::ensureDir(paths::biosDir()),
                                        paths::ensureDir(paths::savesDir()))
                    && core->loadGame(romPath);
    if (!ok) {
        const QString error = core->errorString();
        core.reset();
#ifdef _WIN32
        timeEndPeriod(1);
#endif
        emit failed(error);
        return;
    }

    m_core = std::move(core);
    m_coreName = m_core->info().name;
    const retro_system_av_info av = m_core->avInfo();
    updateAspect(av);

    const double fps = av.timing.fps > 1.0 ? av.timing.fps : 60.0;
    m_fps = fps;
    refreshCoreOptions();
    if (m_audio && av.timing.sample_rate > 0)
        m_audio->open(av.timing.sample_rate);

    loadSram();
    m_running = true;
    emit started();
    qCInfo(lcCore, "Running %s with %s at %.3f fps", qPrintable(m_gameName), qPrintable(m_coreName), fps);

    const auto frameTime = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / fps));
    const int sramCheckFrames = int(fps * 5); // look for battery-save changes every ~5 s
    int framesSinceSramCheck = 0;
    bool audioPaused = false;
    int rewindRetryFrames = 0;
    int rewindRetries = 0;
    auto next = Clock::now();

    while (!m_stopRequested) {
        drainCommands();

        const bool paused = m_paused;
        if (m_audio && paused != audioPaused) {
            m_audio->setPaused(paused);
            audioPaused = paused;
        }
        if (paused) {
            std::unique_lock lock(m_commandMutex);
            m_commandCv.wait_for(lock, std::chrono::milliseconds(50),
                                 [this] { return m_stopRequested || !m_paused || !m_commands.empty(); });
            next = Clock::now();
            continue;
        }

        if (m_rewindConfigDirty.exchange(false)) {
            m_rewinder.configure(*m_core, m_rewindEnabled, m_rewindSeconds, m_fps);
            // Some cores (Mupen64Plus) can't save a state until the game has run
            // for a moment: check again over the first few seconds.
            rewindRetryFrames = m_rewindEnabled && !m_rewinder.available() && rewindRetries++ < 10 ? 30 : 0;
        } else if (rewindRetryFrames > 0 && --rewindRetryFrames == 0) {
            m_rewindConfigDirty = true;
        }
        if (m_rewinding || m_rewindWasHeld) {
            runRewindTick();
        } else {
            const int runs = m_fastForward ? kFastForwardSpeed : 1;
            for (int i = 0; i < runs; ++i) {
                if (m_frameHook)
                    m_frameHook(*m_core);
                m_core->run();
                m_rewinder.frameDone(*m_core);
            }
        }

        if (++framesSinceSramCheck >= sramCheckFrames) {
            framesSinceSramCheck = 0;
            saveSram(false);
        }

        next += frameTime;
        const auto now = Clock::now();
        if (now - next > std::chrono::milliseconds(250))
            next = now; // fell far behind (debugger, window drag): don't try to catch up
        else
            std::this_thread::sleep_until(next);
    }

    saveSram(true);
    m_rewinder.clear();
    if (m_audio)
        m_audio->close();
    m_core.reset(); // unload game, deinit, free DLL
    m_running = false;

#ifdef _WIN32
    timeEndPeriod(1);
#endif
    emit stopped();
}

void EmulationSession::runRewindTick()
{
    const bool held = m_rewinding;
    if (held && !m_rewindWasHeld && !m_rewinder.available())
        emit message(m_rewinder.unavailableReason());
    m_rewindWasHeld = held;
    if (!held) { // just let go: play on from here
        if (m_audio)
            m_audio->clear();
        m_core->run();
        m_rewinder.frameDone(*m_core);
        return;
    }
    if (!m_rewinder.available()) {
        m_core->run(); // nothing to rewind to: keep playing
        return;
    }
    // Step back one captured state and show it. Running a frame from the
    // restored state draws its picture; the audio is dropped while rewinding.
    if (m_rewinder.stepBack(*m_core))
        m_core->run();
}

void EmulationSession::drainCommands()
{
    std::deque<std::function<void()>> commands;
    {
        std::lock_guard lock(m_commandMutex);
        commands.swap(m_commands);
    }
    for (auto &command : commands)
        command();
}

void EmulationSession::loadSram()
{
    const size_t size = m_core->memorySize(RETRO_MEMORY_SAVE_RAM);
    auto *data = static_cast<char *>(m_core->memoryData(RETRO_MEMORY_SAVE_RAM));
    if (size == 0 || !data)
        return;

    QFile file(sramPath());
    if (!file.exists()) {
        // A multi-disc game started from a playlist: carry on from the newest
        // save made while its discs were played one at a time.
        QDateTime newest;
        for (const QString &disc : std::as_const(m_sramFallbacks)) {
            const QFileInfo fi(QStringLiteral("%1/%2/%3.srm").arg(paths::savesDir(), m_coreName, disc));
            if (fi.isFile() && (!newest.isValid() || fi.lastModified() > newest)) {
                newest = fi.lastModified();
                file.setFileName(fi.absoluteFilePath());
            }
        }
    }
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray saved = file.read(qint64(size));
        std::memcpy(data, saved.constData(), size_t(saved.size()));
        qCInfo(lcCore, "Loaded battery save %s", qPrintable(file.fileName()));
    }
    m_lastSram = QByteArray(data, qsizetype(size));
}

void EmulationSession::saveSram(bool force)
{
    const size_t size = m_core ? m_core->memorySize(RETRO_MEMORY_SAVE_RAM) : 0;
    const auto *data = m_core ? static_cast<const char *>(m_core->memoryData(RETRO_MEMORY_SAVE_RAM)) : nullptr;
    if (size == 0 || !data)
        return;

    const QByteArray current(data, qsizetype(size));
    const QString path = sramPath();
    if (current == m_lastSram && (!force || QFile::exists(path)))
        return;
    if (!QFile::exists(path) && current.count('\0') == current.size())
        return; // never written by the game: don't create an empty save file

    paths::ensureDir(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(current) == current.size() && file.commit())
        m_lastSram = current;
    else
        qCWarning(lcCore, "Couldn't write battery save %s: %s", qPrintable(path), qPrintable(file.errorString()));
}

void EmulationSession::updateAspect(const retro_system_av_info &av)
{
    const auto &g = av.geometry;
    double aspect = g.aspect_ratio > 0.0f ? double(g.aspect_ratio) : 0.0;
    if (aspect <= 0.0 && g.base_height > 0)
        aspect = double(g.base_width) / double(g.base_height);
    if (aspect <= 0.0)
        aspect = 4.0 / 3.0;
    std::lock_guard lock(m_frameMutex);
    m_aspect = aspect;
}

void EmulationSession::videoFrame(const void *data, unsigned width, unsigned height, size_t pitch,
                                  retro_pixel_format format)
{
    if (!data || width == 0 || height == 0)
        return; // duplicate frame: keep showing the previous one

    if (data == RETRO_HW_FRAME_BUFFER_VALID) {
        m_backFrame = m_gl.readFrame(width, height);
        if (!m_backFrame.isNull())
            publishFrame();
        return;
    }

    QImage::Format qtFormat = QImage::Format_RGB32;
    int bytesPerPixel = 4;
    switch (format) {
    case RETRO_PIXEL_FORMAT_XRGB8888: qtFormat = QImage::Format_RGB32; bytesPerPixel = 4; break;
    case RETRO_PIXEL_FORMAT_RGB565: qtFormat = QImage::Format_RGB16; bytesPerPixel = 2; break;
    case RETRO_PIXEL_FORMAT_0RGB1555: qtFormat = QImage::Format_RGB555; bytesPerPixel = 2; break;
    default: return;
    }

    if (m_backFrame.width() != int(width) || m_backFrame.height() != int(height)
        || m_backFrame.format() != qtFormat)
        m_backFrame = QImage(int(width), int(height), qtFormat);

    const auto *src = static_cast<const uchar *>(data);
    const size_t rowBytes = size_t(width) * size_t(bytesPerPixel);
    for (unsigned y = 0; y < height; ++y) {
        uchar *dst = m_backFrame.scanLine(int(y)); // detaches if the UI still holds this buffer
        std::memcpy(dst, src + y * pitch, rowBytes);
        if (format == RETRO_PIXEL_FORMAT_XRGB8888) {
            auto *px = reinterpret_cast<uint32_t *>(dst);
            for (unsigned x = 0; x < width; ++x)
                px[x] |= 0xff000000u; // the X byte is undefined; Qt expects opaque alpha
        }
    }
    publishFrame();
}

void EmulationSession::publishFrame()
{
    {
        std::lock_guard lock(m_frameMutex);
        std::swap(m_frame, m_backFrame);
        ++m_frameSerial;
    }
    if (!m_frameNotified.exchange(true))
        emit frameReady();
}

bool EmulationSession::hwRenderSupported(const retro_hw_render_callback &request)
{
    return request.context_type == RETRO_HW_CONTEXT_OPENGL || request.context_type == RETRO_HW_CONTEXT_OPENGL_CORE;
}

bool EmulationSession::hwCreate(const retro_hw_render_callback &request, unsigned width, unsigned height,
                                QString *error)
{
    return m_gl.create(request, width, height, error);
}

size_t EmulationSession::audioBatch(const int16_t *data, size_t frames)
{
    if (m_audio && !m_fastForward && !(m_rewinding && m_rewinder.available()))
        m_audio->push(data, frames);
    return frames;
}

int16_t EmulationSession::inputState(unsigned port, unsigned device, unsigned index, unsigned id)
{
    const int p = int(port);
    switch (device & RETRO_DEVICE_MASK) {
    case RETRO_DEVICE_JOYPAD: {
        uint32_t buttons = m_input.buttons(p);
        if (m_input.dpadAsLeftStick()) // N64: the D-pad keys move the stick instead
            buttons &= ~((1u << RETRO_DEVICE_ID_JOYPAD_UP) | (1u << RETRO_DEVICE_ID_JOYPAD_DOWN)
                         | (1u << RETRO_DEVICE_ID_JOYPAD_LEFT) | (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT));
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
            return int16_t(buttons & 0xffffu);
        return id < 16 && ((buttons >> id) & 1u) ? 1 : 0;
    }
    case RETRO_DEVICE_ANALOG:
        if (index == RETRO_DEVICE_INDEX_ANALOG_BUTTON) // analog triggers: fully pressed or not
            return id < 16 && m_input.button(p, id) ? 0x7fff : 0;
        if (index > RETRO_DEVICE_INDEX_ANALOG_RIGHT || id > RETRO_DEVICE_ID_ANALOG_Y)
            return 0;
        return m_input.stickValue(p, int(index), int(id));
    default:
        return 0;
    }
}

void EmulationSession::avInfoChanged(const retro_system_av_info &av)
{
    m_gl.resize(av.geometry.max_width, av.geometry.max_height);
    updateAspect(av);
}

void EmulationSession::coreMessage(const QString &text)
{
    emit message(text);
}

} // namespace gt
