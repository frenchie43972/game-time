#pragma once

#include "library/LibraryDb.h"

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QtQml/qqmlregistration.h>

// The games shown in the grid: all library games, filtered by system,
// collection (all / favorites / recent) and search text.
class GameListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by Library.games")

    Q_PROPERTY(QString systemFilter READ systemFilter WRITE setSystemFilter NOTIFY filterChanged)
    Q_PROPERTY(QString collection READ collection WRITE setCollection NOTIFY filterChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY filterChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        SystemRole,
        SystemNameRole,
        SystemColorRole,
        RegionRole,
        PathRole,
        FavoriteRole,
        LastPlayedRole,
        PlaySecondsRole,
        PlayCountRole,
        BoxArtRole,
        IdentifiedRole,
    };

    struct Item {
        gt::GameRecord game;
        QString boxArt; // local file path, empty until downloaded
    };

    explicit GameListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setItems(QList<Item> items);
    void setFavorite(qint64 id, bool favorite);
    void setBoxArt(qint64 id, const QString &path);
    void setPlayStats(qint64 id, qint64 lastPlayed, qint64 playSeconds, int playCount);
    const Item *item(qint64 id) const;
    const QList<Item> &allItems() const { return m_all; }

    // Everything about one game, for the details panel.
    Q_INVOKABLE QVariantMap get(qint64 id) const;
    Q_INVOKABLE int indexOf(qint64 id) const;

    QString systemFilter() const { return m_system; }
    void setSystemFilter(const QString &system);
    QString collection() const { return m_collection; }
    void setCollection(const QString &collection);
    QString search() const { return m_search; }
    void setSearch(const QString &search);

signals:
    void filterChanged();
    void countChanged();
    void gameChanged(qint64 id); // favorite / box art / stats of one game changed

private:
    void refilter();
    bool accepts(const Item &item) const;
    void emitRowChanged(qint64 id, const QList<int> &roles);

    QList<Item> m_all;
    QList<int> m_visible; // indexes into m_all, in display order
    QHash<qint64, int> m_indexById;
    QString m_system;
    QString m_collection = QStringLiteral("all");
    QString m_search;
};
