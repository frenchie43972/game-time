#pragma once

#include <QString>

// Where Game Time keeps user data. Default: %APPDATA%\GameTime
namespace gt::paths {

QString dataRoot();
void setDataRoot(const QString &dir); // for --data-dir and tests

QString biosDir();    // BIOS files from your own hardware
QString savesDir();   // battery saves (SRAM)
QString statesDir();  // save states + thumbnails
QString coresDir();   // optional extra location for core DLLs
QString databaseDir();   // No-Intro DAT files
QString thumbnailsDir(); // cached box art
QString libraryFile();   // gametime.db (SQLite)
QString settingsFile();  // settings.ini

// Creates the directory if needed and returns it.
QString ensureDir(const QString &dir);

} // namespace gt::paths
