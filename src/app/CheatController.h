#pragma once

#include "cheats/Cheat.h"
#include "cheats/MemorySearch.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <mutex>

namespace gt {
class EmulationSession;
}

// Cheats for the running game, as seen by QML (singleton "Cheats"): the
// per-game cheat list, .cht import, and the memory search (cheat finder).
// Cheats are saved per game and reapplied every time the game starts.
class CheatController : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Cheats)
    QML_SINGLETON

    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantList cheats READ cheats NOTIFY cheatsChanged)
    Q_PROPERTY(QString cheatsFolder READ cheatsFolder CONSTANT)
    // -1 while unknown, 0 when the core doesn't expose system RAM.
    Q_PROPERTY(int ramSize READ ramSize NOTIFY searchChanged)
    Q_PROPERTY(bool searchActive READ searchActive NOTIFY searchChanged)
    Q_PROPERTY(bool searchBusy READ searchBusy NOTIFY searchChanged)
    Q_PROPERTY(int searchBytes READ searchBytes NOTIFY searchChanged)
    Q_PROPERTY(int searchFilters READ searchFilters NOTIFY searchChanged)
    Q_PROPERTY(int candidateCount READ candidateCount NOTIFY searchChanged)
    Q_PROPERTY(QVariantList candidates READ candidates NOTIFY searchChanged)

public:
    enum Compare { Equal, Changed, Unchanged, Increased, Decreased };
    Q_ENUM(Compare)

    static constexpr int kShownCandidates = 200;

    explicit CheatController(QObject *parent = nullptr);
    ~CheatController() override;

    bool available() const { return m_available; }
    QVariantList cheats() const;
    QString cheatsFolder() const;
    int ramSize() const { return m_ramSize; }
    bool searchActive() const { return m_search.isActive(); }
    bool searchBusy() const { return m_searchBusy; }
    int searchBytes() const { return m_search.bytes(); }
    int searchFilters() const { return m_search.filters(); }
    int candidateCount() const { return int(m_search.count()); }
    QVariantList candidates() const;

    // Each returns an error message, or an empty string on success.
    Q_INVOKABLE QString addCheat(const QString &description, const QString &code);
    Q_INVOKABLE QString updateCheat(int index, const QString &description, const QString &code);
    Q_INVOKABLE void setCheatEnabled(int index, bool enabled);
    Q_INVOKABLE void removeCheat(int index);
    Q_INVOKABLE void importCht(const QString &pathOrUrl);

    Q_INVOKABLE void startSearch(int bytes);
    // `value` is only used by Equal; decimal, or hex with 0x / $.
    Q_INVOKABLE QString filterSearch(int compare, const QString &value);
    Q_INVOKABLE void refreshCandidates();
    Q_INVOKABLE void endSearch();
    // Saves a RAM-write cheat that holds `address` at `value`.
    Q_INVOKABLE QString addSearchCheat(int address, const QString &value, const QString &description);

    // "12", "0x0C", "$0C" -> 12. Returns false if it isn't a number in range.
    static bool parseValue(const QString &text, int bytes, quint16 &out);

signals:
    void availableChanged();
    void cheatsChanged();
    void searchChanged();
    void message(const QString &text);

private:
    enum class SnapshotUse { RamSize, Start, Filter, Refresh };

    void onGameStarted();
    void onGameStopped();
    void persistAndApply();
    void loadFromLibrary();
    static QString cheatFolderFor(const QString &systemId);
    static bool switchAllOff(QList<gt::Cheat> &cheats);
    QString formatProblem(const QString &code) const;
    void apply();
    void requestSnapshot(SnapshotUse use, Compare compare = Equal, quint16 value = 0);
    void onSnapshot(quint64 generation, SnapshotUse use, Compare compare, quint16 value, const QByteArray &ram);

    // Lets callbacks from the emulation thread reach this object only while it exists.
    struct Guard {
        std::mutex mutex;
        CheatController *self = nullptr;
    };
    std::shared_ptr<Guard> m_guard;

    gt::EmulationSession *m_session = nullptr;
    bool m_available = false;
    quint64 m_generation = 0; // bumped per game so late snapshots are ignored
    QString m_storePath;
    QList<gt::Cheat> m_cheats;

    gt::MemorySearch m_search;
    int m_ramSize = -1;
    bool m_searchBusy = false;
    int m_pendingBytes = 1;
};
