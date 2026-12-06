#include "core/LibretroCore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <utility>

Q_LOGGING_CATEGORY(lcCore, "gametime.core")

namespace gt {

namespace {
LibretroCore *s_active = nullptr; // the core whose callbacks are live
}

LibretroCore::~LibretroCore()
{
    unload();
}

// --- Loading ---------------------------------------------------------------

bool LibretroCore::load(const QString &dllPath)
{
    unload();

    if (!QFileInfo::exists(dllPath))
        return fail(QStringLiteral("Core file not found: %1").arg(dllPath));

    m_lib.setFileName(QFileInfo(dllPath).absoluteFilePath());
    if (!m_lib.load())
        return fail(QStringLiteral("Could not load core: %1").arg(m_lib.errorString()));

    if (!resolveSymbols())
        return false;

    const unsigned api = m_api.api_version();
    if (api != RETRO_API_VERSION)
        return fail(QStringLiteral("Core uses libretro API version %1; expected %2")
                        .arg(api)
                        .arg(RETRO_API_VERSION));

    // Safe to call before retro_init(). The strings belong to the core, so copy them.
    retro_system_info si{};
    m_api.get_system_info(&si);
    m_info.name = QString::fromUtf8(si.library_name ? si.library_name : "");
    m_info.version = QString::fromUtf8(si.library_version ? si.library_version : "");
    m_info.extensions = QString::fromUtf8(si.valid_extensions ? si.valid_extensions : "")
                            .toLower()
                            .split(u'|', Qt::SkipEmptyParts);
    m_info.needFullPath = si.need_fullpath;
    m_info.blockExtract = si.block_extract;
    m_info.apiVersion = api;

    if (m_info.name.isEmpty())
        return fail(QStringLiteral("Core did not report a name"));

    return true;
}

void LibretroCore::unload()
{
    if (m_lib.isLoaded()) {
        makeActive();
        if (m_hwEnabled && m_frontend) {
            m_frontend->hwMakeCurrent();
            if (m_gameLoaded && m_hw.context_destroy)
                m_hw.context_destroy();
        }
        if (m_gameLoaded)
            m_api.unload_game();
        // retro_deinit can still touch the core's OpenGL objects (Mupen64Plus-Next
        // does), so the context goes only after it, as in RetroArch.
        if (m_initialized)
            m_api.deinit();
        if (m_hwEnabled && m_frontend)
            m_frontend->hwDestroy();
        m_lib.unload();
    }
    if (s_active == this)
        s_active = nullptr;

    m_api = {};
    m_info = {};
    m_error.clear();
    m_frontend = nullptr;
    m_initialized = false;
    m_gameLoaded = false;
    m_av = {};
    m_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
    m_hw = {};
    m_hwEnabled = false;
    m_gamePath.clear();
    m_gameData.clear();
    m_variables.clear();
    m_variablesDirty = false;
    m_options.clear();
    m_disk = {};
}

bool LibretroCore::initialize(CoreFrontend *frontend, const QString &systemDir, const QString &saveDir)
{
    if (!isLoaded())
        return fail(QStringLiteral("No core loaded"));
    if (m_initialized)
        return true;

    m_frontend = frontend;
    m_systemDir = QDir::toNativeSeparators(systemDir).toUtf8();
    m_saveDir = QDir::toNativeSeparators(saveDir).toUtf8();

    // Order matters: libretro guarantees only that set_environment precedes
    // retro_init; the other callbacks are set after it (some cores, e.g.
    // Mesen, need objects that retro_init creates).
    makeActive();
    m_api.set_environment(&envCallback);
    m_api.init();
    m_initialized = true;
    m_api.set_video_refresh(&videoCallback);
    m_api.set_audio_sample(&audioSampleCallback);
    m_api.set_audio_sample_batch(&audioBatchCallback);
    m_api.set_input_poll(&inputPollCallback);
    m_api.set_input_state(&inputStateCallback);
    return true;
}

bool LibretroCore::loadGame(const QString &romPath)
{
    if (!m_initialized)
        return fail(QStringLiteral("Core is not initialized"));

    const QFileInfo fi(romPath);
    if (!fi.isFile())
        return fail(QStringLiteral("Game file not found: %1").arg(romPath));

    m_gamePath = QDir::toNativeSeparators(fi.absoluteFilePath()).toUtf8();
    retro_game_info game{};
    game.path = m_gamePath.constData();

    if (!m_info.needFullPath) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly))
            return fail(QStringLiteral("Could not read game file: %1").arg(f.errorString()));
        m_gameData = f.readAll();
        game.data = m_gameData.constData();
        game.size = size_t(m_gameData.size());
    }

    makeActive();
    if (!m_api.load_game(&game)) {
        m_hwEnabled = false;
        return fail(QStringLiteral("%1 could not load this game").arg(m_info.name));
    }

    m_gameLoaded = true;
    m_api.get_system_av_info(&m_av);

    if (m_hwEnabled) {
        QString error;
        if (!m_frontend->hwCreate(m_hw, m_av.geometry.max_width, m_av.geometry.max_height, &error)) {
            m_api.unload_game();
            m_gameLoaded = false;
            m_hwEnabled = false;
            return fail(error.isEmpty() ? QStringLiteral("Couldn't set up graphics for this core") : error);
        }
        if (m_hw.context_reset)
            m_hw.context_reset();
    }
    return true;
}

// --- Running ---------------------------------------------------------------

void LibretroCore::run()
{
    makeActive();
    m_api.run();
}

void LibretroCore::reset()
{
    makeActive();
    m_api.reset();
}

QByteArray LibretroCore::serialize()
{
    makeActive();
    const size_t size = m_api.serialize_size();
    if (size == 0)
        return {};
    QByteArray state(qsizetype(size), Qt::Uninitialized);
    if (!m_api.serialize(state.data(), size))
        return {};
    return state;
}

bool LibretroCore::unserialize(const QByteArray &state)
{
    if (state.isEmpty())
        return false;
    makeActive();
    return m_api.unserialize(state.constData(), size_t(state.size()));
}

QList<CoreOption> LibretroCore::options() const
{
    QList<CoreOption> list = m_options;
    for (CoreOption &o : list)
        o.value = m_variables.value(o.key);
    return list;
}

bool LibretroCore::setVariable(const QByteArray &key, const QByteArray &value)
{
    const auto it = std::find_if(m_options.cbegin(), m_options.cend(), [&key](const CoreOption &o) { return o.key == key; });
    if (it == m_options.cend() || !it->values.contains(value))
        return false;
    if (m_variables.value(key) != value) {
        m_variables.insert(key, value);
        m_variablesDirty = true;
    }
    return true;
}

int LibretroCore::discCount()
{
    makeActive();
    return m_gameLoaded && m_disk.get_num_images ? int(m_disk.get_num_images()) : 0;
}

int LibretroCore::currentDisc()
{
    makeActive();
    return m_gameLoaded && m_disk.get_image_index ? int(m_disk.get_image_index()) : 0;
}

bool LibretroCore::switchDisc(int index)
{
    if (index < 0 || index >= discCount() || !m_disk.set_eject_state || !m_disk.set_image_index)
        return false;
    makeActive();
    if (!m_disk.set_eject_state(true))
        return false;
    const bool ok = m_disk.set_image_index(unsigned(index));
    m_disk.set_eject_state(false);
    return ok;
}

void *LibretroCore::memoryData(unsigned id)
{
    return m_gameLoaded ? m_api.get_memory_data(id) : nullptr;
}

size_t LibretroCore::memorySize(unsigned id)
{
    return m_gameLoaded ? m_api.get_memory_size(id) : 0;
}

void LibretroCore::cheatReset()
{
    if (m_gameLoaded)
        m_api.cheat_reset();
}

void LibretroCore::cheatSet(unsigned index, bool enabled, const QByteArray &code)
{
    if (m_gameLoaded)
        m_api.cheat_set(index, enabled, code.constData());
}

// --- Environment -----------------------------------------------------------

bool LibretroCore::environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *static_cast<bool *>(data) = true;
        return true;

    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *static_cast<const char **>(data) = m_systemDir.isEmpty() ? nullptr : m_systemDir.constData();
        return true;

    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char **>(data) = m_saveDir.isEmpty() ? nullptr : m_saveDir.constData();
        return true;

    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        const auto format = *static_cast<const retro_pixel_format *>(data);
        if (format != RETRO_PIXEL_FORMAT_0RGB1555 && format != RETRO_PIXEL_FORMAT_XRGB8888
            && format != RETRO_PIXEL_FORMAT_RGB565)
            return false;
        m_pixelFormat = format;
        return true;
    }

    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback *>(data)->log = &logCallback;
        return true;

    case RETRO_ENVIRONMENT_SET_MESSAGE: {
        const auto *msg = static_cast<const retro_message *>(data);
        if (msg && msg->msg && m_frontend)
            m_frontend->coreMessage(QString::fromUtf8(msg->msg));
        return true;
    }

    // Core options. We report version 0 so cores use the simple legacy
    // SET_VARIABLES format ("Description; default|other|...").
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *static_cast<unsigned *>(data) = 0;
        return true;

    case RETRO_ENVIRONMENT_SET_VARIABLES:
        for (auto *v = static_cast<const retro_variable *>(data); v && v->key; ++v) {
            const QByteArray spec(v->value ? v->value : "");
            const qsizetype sep = spec.indexOf("; ");
            const QByteArray choices = sep >= 0 ? spec.mid(sep + 2) : spec;
            const QByteArray key(v->key);
            CoreOption option{key, QString::fromUtf8(sep >= 0 ? spec.left(sep) : key), choices.split('|'), {}};
            if (!m_variables.contains(key)) {
                const QByteArray wanted = m_variableOverrides.value(key);
                m_variables.insert(key, option.values.contains(wanted) ? wanted : option.values.value(0));
            }
            m_options.removeIf([&key](const CoreOption &o) { return o.key == key; });
            m_options.append(std::move(option));
        }
        m_variablesDirty = true;
        return true;

    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto *v = static_cast<retro_variable *>(data);
        if (!v || !v->key)
            return false;
        const auto it = m_variables.constFind(QByteArray(v->key));
        if (it == m_variables.cend()) {
            v->value = nullptr;
            return false;
        }
        v->value = it->constData(); // stays valid until the value changes
        return true;
    }

    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool *>(data) = std::exchange(m_variablesDirty, false);
        return true;

    case RETRO_ENVIRONMENT_SET_GEOMETRY: {
        const auto *g = static_cast<const retro_game_geometry *>(data);
        m_av.geometry.base_width = g->base_width;
        m_av.geometry.base_height = g->base_height;
        m_av.geometry.aspect_ratio = g->aspect_ratio;
        if (m_frontend)
            m_frontend->avInfoChanged(m_av);
        return true;
    }

    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        m_av = *static_cast<const retro_system_av_info *>(data);
        if (m_frontend)
            m_frontend->avInfoChanged(m_av);
        return true;

    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        *static_cast<unsigned *>(data) = RETRO_LANGUAGE_ENGLISH;
        return true;

    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        if (data)
            *static_cast<bool *>(data) = true;
        return true;

    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
        if (data)
            *static_cast<int *>(data) = 1 | 2; // video + audio enabled
        return true;

    case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
        if (data)
            *static_cast<bool *>(data) = m_frontend && m_frontend->fastForwarding();
        return true;

    case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:
        *static_cast<unsigned *>(data) = 1;
        return true;

    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {
        const auto *cb = static_cast<const retro_disk_control_callback *>(data);
        m_disk = {};
        if (!cb) // cores clear the interface with NULL (e.g. cartridge games)
            return true;
        m_disk.set_eject_state = cb->set_eject_state;
        m_disk.get_eject_state = cb->get_eject_state;
        m_disk.get_image_index = cb->get_image_index;
        m_disk.set_image_index = cb->set_image_index;
        m_disk.get_num_images = cb->get_num_images;
        m_disk.replace_image_index = cb->replace_image_index;
        m_disk.add_image_index = cb->add_image_index;
        return true;
    }

    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE:
        m_disk = data ? *static_cast<const retro_disk_control_ext_callback *>(data)
                      : retro_disk_control_ext_callback{};
        return true;

    // Informational calls we accept without acting on yet.
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        auto *cb = static_cast<retro_hw_render_callback *>(data);
        if (!cb || !m_frontend || !m_frontend->hwRenderSupported(*cb)) {
            qCInfo(lcCore, "Core asked for GPU context type %d %u.%u: not offered", cb ? int(cb->context_type) : -1,
                   cb ? cb->version_major : 0, cb ? cb->version_minor : 0);
            return false;
        }
        cb->get_current_framebuffer = &hwFramebufferCallback;
        cb->get_proc_address = &hwProcAddressCallback;
        m_hw = *cb;
        m_hwEnabled = true;
        return true;
    }

    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        if (!data)
            return false;
        *static_cast<unsigned *>(data) = RETRO_HW_CONTEXT_OPENGL_CORE;
        return true;

    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
        return true;

    default:
        return false;
    }
}

void LibretroCore::makeActive()
{
    s_active = this;
}

// --- C callbacks -----------------------------------------------------------

uintptr_t RETRO_CALLCONV LibretroCore::hwFramebufferCallback()
{
    return s_active && s_active->m_frontend ? s_active->m_frontend->hwFramebuffer() : 0;
}

retro_proc_address_t RETRO_CALLCONV LibretroCore::hwProcAddressCallback(const char *symbol)
{
    return s_active && s_active->m_frontend ? s_active->m_frontend->hwProcAddress(symbol) : nullptr;
}

bool RETRO_CALLCONV LibretroCore::envCallback(unsigned cmd, void *data)
{
    return s_active ? s_active->environment(cmd, data) : false;
}

void RETRO_CALLCONV LibretroCore::videoCallback(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (s_active && s_active->m_frontend)
        s_active->m_frontend->videoFrame(data, w, h, pitch, s_active->m_pixelFormat);
}

void RETRO_CALLCONV LibretroCore::audioSampleCallback(int16_t left, int16_t right)
{
    if (s_active && s_active->m_frontend) {
        const int16_t frame[2] = {left, right};
        s_active->m_frontend->audioBatch(frame, 1);
    }
}

size_t RETRO_CALLCONV LibretroCore::audioBatchCallback(const int16_t *data, size_t frames)
{
    if (s_active && s_active->m_frontend)
        return s_active->m_frontend->audioBatch(data, frames);
    return frames;
}

void RETRO_CALLCONV LibretroCore::inputPollCallback()
{
    if (s_active && s_active->m_frontend)
        s_active->m_frontend->inputPoll();
}

int16_t RETRO_CALLCONV LibretroCore::inputStateCallback(unsigned port, unsigned device, unsigned index,
                                                        unsigned id)
{
    if (s_active && s_active->m_frontend)
        return s_active->m_frontend->inputState(port, device, index, id);
    return 0;
}

void RETRO_CALLCONV LibretroCore::logCallback(enum retro_log_level level, const char *fmt, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    QByteArray text(buffer);
    while (text.endsWith('\n') || text.endsWith('\r'))
        text.chop(1);

    switch (level) {
    case RETRO_LOG_DEBUG: qCDebug(lcCore, "%s", text.constData()); break;
    case RETRO_LOG_INFO: qCInfo(lcCore, "%s", text.constData()); break;
    case RETRO_LOG_WARN: qCWarning(lcCore, "%s", text.constData()); break;
    default: qCCritical(lcCore, "%s", text.constData()); break;
    }
}

// --- Helpers ---------------------------------------------------------------

bool LibretroCore::resolveSymbols()
{
    QStringList missing;

#define GT_RESOLVE(sym)                                                                        \
    m_api.sym = reinterpret_cast<decltype(m_api.sym)>(m_lib.resolve("retro_" #sym));           \
    if (!m_api.sym)                                                                            \
        missing << QStringLiteral("retro_" #sym);

    GT_RESOLVE(set_environment)
    GT_RESOLVE(set_video_refresh)
    GT_RESOLVE(set_audio_sample)
    GT_RESOLVE(set_audio_sample_batch)
    GT_RESOLVE(set_input_poll)
    GT_RESOLVE(set_input_state)
    GT_RESOLVE(init)
    GT_RESOLVE(deinit)
    GT_RESOLVE(api_version)
    GT_RESOLVE(get_system_info)
    GT_RESOLVE(get_system_av_info)
    GT_RESOLVE(set_controller_port_device)
    GT_RESOLVE(reset)
    GT_RESOLVE(run)
    GT_RESOLVE(serialize_size)
    GT_RESOLVE(serialize)
    GT_RESOLVE(unserialize)
    GT_RESOLVE(cheat_reset)
    GT_RESOLVE(cheat_set)
    GT_RESOLVE(load_game)
    GT_RESOLVE(load_game_special)
    GT_RESOLVE(unload_game)
    GT_RESOLVE(get_region)
    GT_RESOLVE(get_memory_data)
    GT_RESOLVE(get_memory_size)

#undef GT_RESOLVE

    if (!missing.isEmpty()) {
        m_api = {}; // don't call into a half-resolved core during teardown
        return fail(QStringLiteral("Not a valid libretro core; missing: %1").arg(missing.join(u", ")));
    }
    return true;
}

bool LibretroCore::fail(const QString &message)
{
    // Tear down cleanly (unload game, deinit, free DLL), then record the error.
    if (m_api.unload_game == nullptr || m_api.deinit == nullptr) {
        m_gameLoaded = false;
        m_initialized = false;
    }
    unload();
    m_error = message;
    return false;
}

} // namespace gt
