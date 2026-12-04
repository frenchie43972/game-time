#pragma once

#include "cheats/Cheat.h"

#include <QList>
#include <QString>

namespace gt {

// libretro / RetroArch .cht cheat files:
//   cheats = 2
//   cheat0_desc = "Infinite lives"
//   cheat0_code = "SZKGVLVG+AAKGNLAZ"
//   cheat0_enable = false
// Entries without a code (RetroArch's own memory-search cheats) are skipped.
QList<Cheat> parseCht(const QString &text);
QList<Cheat> readChtFile(const QString &path, QString *error = nullptr);

} // namespace gt
