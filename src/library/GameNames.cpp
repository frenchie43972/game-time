#include "library/GameNames.h"

#include <QRegularExpression>
#include <QStringList>

namespace gt::names {

namespace {

// Moves a trailing article to the front: "Legend of Zelda, The" -> "The Legend of Zelda".
QString moveArticle(const QString &title)
{
    static const QRegularExpression re(QStringLiteral("^(.*), (The|A|An)$"));
    const auto m = re.match(title);
    return m.hasMatch() ? m.captured(2) + u' ' + m.captured(1) : title;
}

} // namespace

QString displayTitle(const QString &name)
{
    QString base = name;
    const qsizetype cut = [&] {
        const qsizetype paren = base.indexOf(QStringLiteral(" ("));
        const qsizetype bracket = base.indexOf(QStringLiteral(" ["));
        if (paren < 0) return bracket;
        if (bracket < 0) return paren;
        return qMin(paren, bracket);
    }();
    if (cut > 0)
        base.truncate(cut);
    base = base.trimmed();

    // "Addams Family, The - Pugsley's Scavenger Hunt": fix the article before the subtitle.
    const qsizetype dash = base.indexOf(QStringLiteral(" - "));
    if (dash > 0)
        return moveArticle(base.left(dash)) + base.mid(dash);
    return moveArticle(base);
}

QString region(const QString &name)
{
    static const QStringList known = {
        "USA", "Europe", "Japan", "World", "Asia", "Korea", "Brazil", "Australia", "Canada",
        "China", "France", "Germany", "Spain", "Italy", "Netherlands", "Sweden", "Taiwan", "Hong Kong"};
    static const QRegularExpression groups(QStringLiteral("\\(([^)]*)\\)"));

    auto it = groups.globalMatch(name);
    while (it.hasNext()) {
        const QString group = it.next().captured(1);

        // No-Intro: "(USA)", "(USA, Europe)"
        const QStringList parts = group.split(QStringLiteral(", "));
        bool allKnown = !parts.isEmpty();
        for (const QString &p : parts)
            allKnown = allKnown && known.contains(p);
        if (allKnown)
            return group;

        // GoodTools: "(U)", "(E)", "(JU)", "(UE)"
        static const QRegularExpression good(QStringLiteral("^[UEJWAKBFGS]{1,3}$"));
        if (good.match(group).hasMatch()) {
            static const QHash<QChar, QString> codes = {
                {u'U', "USA"}, {u'E', "Europe"}, {u'J', "Japan"}, {u'W', "World"}, {u'A', "Australia"},
                {u'K', "Korea"}, {u'B', "Brazil"}, {u'F', "France"}, {u'G', "Germany"}, {u'S', "Spain"}};
            QStringList out;
            for (const QChar c : group)
                out << codes.value(c);
            return out.join(QStringLiteral(", "));
        }
    }
    return {};
}

QString thumbnailFileName(const QString &databaseName)
{
    QString out = databaseName;
    for (QChar &c : out)
        if (QStringLiteral("&*/:`<>?\\|").contains(c))
            c = u'_';
    return out;
}

QString withoutExtraTags(const QString &databaseName)
{
    const qsizetype first = databaseName.indexOf(QStringLiteral(" ("));
    if (first < 0)
        return databaseName;
    const qsizetype close = databaseName.indexOf(u')', first);
    return close < 0 ? databaseName : databaseName.left(close + 1);
}

} // namespace gt::names
