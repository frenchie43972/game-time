#include "library/Bios.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace gt {

const QList<BiosRequirement> &biosRequirements()
{
    // MD5s are the commonly verified dumps listed in the libretro core docs.
    static const QList<BiosRequirement> list = {
        {"psx", "PlayStation BIOS", true,
         {{"scph5501.bin", "USA (SCPH-5501)", {"490f666e1afb15b7362b406ed1cea246"}},
          {"scph5500.bin", "Japan (SCPH-5500)", {"8dd7d5296a650fac7319bce665a6a53c"}},
          {"scph5502.bin", "Europe (SCPH-5502)", {"32736f17079d0b2b7024407c39bd3050"}},
          {"scph1001.bin", "USA (SCPH-1001)", {"924e392ed05558ffdb115408c263dccf"}}}},
        {"segacd", "Sega CD BIOS (one per region)", true,
         {{"bios_CD_U.bin", "USA", {"2efd74e3232ff260e371b99f84024f7f"}},
          {"bios_CD_E.bin", "Europe", {"e66fa1dc5820d254611fdcdba0662372"}},
          {"bios_CD_J.bin", "Japan", {"278a9397d192149e84e820ac621a8edd"}}}},
        {"tgcd", "TurboGrafx-CD System Card 3.0", true,
         {{"syscard3.pce", "System Card 3.0", {"38179df8f4ac870017db21ebcbf53114"}}}},
        {"neogeo", "Neo Geo BIOS (neogeo.zip)", true,
         {{"fbneo/neogeo.zip", "MVS / AES BIOS set", {}}}},
    };
    return list;
}

const BiosRequirement *biosRequirementFor(const QString &systemId)
{
    for (const BiosRequirement &r : biosRequirements())
        if (r.systemId == systemId)
            return &r;
    return nullptr;
}

QString md5OfFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Md5);
    hash.addData(&f);
    return QString::fromLatin1(hash.result().toHex());
}

BiosStatus checkBios(const BiosRequirement &req, const QString &biosDir)
{
    BiosStatus status;
    status.requirement = &req;
    const QDir dir(biosDir);
    for (const BiosFile &file : req.files) {
        const QString path = dir.filePath(file.fileName);
        if (!QFileInfo::exists(path))
            continue;
        if (file.md5.isEmpty() || file.md5.contains(md5OfFile(path))) {
            status.state = BiosState::Ready;
            status.foundFile = file.fileName;
            return status;
        }
        if (status.state == BiosState::Missing) {
            status.state = BiosState::Unverified;
            status.foundFile = file.fileName;
        }
    }
    return status;
}

QStringList importBios(const QStringList &files, const QString &biosDir, QStringList *skipped)
{
    QDir().mkpath(biosDir);
    QStringList saved;
    for (const QString &source : files) {
        const QString md5 = md5OfFile(source);
        const QString sourceName = QFileInfo(source).fileName();
        QString target;
        for (const BiosRequirement &req : biosRequirements()) {
            for (const BiosFile &file : req.files) {
                if (!md5.isEmpty() && file.md5.contains(md5))
                    target = file.fileName;
                else if (target.isEmpty() && sourceName.compare(QFileInfo(file.fileName).fileName(), Qt::CaseInsensitive) == 0)
                    target = file.fileName;
            }
        }
        if (target.isEmpty()) {
            if (skipped)
                *skipped << sourceName;
            continue;
        }
        const QString dest = QDir(biosDir).filePath(target);
        if (QFileInfo(source).canonicalFilePath() == QFileInfo(dest).canonicalFilePath()) {
            saved << target; // already in place
            continue;
        }
        QDir().mkpath(QFileInfo(dest).absolutePath());
        QFile::remove(dest);
        if (QFile::copy(source, dest))
            saved << target;
        else if (skipped)
            *skipped << sourceName;
    }
    return saved;
}

} // namespace gt
