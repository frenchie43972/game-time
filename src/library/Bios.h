#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace gt {

// One acceptable BIOS file. An empty md5 list means any version is accepted.
struct BiosFile {
    QString fileName;    // name the core looks for, in the BIOS folder
    QString label;       // "USA (SCPH-5501)"
    QStringList md5;     // lower-case hex of known good dumps
};

// A BIOS a system needs. Any one of the files satisfies it.
struct BiosRequirement {
    QString systemId;
    QString description;   // shown in Settings
    bool requiredForAll;   // false: only some games need it
    QList<BiosFile> files;
};

enum class BiosState {
    Ready,        // a file is present and matches a known dump
    Unverified,   // a file is present but its contents aren't a known dump
    Missing,
};

struct BiosStatus {
    const BiosRequirement *requirement = nullptr;
    BiosState state = BiosState::Missing;
    QString foundFile;   // which file satisfied it
};

const QList<BiosRequirement> &biosRequirements();
const BiosRequirement *biosRequirementFor(const QString &systemId);

// Checks the BIOS folder for one requirement.
BiosStatus checkBios(const BiosRequirement &req, const QString &biosDir);

// Copies files into the BIOS folder. Files whose contents match a known dump
// are saved under the name the core expects (so "PS1 US.bin" becomes
// "scph5501.bin"); files whose name matches are copied as they are.
// Returns the names saved; `skipped` gets the files that weren't recognized.
QStringList importBios(const QStringList &files, const QString &biosDir, QStringList *skipped = nullptr);

QString md5OfFile(const QString &path);

} // namespace gt
