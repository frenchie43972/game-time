#pragma once

#include "input/GameOverrides.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class GameController;
class QQmlEngine;
class QJSEngine;

// Picture filter, rewind and per-game settings (QML singleton "GameSettings").
//
// Global values live in settings.ini; a game's overrides in its own file (see
// gt::GameOverrides). The "effective" properties are what the running game uses.
class GameSettingsController : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(GameSettings)
    QML_SINGLETON

    Q_PROPERTY(int filter READ filter WRITE setFilter NOTIFY globalsChanged)
    Q_PROPERTY(bool rewind READ rewind WRITE setRewind NOTIFY globalsChanged)
    Q_PROPERTY(int rewindSeconds READ rewindSeconds WRITE setRewindSeconds NOTIFY globalsChanged)
    Q_PROPERTY(int effectiveScaleMode READ effectiveScaleMode NOTIFY effectiveChanged)
    Q_PROPERTY(int effectiveFilter READ effectiveFilter NOTIFY effectiveChanged)
    Q_PROPERTY(bool effectiveRewind READ effectiveRewind NOTIFY effectiveChanged)
    Q_PROPERTY(QString currentRomPath READ currentRomPath NOTIFY currentGameChanged)
    Q_PROPERTY(QVariantList coreOptions READ coreOptions NOTIFY coreOptionsChanged)
    Q_PROPERTY(QStringList filterNames READ filterNames CONSTANT)

public:
    GameSettingsController(GameController *game, QObject *parent);
    ~GameSettingsController() override;

    static GameSettingsController *create(QQmlEngine *, QJSEngine *);
    static GameSettingsController *instance() { return s_instance; }

    int filter() const { return m_global.filter; }
    void setFilter(int filter);
    bool rewind() const { return m_global.rewind; }
    void setRewind(bool enabled);
    int rewindSeconds() const { return m_global.rewindSeconds; }
    void setRewindSeconds(int seconds);

    int effectiveScaleMode() const { return m_effective.scaleMode; }
    int effectiveFilter() const { return m_effective.filter; }
    bool effectiveRewind() const { return m_effective.rewind; }
    QString currentRomPath() const { return m_romPath; }
    QStringList filterNames() const;

    // F3 / the scaling hotkey: changes this game's override if it has one,
    // otherwise the global setting.
    void cycleScaleMode();

    // Per-game overrides for any game (by ROM path). Each value is -1 when the
    // game follows the global setting.
    Q_INVOKABLE QVariantMap overridesFor(const QString &romPath) const;
    // key: "scaleMode", "filter", "rewind" (0/1), "rewindSeconds". -1 clears it.
    Q_INVOKABLE void setOverride(const QString &romPath, const QString &key, int value);
    Q_INVOKABLE void clearOverrides(const QString &romPath);

    // Core options of the running game, with "overridden" flags.
    QVariantList coreOptions() const;
    Q_INVOKABLE void setCoreOption(const QString &key, const QString &value);
    Q_INVOKABLE void resetCoreOption(const QString &key);

signals:
    void globalsChanged();
    void effectiveChanged();
    void currentGameChanged();
    void coreOptionsChanged();
    void overridesChanged(const QString &romPath);

private:
    void onGameStarting(const QString &romPath);
    void recompute();
    void saveGlobals();

    static GameSettingsController *s_instance;

    GameController *m_game;
    gt::GlobalGameSettings m_global;
    gt::GlobalGameSettings m_effective;
    QString m_romPath;
    gt::GameOverrides m_overrides; // of the running game
};
