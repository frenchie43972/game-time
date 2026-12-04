#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace gt {

// A console Game Time knows about.
struct SystemInfo {
    QString id;           // "nes"
    QString name;         // "Nintendo Entertainment System"
    QString shortName;    // "NES"
    QString maker;
    int year = 0;
    QString color;        // accent color in the UI
    QStringList extensions;
    // No-Intro database name used by libretro-database and libretro-thumbnails.
    // Empty when games are identified by file name only (e.g. disc systems for now).
    QString databaseName;
};

const QList<SystemInfo> &systems();
const SystemInfo *systemById(const QString &id);
const SystemInfo *systemForExtension(const QString &extension);
QStringList allGameExtensions();

} // namespace gt
