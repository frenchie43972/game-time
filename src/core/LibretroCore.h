#pragma once

#include <QLibrary>
#include <QString>
#include <QStringList>

#include <libretro.h>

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

// Loads one libretro core DLL and resolves its entry points.
//
// Phase 0: load, validate, and read core info.
// Phase 1 adds: callbacks, retro_init, loading a game, and running frames.
class LibretroCore {
public:
    LibretroCore() = default;
    ~LibretroCore();

    LibretroCore(const LibretroCore &) = delete;
    LibretroCore &operator=(const LibretroCore &) = delete;

    // Returns false and sets errorString() if the file can't be loaded,
    // is missing required functions, or targets a different API version.
    bool load(const QString &dllPath);
    void unload();

    bool isLoaded() const { return m_lib.isLoaded(); }
    QString path() const { return m_lib.fileName(); }
    QString errorString() const { return m_error; }
    const CoreInfo &info() const { return m_info; }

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

    QLibrary m_lib;
    Api m_api;
    CoreInfo m_info;
    QString m_error;
};

} // namespace gt
