#pragma once

#include "core/LibretroCore.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace gt {

struct CoreEntry {
    QString path;
    CoreInfo info;
};

// Finds installed core DLLs (*_libretro.dll) and what file types each can play.
class CoreRegistry {
public:
    // Probes every core in the given folders (first match wins per file name).
    void scan(const QStringList &dirs);

    const QList<CoreEntry> &cores() const { return m_cores; }
    // First core that lists this extension ("nes"), or nullptr.
    const CoreEntry *findForExtension(const QString &extension) const;
    // Core by DLL base name without the "_libretro" suffix ("snes9x"), or nullptr.
    const CoreEntry *findByName(const QString &name) const;
    // Every extension any core supports, sorted.
    QStringList allExtensions() const;

    // <exe>/cores, %APPDATA%/GameTime/cores, and (for development) a cores/
    // folder in any parent of the exe directory.
    static QStringList defaultSearchDirs();

private:
    QList<CoreEntry> m_cores;
};

} // namespace gt
