#pragma once

#include <QString>
#include <QStringList>

namespace gt {

// What a disc image turned out to be.
struct DiscInfo {
    QString system;      // "psx", "segacd", "tgcd", or empty if unknown
    QString serial;      // e.g. "SLUS-00594" or "T-93175"; empty if not found
};

// Looks inside a disc image (cue/bin, iso, pbp, m3u) to find which console it
// is for and its serial number. CHD images are compressed and can't be read
// here; they are reported as unknown.
DiscInfo probeDisc(const QString &path);

// Files a cue sheet or m3u playlist points to (absolute paths), so the
// scanner can skip track files and individual discs of a playlist.
QStringList referencedFiles(const QString &cueOrM3uPath);

} // namespace gt
