#include "core/Paths.h"

#include <QDir>
#include <QStandardPaths>

namespace gt::paths {

namespace {
QString &overrideRoot()
{
    static QString root;
    return root;
}
} // namespace

QString dataRoot()
{
    if (!overrideRoot().isEmpty())
        return overrideRoot();
#ifdef Q_OS_WIN
    const QString appData = qEnvironmentVariable("APPDATA");
    if (!appData.isEmpty())
        return QDir::cleanPath(appData + QStringLiteral("/GameTime"));
#endif
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

void setDataRoot(const QString &dir)
{
    overrideRoot() = dir.isEmpty() ? QString() : QDir::cleanPath(QDir(dir).absolutePath());
}

QString biosDir() { return dataRoot() + QStringLiteral("/bios"); }
QString savesDir() { return dataRoot() + QStringLiteral("/saves"); }
QString statesDir() { return dataRoot() + QStringLiteral("/states"); }
QString coresDir() { return dataRoot() + QStringLiteral("/cores"); }
QString databaseDir() { return dataRoot() + QStringLiteral("/database"); }
QString thumbnailsDir() { return dataRoot() + QStringLiteral("/thumbnails"); }
QString libraryFile() { return dataRoot() + QStringLiteral("/gametime.db"); }
QString settingsFile() { return dataRoot() + QStringLiteral("/settings.ini"); }

QString ensureDir(const QString &dir)
{
    QDir().mkpath(dir);
    return dir;
}

} // namespace gt::paths
