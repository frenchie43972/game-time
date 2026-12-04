#include "cheats/ChtFile.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>

namespace gt {

namespace {

QString unquote(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 && value.startsWith(u'"') && value.endsWith(u'"'))
        value = value.mid(1, value.size() - 2);
    return value;
}

} // namespace

QList<Cheat> parseCht(const QString &text)
{
    static const QRegularExpression entry(QStringLiteral("^cheat(\\d+)_(\\w+)$"));
    QHash<QString, QString> values;
    int declared = -1;

    for (const QString &rawLine : text.split(u'\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        const qsizetype eq = line.indexOf(u'=');
        if (eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed().toLower();
        const QString value = unquote(line.mid(eq + 1));
        if (key == u"cheats")
            declared = value.toInt();
        else
            values.insert(key, value);
    }

    // Some files have a wrong count; take whichever reaches further.
    int count = std::max(declared, 0);
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const QRegularExpressionMatch m = entry.match(it.key());
        if (m.hasMatch())
            count = std::max(count, m.captured(1).toInt() + 1);
    }
    count = std::min(count, 100000);

    QList<Cheat> cheats;
    for (int i = 0; i < count; ++i) {
        const QString prefix = QStringLiteral("cheat%1_").arg(i);
        const QString code = normalizeCode(values.value(prefix + QStringLiteral("code")));
        if (code.isEmpty())
            continue;
        Cheat cheat;
        cheat.code = code;
        cheat.description = values.value(prefix + QStringLiteral("desc")).trimmed();
        if (cheat.description.isEmpty())
            cheat.description = QStringLiteral("Cheat %1").arg(i + 1);
        cheat.enabled = values.value(prefix + QStringLiteral("enable")).trimmed().compare(u"true", Qt::CaseInsensitive) == 0;
        cheats << cheat;
    }
    return cheats;
}

QList<Cheat> readChtFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = file.errorString();
        return {};
    }
    if (file.size() > 16 * 1024 * 1024) {
        if (error)
            *error = QStringLiteral("File is too large");
        return {};
    }
    return parseCht(QString::fromUtf8(file.readAll()));
}

} // namespace gt
