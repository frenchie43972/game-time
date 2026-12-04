#include "GameSettingsController.h"

#include "GameController.h"
#include "core/Paths.h"

#include <QJSEngine>
#include <QSettings>

#include <algorithm>

GameSettingsController *GameSettingsController::s_instance = nullptr;

namespace {
const char *const kScaleNames[] = {"Integer scaling", "Fit to window", "Stretch"};
}

GameSettingsController::GameSettingsController(GameController *game, QObject *parent)
    : QObject(parent)
    , m_game(game)
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    const QSettings s(gt::paths::settingsFile(), QSettings::IniFormat);
    m_global.filter = std::clamp(s.value("video/filter", 0).toInt(), 0, 2);
    m_global.rewind = s.value("rewind/enabled", true).toBool();
    m_global.rewindSeconds = std::clamp(s.value("rewind/seconds", 20).toInt(), gt::kMinRewindSeconds, gt::kMaxRewindSeconds);
    m_global.scaleMode = int(m_game->scaleMode());
    recompute();

    connect(m_game, &GameController::gameStarting, this, &GameSettingsController::onGameStarting);
    connect(m_game, &GameController::scaleModeChanged, this, [this] {
        m_global.scaleMode = int(m_game->scaleMode());
        recompute();
    });
    connect(m_game, &GameController::runningChanged, this, [this] {
        if (!m_game->running() && !m_game->loading() && !m_romPath.isEmpty()) {
            m_romPath.clear();
            m_overrides = {};
            recompute();
            emit currentGameChanged();
            emit coreOptionsChanged();
        }
    });
    connect(m_game->session(), &gt::EmulationSession::coreOptionsChanged, this,
            &GameSettingsController::coreOptionsChanged);
}

GameSettingsController::~GameSettingsController()
{
    s_instance = nullptr;
}

GameSettingsController *GameSettingsController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QStringList GameSettingsController::filterNames() const
{
    return {QStringLiteral("Off"), QStringLiteral("Scanlines"), QStringLiteral("CRT")};
}

void GameSettingsController::onGameStarting(const QString &romPath)
{
    m_romPath = romPath;
    m_overrides = gt::GameOverrides::load(gt::GameOverrides::fileFor(romPath));
    m_game->session()->setCoreOptionOverrides(m_overrides.coreOptions);
    recompute();
    emit currentGameChanged();
}

void GameSettingsController::recompute()
{
    const gt::GlobalGameSettings before = m_effective;
    m_effective = gt::resolveGameSettings(m_global, m_overrides);
    const bool rewindChanged = before.rewind != m_effective.rewind || before.rewindSeconds != m_effective.rewindSeconds;
    if (rewindChanged) // reconfiguring clears the rewind buffer, so only when it matters
        m_game->session()->setRewind(m_effective.rewind, m_effective.rewindSeconds);
    if (rewindChanged || before.scaleMode != m_effective.scaleMode || before.filter != m_effective.filter)
        emit effectiveChanged();
}

void GameSettingsController::saveGlobals()
{
    QSettings s(gt::paths::settingsFile(), QSettings::IniFormat);
    s.setValue("video/filter", m_global.filter);
    s.setValue("rewind/enabled", m_global.rewind);
    s.setValue("rewind/seconds", m_global.rewindSeconds);
    emit globalsChanged();
    recompute();
}

void GameSettingsController::setFilter(int filter)
{
    filter = std::clamp(filter, 0, 2);
    if (filter == m_global.filter)
        return;
    m_global.filter = filter;
    saveGlobals();
}

void GameSettingsController::setRewind(bool enabled)
{
    if (enabled == m_global.rewind)
        return;
    m_global.rewind = enabled;
    saveGlobals();
}

void GameSettingsController::setRewindSeconds(int seconds)
{
    seconds = std::clamp(seconds, gt::kMinRewindSeconds, gt::kMaxRewindSeconds);
    if (seconds == m_global.rewindSeconds)
        return;
    m_global.rewindSeconds = seconds;
    saveGlobals();
}

void GameSettingsController::cycleScaleMode()
{
    const int next = (m_effective.scaleMode + 1) % 3;
    if (!m_romPath.isEmpty() && m_overrides.scaleMode) {
        setOverride(m_romPath, QStringLiteral("scaleMode"), next);
        m_game->showToast(QStringLiteral("%1 (this game)").arg(QString::fromLatin1(kScaleNames[next])));
    } else {
        m_game->setScaleMode(GameController::ScaleMode(next));
    }
}

QVariantMap GameSettingsController::overridesFor(const QString &romPath) const
{
    const gt::GameOverrides o = romPath == m_romPath ? m_overrides
                                                     : gt::GameOverrides::load(gt::GameOverrides::fileFor(romPath));
    return {
        {QStringLiteral("scaleMode"), o.scaleMode.value_or(-1)},
        {QStringLiteral("filter"), o.filter.value_or(-1)},
        {QStringLiteral("rewind"), o.rewind ? int(*o.rewind) : -1},
        {QStringLiteral("rewindSeconds"), o.rewindSeconds.value_or(-1)},
        {QStringLiteral("coreOptions"), int(o.coreOptions.size())},
        {QStringLiteral("any"), !o.isEmpty()},
    };
}

void GameSettingsController::setOverride(const QString &romPath, const QString &key, int value)
{
    if (romPath.isEmpty())
        return;
    const bool current = romPath == m_romPath;
    gt::GameOverrides o = current ? m_overrides : gt::GameOverrides::load(gt::GameOverrides::fileFor(romPath));
    const std::optional<int> v = value < 0 ? std::nullopt : std::optional<int>(value);
    if (key == u"scaleMode")
        o.scaleMode = v ? std::optional<int>(std::clamp(*v, 0, 2)) : std::nullopt;
    else if (key == u"filter")
        o.filter = v ? std::optional<int>(std::clamp(*v, 0, 2)) : std::nullopt;
    else if (key == u"rewind")
        o.rewind = v ? std::optional<bool>(*v != 0) : std::nullopt;
    else if (key == u"rewindSeconds")
        o.rewindSeconds = v ? std::optional<int>(std::clamp(*v, gt::kMinRewindSeconds, gt::kMaxRewindSeconds)) : std::nullopt;
    else
        return;
    o.save(gt::GameOverrides::fileFor(romPath));
    if (current) {
        m_overrides = o;
        recompute();
    }
    emit overridesChanged(romPath);
}

void GameSettingsController::clearOverrides(const QString &romPath)
{
    gt::GameOverrides().save(gt::GameOverrides::fileFor(romPath));
    if (romPath == m_romPath) {
        // Core options go back to their defaults too.
        for (auto it = m_overrides.coreOptions.cbegin(); it != m_overrides.coreOptions.cend(); ++it)
            for (const gt::CoreOption &opt : m_game->session()->coreOptions())
                if (opt.key == it.key() && !opt.values.isEmpty())
                    m_game->session()->setCoreOption(opt.key, opt.values.first());
        m_overrides = {};
        recompute();
        emit coreOptionsChanged();
    }
    emit overridesChanged(romPath);
}

QVariantList GameSettingsController::coreOptions() const
{
    QVariantList list;
    if (m_romPath.isEmpty())
        return list;
    for (const gt::CoreOption &opt : m_game->session()->coreOptions()) {
        QStringList values;
        for (const QByteArray &v : opt.values)
            values << QString::fromUtf8(v);
        list << QVariantMap{
            {QStringLiteral("key"), QString::fromUtf8(opt.key)},
            {QStringLiteral("description"), opt.description},
            {QStringLiteral("values"), values},
            {QStringLiteral("value"), QString::fromUtf8(opt.value)},
            {QStringLiteral("overridden"), m_overrides.coreOptions.contains(opt.key)},
        };
    }
    return list;
}

void GameSettingsController::setCoreOption(const QString &key, const QString &value)
{
    if (m_romPath.isEmpty())
        return;
    m_overrides.coreOptions.insert(key.toUtf8(), value.toUtf8());
    m_overrides.save(gt::GameOverrides::fileFor(m_romPath));
    m_game->session()->setCoreOption(key.toUtf8(), value.toUtf8());
    emit overridesChanged(m_romPath);
}

void GameSettingsController::resetCoreOption(const QString &key)
{
    if (m_romPath.isEmpty())
        return;
    m_overrides.coreOptions.remove(key.toUtf8());
    m_overrides.save(gt::GameOverrides::fileFor(m_romPath));
    for (const gt::CoreOption &opt : m_game->session()->coreOptions())
        if (opt.key == key.toUtf8() && !opt.values.isEmpty())
            m_game->session()->setCoreOption(opt.key, opt.values.first());
    emit coreOptionsChanged();
    emit overridesChanged(m_romPath);
}
