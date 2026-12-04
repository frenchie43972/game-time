#pragma once

#include <QByteArray>
#include <QMap>
#include <QString>

#include <optional>

namespace gt {

// Video and rewind settings that apply to every game.
struct GlobalGameSettings {
    int scaleMode = 0;      // GameController::ScaleMode
    int filter = 0;         // 0 off, 1 scanlines, 2 CRT
    bool rewind = true;
    int rewindSeconds = 20;
};

// One game's settings that differ from the globals. Unset fields follow the
// global setting. Kept in <data>/overrides/<rom name>.ini.
struct GameOverrides {
    std::optional<int> scaleMode;
    std::optional<int> filter;
    std::optional<bool> rewind;
    std::optional<int> rewindSeconds;
    QMap<QByteArray, QByteArray> coreOptions; // key -> value, only those changed for this game

    bool isEmpty() const
    {
        return !scaleMode && !filter && !rewind && !rewindSeconds && coreOptions.isEmpty();
    }

    // The file holding the overrides for a ROM (named after the ROM, like battery saves).
    static QString fileFor(const QString &romPath);
    static GameOverrides load(const QString &file);
    // Writes the file, or deletes it when there's nothing left to override.
    bool save(const QString &file) const;

    bool operator==(const GameOverrides &) const = default;
};

// The settings a game actually runs with.
GlobalGameSettings resolveGameSettings(const GlobalGameSettings &global, const GameOverrides &game);

constexpr int kMinRewindSeconds = 5;
constexpr int kMaxRewindSeconds = 120;

} // namespace gt
