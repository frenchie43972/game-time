#pragma once

#include "GameListModel.h"
#include "library/BoxArtCache.h"
#include "library/DatDownloader.h"

#include <QNetworkAccessManager>
#include "library/LibraryDb.h"
#include "library/LibraryScanner.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class GameController;
class QQmlEngine;
class QJSEngine;

// The game library as seen by QML (singleton "Library"): ROM folders,
// scanning, the filtered game list, favorites, box art and play statistics.
class LibraryController : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Library)
    QML_SINGLETON

    Q_PROPERTY(GameListModel *games READ games CONSTANT)
    Q_PROPERTY(QVariantList systems READ systems NOTIFY countsChanged)
    Q_PROPERTY(QVariantList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int favoriteCount READ favoriteCount NOTIFY countsChanged)
    Q_PROPERTY(int recentCount READ recentCount NOTIFY countsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
    Q_PROPERTY(int scanDone READ scanDone NOTIFY scanProgressChanged)
    Q_PROPERTY(int scanTotal READ scanTotal NOTIFY scanProgressChanged)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(QVariantList bios READ bios NOTIFY biosChanged)

public:
    LibraryController(GameController *gameController, QObject *parent);
    ~LibraryController() override;

    static LibraryController *create(QQmlEngine *, QJSEngine *);

    bool open(); // opens the database and loads the library

    Q_INVOKABLE void addFolder(const QString &pathOrUrl);
    Q_INVOKABLE void removeFolder(qint64 folderId);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void updateDatabases(); // re-download DATs, then re-identify everything
    Q_INVOKABLE void setFavorite(qint64 gameId, bool favorite);
    Q_INVOKABLE void play(qint64 gameId);
    Q_INVOKABLE void requestBoxArt(qint64 gameId);
    static QString coverName(const gt::GameRecord &game);
    Q_INVOKABLE void showInFolder(const QString &path) const;
    Q_INVOKABLE void openDataFolder() const;
    Q_INVOKABLE void openBiosFolder() const;
    Q_INVOKABLE void importBios(const QVariantList &urls);
    Q_INVOKABLE void refreshBios() { emit biosChanged(); }
    Q_INVOKABLE QString formatPlaytime(qint64 seconds) const;
    Q_INVOKABLE QString formatLastPlayed(qint64 epochSeconds) const;

    GameListModel *games() { return &m_games; }
    QVariantList systems() const;
    QVariantList folders() const;
    int totalCount() const { return int(m_games.allItems().size()); }
    int favoriteCount() const;
    int recentCount() const;
    bool busy() const { return !m_busyText.isEmpty(); }
    QString busyText() const { return m_busyText; }
    int scanDone() const { return m_scanDone; }
    int scanTotal() const { return m_scanTotal; }
    QString dataDir() const;
    QVariantList bios() const;

signals:
    void countsChanged();
    void foldersChanged();
    void busyChanged();
    void scanProgressChanged();
    void message(const QString &text);
    void biosChanged();

private:
    void reload();
    void startScan(bool force);
    void setBusyText(const QString &text);
    void onGameStarted(const QString &path);
    void onGameStopped(const QString &path, qint64 seconds);
    void downloadCheatLibrary(bool force);

    static LibraryController *s_instance;

    GameController *m_gameController;
    gt::LibraryDb m_db{QStringLiteral("ui")};
    gt::LibraryScanner m_scanner;
    gt::DatDownloader m_datDownloader;
    gt::BoxArtCache m_boxArt;
    QNetworkAccessManager m_network; // cheat library download
    bool m_cheatDownloadBusy = false;
    GameListModel m_games;
    QHash<qint64, QStringList> m_discSets; // shown game id -> every disc's file, for multi-disc games
    QList<gt::FolderRecord> m_folders;
    QString m_busyText;
    int m_scanDone = 0;
    int m_scanTotal = 0;
    bool m_rescanQueued = false;
    bool m_forceQueued = false;
};
