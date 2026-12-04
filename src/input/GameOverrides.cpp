#include "input/GameOverrides.h"

#include "core/Paths.h"

#include <QFile>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>

namespace gt {

QString GameOverrides::fileFor(const QString &romPath)
{
    return QStringLiteral("%1/overrides/%2.ini").arg(paths::dataRoot(), QFileInfo(romPath).completeBaseName());
}

GameOverrides GameOverrides::load(const QString &file)
{
    GameOverrides o;
    if (!QFile::exists(file))
        return o;
    QSettings s(file, QSettings::IniFormat);
    const auto intValue = [&s](const char *key, int lo, int hi) -> std::optional<int> {
        const QVariant v = s.value(QLatin1StringView(key));
        if (!v.isValid())
            return std::nullopt;
        bool ok = false;
        const int n = v.toInt(&ok);
        return ok ? std::optional<int>(std::clamp(n, lo, hi)) : std::nullopt;
    };
    o.scaleMode = intValue("video/scaleMode", 0, 2);
    o.filter = intValue("video/filter", 0, 2);
    if (const QVariant v = s.value(QStringLiteral("rewind/enabled")); v.isValid())
        o.rewind = v.toBool();
    o.rewindSeconds = intValue("rewind/seconds", kMinRewindSeconds, kMaxRewindSeconds);
    s.beginGroup(QStringLiteral("core"));
    for (const QString &key : s.childKeys())
        o.coreOptions.insert(key.toUtf8(), s.value(key).toString().toUtf8());
    s.endGroup();
    return o;
}

bool GameOverrides::save(const QString &file) const
{
    if (isEmpty()) {
        return !QFile::exists(file) || QFile::remove(file);
    }
    paths::ensureDir(QFileInfo(file).absolutePath());
    QSettings s(file, QSettings::IniFormat);
    s.clear();
    if (scaleMode)
        s.setValue(QStringLiteral("video/scaleMode"), *scaleMode);
    if (filter)
        s.setValue(QStringLiteral("video/filter"), *filter);
    if (rewind)
        s.setValue(QStringLiteral("rewind/enabled"), *rewind);
    if (rewindSeconds)
        s.setValue(QStringLiteral("rewind/seconds"), *rewindSeconds);
    s.beginGroup(QStringLiteral("core"));
    for (auto it = coreOptions.cbegin(); it != coreOptions.cend(); ++it)
        s.setValue(QString::fromUtf8(it.key()), QString::fromUtf8(it.value()));
    s.endGroup();
    s.sync();
    return s.status() == QSettings::NoError;
}

GlobalGameSettings resolveGameSettings(const GlobalGameSettings &global, const GameOverrides &game)
{
    GlobalGameSettings r = global;
    if (game.scaleMode)
        r.scaleMode = *game.scaleMode;
    if (game.filter)
        r.filter = *game.filter;
    if (game.rewind)
        r.rewind = *game.rewind;
    if (game.rewindSeconds)
        r.rewindSeconds = *game.rewindSeconds;
    r.rewindSeconds = std::clamp(r.rewindSeconds, kMinRewindSeconds, kMaxRewindSeconds);
    return r;
}

} // namespace gt
