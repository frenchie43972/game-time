#include "cheats/Cheat.h"

#include <QRegularExpression>

namespace gt {

QStringList codeParts(const QString &code)
{
    static const QRegularExpression separators(QStringLiteral("[+\\r\\n]"));
    QStringList parts;
    for (const QString &part : code.split(separators, Qt::SkipEmptyParts)) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty())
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
        for (const QString &part : codeParts(cheat.code)) {
            if (const auto write = parseRamWrite(part))
                plan.ramWrites << *write;
            else
                plan.coreCodes << part.toUtf8();
        }
    }
    return plan;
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
