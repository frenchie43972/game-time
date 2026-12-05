#include "DiscSet.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>

namespace gt {

namespace {
const QRegularExpression &discPattern()
{
    static const QRegularExpression re(QStringLiteral("\\s*\\((?:Disc|CD)\\s*(\\d+)(?:\\s+of\\s+\\d+)?\\)"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

QString nameOf(const GameRecord &g)
{
    return g.databaseName.isEmpty() ? QFileInfo(g.path).completeBaseName() : g.databaseName;
}
} // namespace

int discNumber(const QString &name)
{
    const auto m = discPattern().match(name);
    return m.hasMatch() ? m.captured(1).toInt() : 0;
}

QString withoutDiscNumber(const QString &name)
{
    QString s = name;
    s.remove(discPattern());
    return s.simplified();
}

QList<DiscSet> groupDiscSets(const QList<GameRecord> &games)
{
    QList<DiscSet> out;
    out.reserve(games.size());
    QHash<QString, qsizetype> setIndex; // system + name without disc -> index in out
    for (const GameRecord &g : games) {
        const QString name = nameOf(g);
        if (discNumber(name) <= 0) {
            out.append({g, {g}});
            continue;
        }
        const QString key = g.system + u'|' + withoutDiscNumber(name).toLower();
        const auto it = setIndex.constFind(key);
        if (it == setIndex.cend()) {
            setIndex.insert(key, out.size());
            out.append({g, {g}});
        } else {
            out[*it].discs.append(g);
        }
    }
    for (DiscSet &set : out) {
        if (set.discs.size() < 2)
            continue;
        std::stable_sort(set.discs.begin(), set.discs.end(), [](const GameRecord &a, const GameRecord &b) {
            return discNumber(nameOf(a)) < discNumber(nameOf(b));
        });
        // Two copies of the same disc number: keep one of each.
        set.discs.erase(std::unique(set.discs.begin(), set.discs.end(),
                                    [](const GameRecord &a, const GameRecord &b) {
                                        return discNumber(nameOf(a)) == discNumber(nameOf(b));
                                    }),
                        set.discs.end());
        // The entry shown keeps the first disc's id, stats and cover, with a set title.
        const GameRecord shown = set.discs.constFirst();
        set.first = shown;
        set.first.title = withoutDiscNumber(shown.title);
        // Play statistics and favorites belong to the set as a whole.
        for (const GameRecord &d : std::as_const(set.discs)) {
            if (&d == &set.discs.constFirst())
                continue;
            set.first.favorite = set.first.favorite || d.favorite;
            set.first.lastPlayed = std::max(set.first.lastPlayed, d.lastPlayed);
            set.first.playSeconds += d.playSeconds;
            set.first.playCount += d.playCount;
        }
    }
    return out;
}

QString writeDiscPlaylist(const QString &dir, const QString &setName, const QStringList &discFiles)
{
    QString fileName = setName;
    static const QRegularExpression badChars(QStringLiteral("[<>:\"/\\\\|?*]"));
    fileName.replace(badChars, QStringLiteral("_"));
    fileName = fileName.trimmed();
    if (fileName.isEmpty())
        fileName = QStringLiteral("Game");
    if (!QDir().mkpath(dir))
        return {};
    const QString path = QDir(dir).filePath(fileName + QStringLiteral(".m3u"));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return {};
    for (const QString &disc : discFiles)
        file.write(QDir::toNativeSeparators(QFileInfo(disc).absoluteFilePath()).toUtf8() + '\n');
    return file.commit() ? path : QString();
}

} // namespace gt
