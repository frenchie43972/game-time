#include "CheatController.h"

#include "GameController.h"
#include "cheats/CheatLibrary.h"
#include "cheats/CheatRuntime.h"
#include "cheats/CheatStore.h"
#include "cheats/ChtFile.h"
#include "core/EmulationSession.h"
#include "core/Paths.h"
#include "library/Systems.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

#include <algorithm>

CheatController::CheatController(QObject *parent)
    : QObject(parent)
    , m_guard(std::make_shared<Guard>())
{
    m_guard->self = this;
    GameController *game = GameController::instance();
    if (!game)
        return;
    m_session = game->session();
    connect(m_session, &gt::EmulationSession::started, this, &CheatController::onGameStarted);
    connect(m_session, &gt::EmulationSession::stopped, this, &CheatController::onGameStopped);
    connect(m_session, &gt::EmulationSession::failed, this, &CheatController::onGameStopped);
    connect(this, &CheatController::message, game, [game](const QString &text) { game->showToast(text, 3500); });
    if (m_session->isRunning())
        onGameStarted();
}

CheatController::~CheatController()
{
    std::lock_guard lock(m_guard->mutex);
    m_guard->self = nullptr;
}

QString CheatController::cheatsFolder() const
{
    return QUrl::fromLocalFile(gt::paths::ensureDir(gt::cheatstore::cheatsDir())).toString();
}

// --- Game lifecycle ----------------------------------------------------------

void CheatController::onGameStarted()
{
    ++m_generation;
    m_storePath = gt::cheatstore::pathFor(m_session->coreName(), m_session->gameName());
    m_cheats = gt::cheatstore::load(m_storePath);
    const bool firstRun = !QFileInfo::exists(m_storePath);
    // Every game starts with its cheats off (they're switched off on leaving a
    // game too; this also covers a game that ended in a crash).
    if (switchAllOff(m_cheats))
        gt::cheatstore::save(m_storePath, m_cheats);
    m_search.clear();
    m_searchBusy = false;
    m_ramSize = -1;
    m_available = true;
    emit availableChanged();
    emit cheatsChanged();
    emit searchChanged();

    apply();
    requestSnapshot(SnapshotUse::RamSize);
    if (firstRun)
        loadFromLibrary();
}

// Turns every cheat off; true if any was on.
bool CheatController::switchAllOff(QList<gt::Cheat> &cheats)
{
    bool changed = false;
    for (gt::Cheat &cheat : cheats) {
        changed = changed || cheat.enabled;
        cheat.enabled = false;
    }
    return changed;
}

QString CheatController::cheatFolderFor(const QString &systemId)
{
    if (systemId == u"neogeo")
        return QStringLiteral("FBNeo - Arcade Games"); // arcade cheats are filed under the core
    const gt::SystemInfo *system = gt::systemById(systemId);
    return system ? system->databaseName : QString();
}

// First time a game starts: copy its cheats from the cheat library, all off.
void CheatController::loadFromLibrary()
{
    GameController *game = GameController::instance();
    if (!game)
        return;
    const QString folder = cheatFolderFor(game->systemId());
    QString file;
    if (gt::cheatlibrary::isInstalled())
        file = gt::cheatlibrary::findChtFile(gt::cheatlibrary::libraryDir(), folder, game->databaseName(),
                                             m_session->gameName());
    if (const QString bundled = gt::cheatlibrary::bundledDir(); file.isEmpty() && !bundled.isEmpty())
        file = gt::cheatlibrary::findChtFile(bundled, folder, game->databaseName(), m_session->gameName());
    if (file.isEmpty())
        return;
    QList<gt::Cheat> found = gt::readChtFile(file);
    for (gt::Cheat &c : found)
        c.enabled = false;
    if (found.isEmpty())
        return;
    m_cheats = found;
    gt::cheatstore::save(m_storePath, m_cheats);
    emit cheatsChanged();
    emit message(QStringLiteral("%1 cheats found for this game. Press F9 to turn them on.").arg(found.size()));
}

void CheatController::onGameStopped()
{
    if (!m_storePath.isEmpty() && switchAllOff(m_cheats))
        gt::cheatstore::save(m_storePath, m_cheats);
    ++m_generation;
    m_available = false;
    m_cheats.clear();
    m_storePath.clear();
    m_search.clear();
    m_searchBusy = false;
    m_ramSize = -1;
    emit availableChanged();
    emit cheatsChanged();
    emit searchChanged();
}

// --- Cheat list --------------------------------------------------------------

QVariantList CheatController::cheats() const
{
    QVariantList list;
    for (const gt::Cheat &cheat : m_cheats)
        list << QVariantMap{{"description", cheat.description}, {"code", cheat.code}, {"enabled", cheat.enabled}};
    return list;
}

QString CheatController::formatProblem(const QString &code) const
{
    GameController *game = GameController::instance();
    if (!game)
        return {};
    const gt::SystemInfo *system = gt::systemById(game->systemId());
    return gt::codeFormatProblem(code, game->systemId(), system ? system->shortName : QStringLiteral("This system's"));
}

QString CheatController::addCheat(const QString &description, const QString &code)
{
    if (!m_available)
        return QStringLiteral("No game is running");
    const QString normalized = gt::normalizeCode(code);
    if (normalized.isEmpty())
        return QStringLiteral("Enter a code");
    if (const QString problem = formatProblem(normalized); !problem.isEmpty())
        return problem;
    m_cheats.append({description.trimmed().isEmpty() ? normalized : description.trimmed(), normalized, true});
    persistAndApply();
    return {};
}

QString CheatController::updateCheat(int index, const QString &description, const QString &code)
{
    if (index < 0 || index >= m_cheats.size())
        return QStringLiteral("That cheat no longer exists");
    const QString normalized = gt::normalizeCode(code);
    if (normalized.isEmpty())
        return QStringLiteral("Enter a code");
    if (const QString problem = formatProblem(normalized); !problem.isEmpty())
        return problem;
    m_cheats[index].description = description.trimmed().isEmpty() ? normalized : description.trimmed();
    m_cheats[index].code = normalized;
    persistAndApply();
    return {};
}

void CheatController::setCheatEnabled(int index, bool enabled)
{
    if (index < 0 || index >= m_cheats.size() || m_cheats[index].enabled == enabled)
        return;
    m_cheats[index].enabled = enabled;
    persistAndApply();
}

void CheatController::removeCheat(int index)
{
    if (index < 0 || index >= m_cheats.size())
        return;
    m_cheats.removeAt(index);
    persistAndApply();
}

void CheatController::importCht(const QString &pathOrUrl)
{
    if (!m_available)
        return;
    const QUrl url(pathOrUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
    QString error;
    const QList<gt::Cheat> imported = gt::readChtFile(path, &error);
    if (!error.isEmpty()) {
        emit message(QStringLiteral("Couldn't read %1: %2").arg(QFileInfo(path).fileName(), error));
        return;
    }
    int added = 0;
    for (const gt::Cheat &cheat : imported) {
        const bool duplicate = std::any_of(m_cheats.cbegin(), m_cheats.cend(),
                                           [&](const gt::Cheat &c) { return c.code.compare(cheat.code, Qt::CaseInsensitive) == 0; });
        if (!duplicate) {
            m_cheats.append(cheat);
            ++added;
        }
    }
    if (added > 0)
        persistAndApply();
    emit message(imported.isEmpty() ? QStringLiteral("No cheats found in %1").arg(QFileInfo(path).fileName())
                 : added == 0       ? QStringLiteral("Those cheats are already in the list")
                                    : QStringLiteral("Imported %1 cheats").arg(added));
}

void CheatController::persistAndApply()
{
    if (!gt::cheatstore::save(m_storePath, m_cheats))
        emit message(QStringLiteral("Couldn't save cheats to %1").arg(QDir::toNativeSeparators(m_storePath)));
    emit cheatsChanged();
    apply();
}

void CheatController::apply()
{
    if (m_available)
        gt::applyCheats(*m_session, m_cheats);
}

// --- Memory search -----------------------------------------------------------

void CheatController::requestSnapshot(SnapshotUse use, Compare compare, quint16 value)
{
    if (!m_available)
        return;
    if (use != SnapshotUse::RamSize) {
        m_searchBusy = true;
        emit searchChanged();
    }
    const quint64 generation = m_generation;
    std::weak_ptr<Guard> guard = m_guard;
    m_session->runOnCore([guard, generation, use, compare, value](gt::LibretroCore &core) {
        const QByteArray ram = gt::readSystemRam(core);
        const auto g = guard.lock();
        if (!g)
            return;
        std::lock_guard lock(g->mutex);
        if (CheatController *self = g->self)
            QMetaObject::invokeMethod(self, [self, generation, use, compare, value, ram] {
                self->onSnapshot(generation, use, compare, value, ram);
            }, Qt::QueuedConnection);
    });
}

void CheatController::onSnapshot(quint64 generation, SnapshotUse use, Compare compare, quint16 value,
                                 const QByteArray &ram)
{
    if (generation != m_generation)
        return; // a different game by now
    m_searchBusy = false;
    m_ramSize = int(ram.size());
    if (ram.isEmpty()) {
        m_search.clear();
    } else {
        switch (use) {
        case SnapshotUse::RamSize: break;
        case SnapshotUse::Start: m_search.start(ram, m_pendingBytes); break;
        case SnapshotUse::Filter: m_search.filter(ram, gt::MemorySearch::Compare(compare), value); break;
        case SnapshotUse::Refresh: m_search.refresh(ram); break;
        }
    }
    emit searchChanged();
}

void CheatController::startSearch(int bytes)
{
    m_pendingBytes = bytes == 2 ? 2 : 1;
    requestSnapshot(SnapshotUse::Start);
}

QString CheatController::filterSearch(int compare, const QString &value)
{
    if (!m_search.isActive())
        return QStringLiteral("Start a search first");
    quint16 number = 0;
    if (compare == Equal && !parseValue(value, m_search.bytes(), number))
        return m_search.bytes() == 2 ? QStringLiteral("Enter a number from 0 to 65535")
                                     : QStringLiteral("Enter a number from 0 to 255");
    requestSnapshot(SnapshotUse::Filter, Compare(std::clamp(compare, int(Equal), int(Decreased))), number);
    return {};
}

void CheatController::refreshCandidates()
{
    if (m_search.isActive())
        requestSnapshot(SnapshotUse::Refresh);
}

void CheatController::endSearch()
{
    m_search.clear();
    emit searchChanged();
}

QVariantList CheatController::candidates() const
{
    QVariantList list;
    const int digits = m_ramSize > 0x10000 ? 6 : 4;
    for (const auto &c : m_search.candidates(kShownCandidates))
        list << QVariantMap{
            {"address", int(c.address)},
            {"addressText", QStringLiteral("%1").arg(c.address, digits, 16, QLatin1Char('0')).toUpper()},
            {"last", int(c.last)},
            {"now", int(c.now)},
        };
    return list;
}

QString CheatController::addSearchCheat(int address, const QString &value, const QString &description)
{
    if (!m_available)
        return QStringLiteral("No game is running");
    if (address < 0 || (m_ramSize > 0 && address >= m_ramSize))
        return QStringLiteral("That address is outside system RAM");
    const int bytes = m_search.isActive() ? m_search.bytes() : 1;
    quint16 number = 0;
    if (!parseValue(value, bytes, number))
        return bytes == 2 ? QStringLiteral("Enter a number from 0 to 65535") : QStringLiteral("Enter a number from 0 to 255");
    const QString code = gt::formatRamWrite({quint32(address), number, bytes});
    const QString name = description.trimmed().isEmpty() ? code : description.trimmed();
    m_cheats.append({name, code, true});
    persistAndApply();
    emit message(QStringLiteral("Added cheat: %1").arg(name));
    return {};
}

bool CheatController::parseValue(const QString &text, int bytes, quint16 &out)
{
    QString t = text.trimmed();
    bool ok = false;
    uint number = 0;
    if (t.startsWith(u'$'))
        number = t.mid(1).toUInt(&ok, 16);
    else if (t.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive))
        number = t.mid(2).toUInt(&ok, 16);
    else
        number = t.toUInt(&ok, 10);
    if (!ok || number > (bytes == 2 ? 0xffffu : 0xffu))
        return false;
    out = quint16(number);
    return true;
}
