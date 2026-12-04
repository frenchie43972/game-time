#include "cheats/CheatStore.h"

#include "core/Paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace gt::cheatstore {

QString cheatsDir()
{
    return paths::dataRoot() + QStringLiteral("/cheats");
}

QString pathFor(const QString &coreName, const QString &gameName)
{
    return QStringLiteral("%1/%2/%3.json").arg(cheatsDir(), coreName, gameName);
}

QList<Cheat> load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonArray array = QJsonDocument::fromJson(file.readAll()).object().value(u"cheats").toArray();
    QList<Cheat> cheats;
    for (const QJsonValue &value : array) {
        const QJsonObject o = value.toObject();
        Cheat cheat;
        cheat.description = o.value(u"description").toString();
        cheat.code = o.value(u"code").toString();
        cheat.enabled = o.value(u"enabled").toBool(false);
        if (!cheat.code.isEmpty())
            cheats << cheat;
    }
    return cheats;
}

bool save(const QString &path, const QList<Cheat> &cheats)
{
    if (cheats.isEmpty())
        return !QFile::exists(path) || QFile::remove(path);

    QJsonArray array;
    for (const Cheat &cheat : cheats)
        array.append(QJsonObject{{"description", cheat.description}, {"code", cheat.code}, {"enabled", cheat.enabled}});
    const QByteArray json = QJsonDocument(QJsonObject{{"cheats", array}}).toJson();

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit();
}

} // namespace gt::cheatstore
