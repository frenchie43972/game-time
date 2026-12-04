#include "core/LibretroCore.h"

#include <QFileInfo>

namespace gt {

LibretroCore::~LibretroCore()
{
    unload();
}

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
    if (m_lib.isLoaded())
        m_lib.unload();
    m_api = {};
    m_info = {};
    m_error.clear();
}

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

    if (!missing.isEmpty())
        return fail(QStringLiteral("Not a valid libretro core; missing: %1").arg(missing.join(u", ")));
    return true;
}

bool LibretroCore::fail(const QString &message)
{
    if (m_lib.isLoaded())
        m_lib.unload();
    m_api = {};
    m_info = {};
    m_error = message;
    return false;
}

} // namespace gt
