#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "library/LibraryDb.h"

namespace gt {

// Multi-disc games stored as one file per disc ("Final Fantasy VII (USA) (Disc 2)").
// The library shows each set once, and playing it starts all the discs together
// from a generated .m3u playlist, so the core's disc swapping (F8) works.

// The disc number in a name, from "(Disc 2)" or "(CD 2)"; 0 when there is none.
int discNumber(const QString &name);
// The name without its disc number: "Final Fantasy VII (USA) (Disc 2)" -> "Final Fantasy VII (USA)".
QString withoutDiscNumber(const QString &name);

struct DiscSet {
    GameRecord first;       // the lowest-numbered disc: the entry shown in the library
    QList<GameRecord> discs; // every disc, in disc order (just `first` for ordinary games)
};

// Groups the discs of each multi-disc game (same system and name apart from the
// disc number). Everything else passes through as a set of one, in its original order.
QList<DiscSet> groupDiscSets(const QList<GameRecord> &games);

// Writes "<dir>/<setName>.m3u" listing the disc files (absolute paths) and
// returns its path, or an empty string if it couldn't be written.
QString writeDiscPlaylist(const QString &dir, const QString &setName, const QStringList &discFiles);

} // namespace gt
