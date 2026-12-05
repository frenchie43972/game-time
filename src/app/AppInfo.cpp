#include "AppInfo.h"

#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

#include <SDL3/SDL.h>

AppInfo::AppInfo(QObject *parent)
    : QObject(parent)
{
}

QString AppInfo::version() const
{
    return QCoreApplication::applicationVersion();
}

QString AppInfo::qtVersion() const
{
    return QString::fromLatin1(qVersion());
}

QString AppInfo::sdlVersion() const
{
    const int v = SDL_GetVersion();
    return QStringLiteral("%1.%2.%3")
        .arg(SDL_VERSIONNUM_MAJOR(v))
        .arg(SDL_VERSIONNUM_MINOR(v))
        .arg(SDL_VERSIONNUM_MICRO(v));
}

namespace {
QString readManual()
{
    QFile file(QStringLiteral(":/gametime/MANUAL.md"));
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}
} // namespace

QString AppInfo::manual() const
{
    return readManual();
}

bool AppInfo::saveManualPdf(const QString &pathOrUrl, const QString &extraMarkdown) const
{
    const QUrl url(pathOrUrl);
    return exportManualPdf(url.isLocalFile() ? url.toLocalFile() : pathOrUrl, extraMarkdown);
}

bool AppInfo::exportManualPdf(const QString &path, const QString &extraMarkdown)
{
    QString markdown = readManual();
    if (markdown.isEmpty() || path.isEmpty())
        return false;
    if (!extraMarkdown.isEmpty())
        markdown += QStringLiteral("\n\n") + extraMarkdown;

    QPdfWriter writer(path);
    if (!writer.setPageLayout(QPageLayout(QPageSize(QPageSize::Letter), QPageLayout::Portrait, QMarginsF(18, 18, 18, 18),
                                          QPageLayout::Millimeter)))
        return false;
    writer.setTitle(QStringLiteral("Game Time user manual"));
    writer.setCreator(QStringLiteral("Game Time ") + QCoreApplication::applicationVersion());

    QTextDocument doc;
    doc.setDefaultFont(QFont(QStringLiteral("Segoe UI"), 10));
    doc.setDefaultStyleSheet(QStringLiteral("table { border-collapse: collapse; } th, td { padding: 3px 6px; }"));
    doc.setMarkdown(markdown);
    doc.print(&writer); // paginates onto the writer's pages
    return QFile::exists(path);
}
