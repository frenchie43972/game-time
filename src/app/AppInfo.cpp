#include "AppInfo.h"

#include <QCoreApplication>

#include <SDL3/SDL.h>

AppInfo::AppInfo(QObject *parent)
    : QObject(parent)
{
}

QString AppInfo::version() const
{
    return QCoreApplication::applicationVersion();
}

QString AppInfo::qtVersion() const
{
    return QString::fromLatin1(qVersion());
}

QString AppInfo::sdlVersion() const
{
    const int v = SDL_GetVersion();
    return QStringLiteral("%1.%2.%3")
        .arg(SDL_VERSIONNUM_MAJOR(v))
        .arg(SDL_VERSIONNUM_MINOR(v))
        .arg(SDL_VERSIONNUM_MICRO(v));
}
