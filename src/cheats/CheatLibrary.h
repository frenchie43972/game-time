#pragma once

#include <QStringList>

namespace gt::cheatlibrary {

// libretro's cheat collection (buildbot assets/frontend/cheats.zip), unpacked
// into one folder per system named like the game databases:
//   <dir>/Nintendo - Nintendo 64/Super Mario 64 (USA).cht
QString libraryDir();
QString downloadUrl();
bool isInstalled();
// Cheat files that ship with Game Time for games libretro's collection lacks,
// laid out the same way (data/cheats/<system>/<game>.cht). Empty if not found.
QString bundledDir();

// The .cht file for a game: the exact database name first, then the closest
// title (ignoring punctuation, "The", and tags like [!]), preferring the same
// region. Empty if nothing matches.
QString findChtFile(const QString &libraryDir, const QString &systemFolder, const QString &databaseName,
                    const QString &fileName);

// Title key used for loose matching: "Legend of Zelda, The - Ocarina of Time (USA) (Rev 2)"
// -> "legendofzeldaocarinaoftime".
QString titleKey(const QString &name);
// titleKey() of the whole name plus each alternate title in it
// ("Bare Knuckle _ Streets of Rage (World)" -> whole, "bareknuckle", "streetsofrage").
QStringList titleKeys(const QString &name);
// "USA", "Europe", "Japan"... from tags like (USA), (U), (E), (J); empty if none.
QString regionOf(const QString &name);

} // namespace gt::cheatlibrary
