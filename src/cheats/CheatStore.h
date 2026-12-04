#pragma once

#include "cheats/Cheat.h"

#include <QList>
#include <QString>

namespace gt {

// Each game's cheats live in <data>/cheats/<core>/<game>.json, keyed the same
// way as battery saves.
namespace cheatstore {

QString cheatsDir();
QString pathFor(const QString &coreName, const QString &gameName);

QList<Cheat> load(const QString &path);
// Removes the file when the list is empty.
bool save(const QString &path, const QList<Cheat> &cheats);

} // namespace cheatstore
} // namespace gt
