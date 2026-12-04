#pragma once

#include <QString>

// Turning file and database names into something nice to show.
namespace gt::names {

// "Legend of Zelda, The (USA) (Rev 1)" -> "The Legend of Zelda"
// "Contra (U) [!]"                     -> "Contra"
QString displayTitle(const QString &name);

// "Legend of Zelda, The (USA)" -> "USA";  "Contra (U) [!]" -> "USA";  "(JU)" -> "Japan, USA"
QString region(const QString &name);

// libretro-thumbnails replaces &*/:`<>?\| with '_' in file names.
QString thumbnailFileName(const QString &databaseName);

// "Legend of Zelda, The (USA) (Rev 1)" -> "Legend of Zelda, The (USA)" (title + first tag group)
QString withoutExtraTags(const QString &databaseName);

} // namespace gt::names
