#include "cheats/Cheat.h"

#include <QRegularExpression>

namespace gt {

QStringList codeParts(const QString &code)
{
    static const QRegularExpression separators(QStringLiteral("[+\\r\\n]"));
    QStringList parts;
    for (const QString &part : code.split(separators, Qt::SkipEmptyParts)) {
        const QString trimmed = part.trimmed();
        if (trimmed.isEmpty())
            continue;
        // libretro's PS1 (and some other) cheat files join the address and the value
        // with '+' too ("80144F50+FFFF"): put those pairs back together as one line.
        static const QRegularExpression value(QStringLiteral("^[0-9A-Fa-f]{4}$"));
        static const QRegularExpression address(QStringLiteral("^[0-9A-Fa-f]{8}$"));
        if (!parts.isEmpty() && value.match(trimmed).hasMatch() && address.match(parts.last()).hasMatch()) {
            parts.last() += u' ' + trimmed;
            continue;
        }
        parts << trimmed;
    }
    return parts;
}

QString normalizeCode(const QString &code)
{
    return codeParts(code).join(u'+');
}

std::optional<RamWrite> parseRamWrite(const QString &part)
{
    static const QRegularExpression pattern(
        QStringLiteral("^RAM\\s*:\\s*(?:0x)?([0-9A-F]{1,8})\\s*=\\s*(?:0x)?([0-9A-F]{2}|[0-9A-F]{4})$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = pattern.match(part.trimmed());
    if (!m.hasMatch())
        return std::nullopt;
    RamWrite write;
    write.address = m.captured(1).toUInt(nullptr, 16);
    write.value = quint16(m.captured(2).toUInt(nullptr, 16));
    write.bytes = m.captured(2).size() / 2;
    return write;
}

QString formatRamWrite(const RamWrite &write)
{
    return QStringLiteral("RAM:%1=%2")
        .arg(write.address, 4, 16, QLatin1Char('0'))
        .arg(write.value, write.bytes * 2, 16, QLatin1Char('0'))
        .toUpper();
}

CheatPlan planCheats(const QList<Cheat> &cheats)
{
    CheatPlan plan;
    for (const Cheat &cheat : cheats) {
        if (!cheat.enabled)
            continue;
        // GameShark-style lines ("8001040C 03E7": PS1, N64) can depend on each other:
        // a slide (50...) or condition (D0...) line acts on the line after it, so
        // such a cheat goes to the core whole, lines joined with '+' as libretro
        // expects. Other codes (Game Genie and the like) go one per index.
        static const QRegularExpression gameShark(QStringLiteral("^[0-9A-Fa-f]{8} [0-9A-Fa-f]{4}$"));
        QStringList coreParts;
        bool whole = false;
        for (const QString &part : codeParts(cheat.code)) {
            if (const auto write = parseRamWrite(part)) {
                plan.ramWrites << *write;
                continue;
            }
            coreParts << part;
            whole = whole || gameShark.match(part).hasMatch();
        }
        if (whole)
            plan.coreCodes << coreParts.join(u'+').toUtf8();
        else
            for (const QString &part : std::as_const(coreParts))
                plan.coreCodes << part.toUtf8();
    }
    return plan;
}

QString codeFormatProblem(const QString &code, const QString &systemId, const QString &systemName)
{
    if (systemId == u"n64" || systemId == u"psx")
        return {};
    static const QRegularExpression gameShark(QStringLiteral("^[0-9A-Fa-f]{8} [0-9A-Fa-f]{4}$"));
    bool found = false;
    for (const QString &part : codeParts(code))
        found = found || gameShark.match(part).hasMatch();
    if (!found)
        return {};
    QString use;
    if (systemId == u"nes")
        use = QStringLiteral("Game Genie codes (6 or 8 letters, like SZVXASVK) or RAM codes (like RAM:066D=FF)");
    else if (systemId == u"snes")
        use = QStringLiteral("Game Genie codes (like DD62-6DAD), Pro Action Replay codes (like 7E0DBF09) or RAM codes");
    else if (systemId == u"genesis" || systemId == u"segacd" || systemId == u"mastersystem" || systemId == u"gamegear")
        use = QStringLiteral("Game Genie codes (like ATBT-AA4G), Action Replay codes (like FFFE10:0009) or RAM codes");
    else
        use = QStringLiteral("RAM codes (like RAM:066D=FF), which memory search can make for you");
    return QStringLiteral("That looks like a GameShark code for N64 or PlayStation games, so it won't work here. "
                          "%1 games use %2.").arg(systemName, use);
}

void applyRamWrites(const QList<RamWrite> &writes, uint8_t *ram, size_t size)
{
    if (!ram)
        return;
    for (const RamWrite &w : writes) {
        if (size_t(w.address) + size_t(w.bytes) > size)
            continue;
        ram[w.address] = uint8_t(w.value & 0xff);
        if (w.bytes == 2)
            ram[w.address + 1] = uint8_t(w.value >> 8);
    }
}

} // namespace gt
