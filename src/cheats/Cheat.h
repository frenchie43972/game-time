#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace gt {

// One cheat as the user sees it. `code` may hold several codes joined with '+'
// (or one per line). Most codes go to the core, which decodes Game Genie,
// GameShark, Action Replay and its own raw formats. Codes written as
// "RAM:<hex address>=<hex value>" are applied by Game Time itself: the value
// is written to system RAM before every frame. Two hex digits write a byte,
// four write a 16-bit little-endian word ("RAM:00A5=03", "RAM:1F80=03E7").
struct Cheat {
    QString description;
    QString code;
    bool enabled = true;

    bool operator==(const Cheat &) const = default;
};

struct RamWrite {
    quint32 address = 0;
    quint16 value = 0;
    int bytes = 1; // 1 or 2

    bool operator==(const RamWrite &) const = default;
};

// What to do for a list of cheats: codes to hand to the core and RAM writes.
struct CheatPlan {
    QList<QByteArray> coreCodes;
    QList<RamWrite> ramWrites;
};

// Splits a cheat's code on '+' and line breaks; trims and drops empty parts.
QStringList codeParts(const QString &code);
// Normalizes user input: parts joined with '+'.
QString normalizeCode(const QString &code);
std::optional<RamWrite> parseRamWrite(const QString &part);
QString formatRamWrite(const RamWrite &write);
// Enabled cheats only.
CheatPlan planCheats(const QList<Cheat> &cheats);

// Empty if the code can work on this system; otherwise a sentence saying why not
// and what to use instead. Catches GameShark-style lines ("8111A7C4 03E7"),
// which only the N64 and PlayStation cores read, typed in for another system.
QString codeFormatProblem(const QString &code, const QString &systemId, const QString &systemName);
// Writes that fall outside the RAM are skipped.
void applyRamWrites(const QList<RamWrite> &writes, uint8_t *ram, size_t size);

} // namespace gt
