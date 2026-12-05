#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

// Read-only build and runtime facts for the UI (status bar, about screen).
class AppInfo : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString qtVersion READ qtVersion CONSTANT)
    Q_PROPERTY(QString sdlVersion READ sdlVersion CONSTANT)

public:
    explicit AppInfo(QObject *parent = nullptr);

    QString version() const;
    QString qtVersion() const;
    QString sdlVersion() const;

    // The user manual (docs/MANUAL.md, built into the app) as Markdown.
    Q_INVOKABLE QString manual() const;
    // Saves the manual as a PDF; `extraMarkdown` (the player's current
    // controls) is added at the end. Accepts a path or a file:// URL.
    Q_INVOKABLE bool saveManualPdf(const QString &pathOrUrl, const QString &extraMarkdown = QString()) const;
    static bool exportManualPdf(const QString &path, const QString &extraMarkdown = QString());
};
