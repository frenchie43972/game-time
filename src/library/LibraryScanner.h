#pragma once

#include "library/LibraryDb.h"

#include <QObject>
#include <QString>

#include <atomic>
#include <thread>

namespace gt {

// Scans ROM folders on a background thread: finds game files, identifies them
// by CRC against No-Intro DATs, and writes the results to the library database.
// Unchanged files (same size and modification time) are skipped unless forced.
class LibraryScanner : public QObject {
    Q_OBJECT

public:
    struct Result {
        int added = 0;
        int updated = 0;
        int removed = 0;
        int identified = 0; // of added + updated, how many matched a DAT
    };

    LibraryScanner(QString databaseFile, QString datDir, QObject *parent = nullptr);
    ~LibraryScanner() override;

    void start(const QList<FolderRecord> &folders, bool force = false);
    void cancel();
    bool isRunning() const { return m_running.load(); }

    // The DAT file name for a system's databaseName.
    static QString datFileName(const QString &databaseName);

signals:
    void progress(int done, int total);
    void finished(gt::LibraryScanner::Result result);

private:
    void run(QList<FolderRecord> folders, bool force);

    QString m_databaseFile;
    QString m_datDir;
    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_cancel{false};
};

} // namespace gt

Q_DECLARE_METATYPE(gt::LibraryScanner::Result)
