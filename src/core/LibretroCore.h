#pragma once

#include <QByteArray>
#include <QLibrary>
#include <QMap>
#include <QString>
#include <QStringList>

#include <libretro.h>

#include <cstdint>

namespace gt {

// Static facts a core reports about itself before any game is loaded.
struct CoreInfo {
    QString name;
    QString version;
    QStringList extensions;    // lower-case, without dots: {"nes", "fds"}
    bool needFullPath = false; // core wants a file path instead of ROM bytes in memory
    bool blockExtract = false; // core handles archives itself; don't unzip for it
    unsigned apiVersion = 0;
};

// One core option (legacy SET_VARIABLES format) and its current value.
struct CoreOption {
    QByteArray key;
    QString description;
    QList<QByteArray> values; // first is the core's default
    QByteArray value;
};

// What a running core needs from the frontend. All calls arrive on the thread
// that calls LibretroCore::run() (the emulation thread).
class CoreFrontend {
public:
    virtual ~CoreFrontend() = default;

    // data == nullptr means "repeat the previous frame".
    virtual void videoFrame(const void *data, unsigned width, unsigned height, size_t pitch,
                            retro_pixel_format format) = 0;
    // Interleaved stereo int16. Returns the number of frames consumed.
    virtual size_t audioBatch(const int16_t *data, size_t frames) = 0;
    virtual void inputPoll() = 0;
    virtual int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id) = 0;

    virtual void avInfoChanged(const retro_system_av_info &) {}

    // GPU rendering (RETRO_ENVIRONMENT_SET_HW_RENDER). A frontend that returns
    // true from hwRenderSupported() gets hwCreate() once the game is loaded and
    // hwDestroy() when it's unloaded; videoFrame() then receives
    // RETRO_HW_FRAME_BUFFER_VALID as data when the core drew into hwFramebuffer().
    virtual bool hwRenderSupported(const retro_hw_render_callback &) { return false; }
    virtual bool hwCreate(const retro_hw_render_callback &, unsigned, unsigned, QString *) { return false; }
    virtual void hwMakeCurrent() {}
    virtual void hwDestroy() {}
    virtual uintptr_t hwFramebuffer() { return 0; }
    virtual retro_proc_address_t hwProcAddress(const char *) { return nullptr; }
    virtual void coreMessage(const QString &) {}
    virtual bool fastForwarding() const { return false; }
};

// Hosts one libretro core DLL.
//
// Lifecycle: load() -> initialize() -> loadGame() -> run()... -> unload().
// libretro callbacks carry no user pointer, so only one core can be active
// (initialized) per process at a time — that matches how the app works.
class LibretroCore {
public:
    LibretroCore() = default;
    ~LibretroCore();

    LibretroCore(const LibretroCore &) = delete;
    LibretroCore &operator=(const LibretroCore &) = delete;

    // Loads the DLL, checks every entry point and the API version, reads CoreInfo.
    bool load(const QString &dllPath);
    // Unloads the game (if any), deinitializes the core, and frees the DLL.
    void unload();

    // Connects callbacks and calls retro_init(). Directories are where the core
    // looks for BIOS files and may write its own save files.
    bool initialize(CoreFrontend *frontend, const QString &systemDir, const QString &saveDir);
    bool loadGame(const QString &romPath);

    void run();
    void reset();

    // Empty if the core doesn't support save states.
    QByteArray serialize();
    bool unserialize(const QByteArray &state);

    // Multi-disc games (disk control interface). discCount() is 0 when the core
    // doesn't offer it. switchDisc() opens the tray, swaps, and closes it.
    int discCount();
    int currentDisc();
    bool switchDisc(int index);

    void *memoryData(unsigned id);
    size_t memorySize(unsigned id);

    // Cheat codes, decoded by the core (Game Genie, Action Replay, ...).
    void cheatReset();
    void cheatSet(unsigned index, bool enabled, const QByteArray &code);

    bool isLoaded() const { return m_lib.isLoaded(); }
    bool isGameLoaded() const { return m_gameLoaded; }
    bool usesHardwareRendering() const { return m_hwEnabled; }
    QString path() const { return m_lib.fileName(); }
    QString errorString() const { return m_error; }
    const CoreInfo &info() const { return m_info; }
    const retro_system_av_info &avInfo() const { return m_av; }
    retro_pixel_format pixelFormat() const { return m_pixelFormat; }

    // Current value of a core option, e.g. variable("mesen_aspect_ratio").
    QByteArray variable(const QByteArray &key) const { return m_variables.value(key); }
    // Every option the core declared, with current values.
    QList<CoreOption> options() const;
    // Changes an option; the core sees it on its next GET_VARIABLE_UPDATE.
    bool setVariable(const QByteArray &key, const QByteArray &value);
    // Values to use instead of the core's defaults (per-game settings). Set before loadGame().
    void setVariableOverrides(const QMap<QByteArray, QByteArray> &values) { m_variableOverrides = values; }

private:
    // One pointer per libretro entry point, named without the "retro_" prefix.
    struct Api {
        decltype(&retro_set_environment) set_environment = nullptr;
        decltype(&retro_set_video_refresh) set_video_refresh = nullptr;
        decltype(&retro_set_audio_sample) set_audio_sample = nullptr;
        decltype(&retro_set_audio_sample_batch) set_audio_sample_batch = nullptr;
        decltype(&retro_set_input_poll) set_input_poll = nullptr;
        decltype(&retro_set_input_state) set_input_state = nullptr;
        decltype(&retro_init) init = nullptr;
        decltype(&retro_deinit) deinit = nullptr;
        decltype(&retro_api_version) api_version = nullptr;
        decltype(&retro_get_system_info) get_system_info = nullptr;
        decltype(&retro_get_system_av_info) get_system_av_info = nullptr;
        decltype(&retro_set_controller_port_device) set_controller_port_device = nullptr;
        decltype(&retro_reset) reset = nullptr;
        decltype(&retro_run) run = nullptr;
        decltype(&retro_serialize_size) serialize_size = nullptr;
        decltype(&retro_serialize) serialize = nullptr;
        decltype(&retro_unserialize) unserialize = nullptr;
        decltype(&retro_cheat_reset) cheat_reset = nullptr;
        decltype(&retro_cheat_set) cheat_set = nullptr;
        decltype(&retro_load_game) load_game = nullptr;
        decltype(&retro_load_game_special) load_game_special = nullptr;
        decltype(&retro_unload_game) unload_game = nullptr;
        decltype(&retro_get_region) get_region = nullptr;
        decltype(&retro_get_memory_data) get_memory_data = nullptr;
        decltype(&retro_get_memory_size) get_memory_size = nullptr;
    };

    bool resolveSymbols();
    bool fail(const QString &message);
    bool environment(unsigned cmd, void *data);
    void makeActive();

    // C callbacks handed to the core; they forward to the active instance.
    static bool RETRO_CALLCONV envCallback(unsigned cmd, void *data);
    static void RETRO_CALLCONV videoCallback(const void *data, unsigned w, unsigned h, size_t pitch);
    static void RETRO_CALLCONV audioSampleCallback(int16_t left, int16_t right);
    static size_t RETRO_CALLCONV audioBatchCallback(const int16_t *data, size_t frames);
    static void RETRO_CALLCONV inputPollCallback();
    static int16_t RETRO_CALLCONV inputStateCallback(unsigned port, unsigned device, unsigned index,
                                                     unsigned id);
    static void RETRO_CALLCONV logCallback(enum retro_log_level level, const char *fmt, ...);
    static uintptr_t RETRO_CALLCONV hwFramebufferCallback();
    static retro_proc_address_t RETRO_CALLCONV hwProcAddressCallback(const char *symbol);

    QLibrary m_lib;
    Api m_api;
    CoreInfo m_info;
    QString m_error;

    CoreFrontend *m_frontend = nullptr;
    bool m_initialized = false;
    bool m_gameLoaded = false;
    retro_system_av_info m_av{};
    retro_pixel_format m_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555; // libretro default
    QByteArray m_systemDir;
    QByteArray m_saveDir;
    QByteArray m_gamePath;
    QByteArray m_gameData;
    QMap<QByteArray, QByteArray> m_variables;
    bool m_variablesDirty = false;
    QList<CoreOption> m_options; // declarations (value unused here)
    QMap<QByteArray, QByteArray> m_variableOverrides;
    retro_disk_control_ext_callback m_disk{};
    retro_hw_render_callback m_hw{};
    bool m_hwEnabled = false;
};

} // namespace gt
