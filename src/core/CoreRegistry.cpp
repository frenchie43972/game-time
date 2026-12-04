#include "core/CoreRegistry.h"

#include <QFileInfo>

#include "core/Paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QLoggingCategory>
#include <QSet>

Q_DECLARE_LOGGING_CATEGORY(lcCore)

namespace gt {

void CoreRegistry::scan(const QStringList &dirs)
{
    m_cores.clear();
    QSet<QString> seenNames;

    for (const QString &dir : dirs) {
        const QFileInfoList files =
            QDir(dir).entryInfoList({QStringLiteral("*_libretro.dll")}, QDir::Files, QDir::Name);
        for (const QFileInfo &file : files) {
            const QString key = file.fileName().toLower();
            if (seenNames.contains(key))
                continue;

            LibretroCore probe;
            if (!probe.load(file.absoluteFilePath())) {
                qCWarning(lcCore, "Skipping %s: %s", qPrintable(file.fileName()),
                          qPrintable(probe.errorString()));
                continue;
            }
            seenNames.insert(key);
            m_cores.append({file.absoluteFilePath(), probe.info()});
            qCInfo(lcCore, "Found core %s %s (%s)", qPrintable(probe.info().name),
                   qPrintable(probe.info().version), qPrintable(probe.info().extensions.join(u", ")));
        }
    }
}

const CoreEntry *CoreRegistry::findForExtension(const QString &extension) const
{
    const QString ext = extension.toLower();
    for (const CoreEntry &entry : m_cores)
        if (entry.info.extensions.contains(ext))
            return &entry;
    return nullptr;
}

const CoreEntry *CoreRegistry::findByName(const QString &name) const
{
    const QString wanted = name + QStringLiteral("_libretro");
    for (const CoreEntry &entry : m_cores)
        if (QFileInfo(entry.path).completeBaseName().compare(wanted, Qt::CaseInsensitive) == 0)
            return &entry;
    return nullptr;
}

QStringList CoreRegistry::allExtensions() const
{
    QSet<QString> set;
    for (const CoreEntry &entry : m_cores)
        for (const QString &ext : entry.info.extensions)
            set.insert(ext);
    QStringList list(set.begin(), set.end());
    list.sort();
    return list;
}

QStringList CoreRegistry::defaultSearchDirs()
{
    QStringList dirs;
    const QString appDir = QCoreApplication::applicationDirPath();
    dirs << appDir + QStringLiteral("/cores") << paths::coresDir();

    QDir dir(appDir);
    for (int i = 0; i < 4 && dir.cdUp(); ++i)
        if (dir.exists(QStringLiteral("cores")))
            dirs << dir.absoluteFilePath(QStringLiteral("cores"));

    dirs.removeDuplicates();
    return dirs;
}

} // namespace gt
