#include "cheats/CheatLibrary.h"

#include "core/Paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

namespace gt::cheatlibrary {

QString libraryDir()
{
    return paths::dataRoot() + QStringLiteral("/cheat-library");
}

QString downloadUrl()
{
    return QStringLiteral("https://buildbot.libretro.com/assets/frontend/cheats.zip");
}

bool isInstalled()
{
    return QFileInfo::exists(libraryDir() + QStringLiteral("/.installed"));
}

QString bundledDir()
{
    // Next to the program when installed; in the source tree when run from a build folder.
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        if (dir.exists(QStringLiteral("data/cheats")))
            return dir.absoluteFilePath(QStringLiteral("data/cheats"));
        if (!dir.cdUp())
            break;
    }
    return QString();
}

QString titleKey(const QString &name)
{
    static const QRegularExpression tags(QStringLiteral("\\([^)]*\\)|\\[[^\\]]*\\]"));
    static const QRegularExpression theWord(QStringLiteral("\\bthe\\b"), QRegularExpression::CaseInsensitiveOption);
    QString title = name;
    title.remove(tags);
    title.remove(theWord);
    QString key;
    for (const QChar c : std::as_const(title))
        if (c.isLetterOrNumber())
            key += c.toLower();
    return key;
}

QStringList titleKeys(const QString &name)
{
    QStringList keys{titleKey(name)};
    static const QRegularExpression tagsAtEnd(QStringLiteral("(\\s*(\\([^)]*\\)|\\[[^\\]]*\\]))+\\s*$"));
    const auto tail = tagsAtEnd.match(name);
    const QString title = tail.hasMatch() ? name.left(tail.capturedStart()) : name;
    const QStringList parts = title.split(QStringLiteral(" _ "), Qt::SkipEmptyParts);
    if (parts.size() > 1)
        for (const QString &part : parts)
            if (const QString k = titleKey(part); !k.isEmpty() && !keys.contains(k))
                keys << k;
    return keys;
}

QString regionOf(const QString &name)
{
    static const QRegularExpression group(QStringLiteral("\\(([^)]*)\\)"));
    static const QHash<QString, QString> shortCodes = {
        {QStringLiteral("U"), QStringLiteral("USA")},    {QStringLiteral("UE"), QStringLiteral("USA")},
        {QStringLiteral("JU"), QStringLiteral("USA")},   {QStringLiteral("E"), QStringLiteral("Europe")},
        {QStringLiteral("J"), QStringLiteral("Japan")},  {QStringLiteral("W"), QStringLiteral("World")},
    };
    static const QStringList names = {QStringLiteral("USA"), QStringLiteral("World"), QStringLiteral("Europe"),
                                      QStringLiteral("Japan")};
    auto it = group.globalMatch(name);
    while (it.hasNext()) {
        const QString tag = it.next().captured(1).trimmed();
        if (const auto s = shortCodes.constFind(tag); s != shortCodes.cend())
            return *s;
        for (const QString &part : tag.split(u',', Qt::SkipEmptyParts))
            for (const QString &region : names)
                if (part.trimmed() == region)
                    return region;
    }
    return {};
}

QString findChtFile(const QString &dir, const QString &systemFolder, const QString &databaseName,
                    const QString &fileName)
{
    if (systemFolder.isEmpty())
        return {};
    const QDir folder(dir + u'/' + systemFolder);
    if (!databaseName.isEmpty()) {
        const QString exact = folder.filePath(databaseName + QStringLiteral(".cht"));
        if (QFileInfo::exists(exact))
            return exact;
    }

    // Try the database name, then the file name (GoodTools-style names often
    // differ from the database's but match an older cheat file's name).
    QStringList keys;
    for (const QString &name : {databaseName, fileName}) {
        const QString k = titleKey(name);
        if (!k.isEmpty() && !keys.contains(k))
            keys << k;
    }
    if (keys.isEmpty())
        return {};
    const QString wanted = databaseName.isEmpty() ? fileName : databaseName;
    QString region = regionOf(wanted);
    if (region.isEmpty())
        region = regionOf(fileName);

    // Best match: same title; then same region, a clean release over betas
    // and hacks, and the shortest (least decorated) name.
    QString best;
    int bestScore = -1;
    for (const QFileInfo &fi : folder.entryInfoList({QStringLiteral("*.cht")}, QDir::Files)) {
        const QString base = fi.completeBaseName();
        // "Bare Knuckle - Ikari no Tekken _ Streets of Rage (World)": " _ "
        // separates alternate titles (a "/" in the original name).
        int keyRank = -1;
        for (const QString &k : titleKeys(base)) {
            const qsizetype i = keys.indexOf(k);
            if (i >= 0 && (keyRank < 0 || i < keyRank))
                keyRank = int(i);
        }
        if (keyRank < 0)
            continue;
        const QString lower = base.toLower();
        int score = 100 - keyRank * 10;
        const QString r = regionOf(base);
        if (!region.isEmpty() && r == region)
            score += 50;
        else if (r == u"USA" || r == u"World")
            score += 20;
        if (lower.contains(u"beta") || lower.contains(u"proto") || lower.contains(u"hack") || lower.contains(u"demo"))
            score -= 40;
        score -= int(base.size() / 8);
        if (score > bestScore) {
            bestScore = score;
            best = fi.absoluteFilePath();
        }
    }
    return best;
}

} // namespace gt::cheatlibrary
