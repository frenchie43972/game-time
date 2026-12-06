// cheatcoverage: how many games in a library get cheats from the cheat library?
//
//   cheatcoverage <gametime.db> <cheat-library dir> [unmatched.txt]
//
// Uses the same matching as the app (gt::cheatlibrary::findChtFile) and prints,
// per system, how many games have a .cht file. Games without one are listed in
// unmatched.txt if given.
#include "cheats/CheatLibrary.h"
#include "library/Systems.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextStream>

#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const QString bundled = gt::cheatlibrary::bundledDir();
    if (args.size() < 3) {
        std::fprintf(stderr, "usage: cheatcoverage <gametime.db> <cheat-library dir> [unmatched.txt]\n");
        return 2;
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    db.setDatabaseName(args[1]);
    if (!db.open()) {
        std::fprintf(stderr, "can't open %s\n", qPrintable(args[1]));
        return 1;
    }
    QFile unmatchedFile(args.size() > 3 ? args[3] : QString());
    QTextStream unmatched;
    if (args.size() > 3 && unmatchedFile.open(QIODevice::WriteOnly | QIODevice::Text))
        unmatched.setDevice(&unmatchedFile);

    struct Count { int games = 0, named = 0, withCheats = 0; };
    QMap<QString, Count> counts;
    QSqlQuery q(QStringLiteral("SELECT system, path, COALESCE(db_name, '') FROM games ORDER BY system, title"), db);
    while (q.next()) {
        const QString systemId = q.value(0).toString();
        const QString path = q.value(1).toString();
        const QString dbName = q.value(2).toString();
        QString folder;
        if (systemId == u"neogeo")
            folder = QStringLiteral("FBNeo - Arcade Games");
        else if (const gt::SystemInfo *s = gt::systemById(systemId))
            folder = s->databaseName;
        Count &c = counts[systemId];
        ++c.games;
        if (!dbName.isEmpty())
            ++c.named;
        QString cht = gt::cheatlibrary::findChtFile(args[2], folder, dbName, QFileInfo(path).completeBaseName());
        if (cht.isEmpty() && !bundled.isEmpty()) // cheat files shipped with Game Time
            cht = gt::cheatlibrary::findChtFile(bundled, folder, dbName, QFileInfo(path).completeBaseName());
        if (!cht.isEmpty())
            ++c.withCheats;
        else if (unmatched.device())
            unmatched << systemId << '\t' << (dbName.isEmpty() ? QStringLiteral("-") : dbName) << '\t' << path << '\n';
    }
    std::printf("%-10s %6s %6s %6s\n", "system", "games", "named", "cheats");
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        std::printf("%-10s %6d %6d %6d\n", qPrintable(it.key()), it->games, it->named, it->withCheats);
    return 0;
}
