#include "GameListModel.h"

#include "library/Systems.h"

#include <QCollator>
#include <QFileInfo>
#include <QUrl>

#include <algorithm>

GameListModel::GameListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int GameListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_visible.size());
}

QVariant GameListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_visible.size())
        return {};
    const Item &item = m_all[m_visible[index.row()]];
    const gt::GameRecord &g = item.game;
    const gt::SystemInfo *system = gt::systemById(g.system);

    switch (role) {
    case IdRole: return g.id;
    case Qt::DisplayRole:
    case TitleRole: return g.title;
    case SystemRole: return g.system;
    case SystemNameRole: return system ? system->shortName : g.system;
    case SystemColorRole: return system ? system->color : QStringLiteral("#888888");
    case RegionRole: return g.region;
    case PathRole: return g.path;
    case FavoriteRole: return g.favorite;
    case LastPlayedRole: return g.lastPlayed;
    case PlaySecondsRole: return g.playSeconds;
    case PlayCountRole: return g.playCount;
    case BoxArtRole: return item.boxArt.isEmpty() ? QString() : QUrl::fromLocalFile(item.boxArt).toString();
    case IdentifiedRole: return !g.databaseName.isEmpty();
    default: return {};
    }
}

QHash<int, QByteArray> GameListModel::roleNames() const
{
    return {
        {IdRole, "gameId"},          {TitleRole, "title"},           {SystemRole, "system"},
        {SystemNameRole, "systemName"}, {SystemColorRole, "systemColor"}, {RegionRole, "region"},
        {PathRole, "path"},          {FavoriteRole, "favorite"},     {LastPlayedRole, "lastPlayed"},
        {PlaySecondsRole, "playSeconds"}, {PlayCountRole, "playCount"}, {BoxArtRole, "boxArt"},
        {IdentifiedRole, "identified"},
    };
}

void GameListModel::setItems(QList<Item> items)
{
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(items.begin(), items.end(), [&](const Item &a, const Item &b) {
        const int c = collator.compare(a.game.title, b.game.title);
        return c != 0 ? c < 0 : a.game.region < b.game.region;
    });

    beginResetModel();
    m_all = std::move(items);
    m_indexById.clear();
    for (int i = 0; i < m_all.size(); ++i)
        m_indexById.insert(m_all[i].game.id, i);
    m_visible.clear();
    for (int i = 0; i < m_all.size(); ++i)
        if (accepts(m_all[i]))
            m_visible.append(i);
    if (m_collection == u"recent")
        std::stable_sort(m_visible.begin(), m_visible.end(),
                         [this](int a, int b) { return m_all[a].game.lastPlayed > m_all[b].game.lastPlayed; });
    endResetModel();
    emit countChanged();
}

bool GameListModel::accepts(const Item &item) const
{
    const gt::GameRecord &g = item.game;
    if (!m_system.isEmpty() && g.system != m_system)
        return false;
    if (m_collection == u"favorites" && !g.favorite)
        return false;
    if (m_collection == u"recent" && g.lastPlayed == 0)
        return false;
    if (!m_search.isEmpty() && !g.title.contains(m_search, Qt::CaseInsensitive))
        return false;
    return true;
}

void GameListModel::refilter()
{
    QList<Item> items = std::move(m_all);
    setItems(std::move(items));
}

const GameListModel::Item *GameListModel::item(qint64 id) const
{
    const auto it = m_indexById.constFind(id);
    return it == m_indexById.cend() ? nullptr : &m_all[it.value()];
}

QVariantMap GameListModel::get(qint64 id) const
{
    const Item *it = item(id);
    if (!it)
        return {};
    const gt::GameRecord &g = it->game;
    const gt::SystemInfo *system = gt::systemById(g.system);
    return {
        {"gameId", g.id},
        {"title", g.title},
        {"databaseName", g.databaseName},
        {"system", g.system},
        {"systemName", system ? system->name : g.system},
        {"systemShortName", system ? system->shortName : g.system},
        {"systemColor", system ? system->color : QStringLiteral("#888888")},
        {"region", g.region},
        {"path", g.path},
        {"folderUrl", QUrl::fromLocalFile(QFileInfo(g.path).absolutePath()).toString()},
        {"fileName", QFileInfo(g.path).fileName()},
        {"size", g.size},
        {"crc", g.crc},
        {"favorite", g.favorite},
        {"lastPlayed", g.lastPlayed},
        {"playSeconds", g.playSeconds},
        {"playCount", g.playCount},
        {"added", g.added},
        {"boxArt", it->boxArt.isEmpty() ? QString() : QUrl::fromLocalFile(it->boxArt).toString()},
    };
}

int GameListModel::indexOf(qint64 id) const
{
    const auto it = m_indexById.constFind(id);
    return it == m_indexById.cend() ? -1 : int(m_visible.indexOf(it.value()));
}

void GameListModel::emitRowChanged(qint64 id, const QList<int> &roles)
{
    const int row = indexOf(id);
    if (row >= 0)
        emit dataChanged(index(row), index(row), roles);
    emit gameChanged(id);
}

void GameListModel::setFavorite(qint64 id, bool favorite)
{
    const auto it = m_indexById.constFind(id);
    if (it == m_indexById.cend())
        return;
    m_all[it.value()].game.favorite = favorite;
    if (m_collection == u"favorites") {
        refilter(); // the game enters or leaves the visible list
        emit gameChanged(id);
    } else {
        emitRowChanged(id, {FavoriteRole});
    }
}

void GameListModel::setBoxArt(qint64 id, const QString &path)
{
    const auto it = m_indexById.constFind(id);
    if (it == m_indexById.cend())
        return;
    m_all[it.value()].boxArt = path;
    emitRowChanged(id, {BoxArtRole});
}

void GameListModel::setPlayStats(qint64 id, qint64 lastPlayed, qint64 playSeconds, int playCount)
{
    const auto it = m_indexById.constFind(id);
    if (it == m_indexById.cend())
        return;
    gt::GameRecord &g = m_all[it.value()].game;
    g.lastPlayed = lastPlayed;
    g.playSeconds = playSeconds;
    g.playCount = playCount;
    if (m_collection == u"recent") {
        refilter();
        emit gameChanged(id);
    } else {
        emitRowChanged(id, {LastPlayedRole, PlaySecondsRole, PlayCountRole});
    }
}

void GameListModel::setSystemFilter(const QString &system)
{
    if (system == m_system)
        return;
    m_system = system;
    refilter();
    emit filterChanged();
}

void GameListModel::setCollection(const QString &collection)
{
    if (collection == m_collection)
        return;
    m_collection = collection;
    refilter();
    emit filterChanged();
}

void GameListModel::setSearch(const QString &search)
{
    const QString trimmed = search.trimmed();
    if (trimmed == m_search)
        return;
    m_search = trimmed;
    refilter();
    emit filterChanged();
}
