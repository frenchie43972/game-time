#pragma once

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <deque>

namespace gt {

class LibretroCore;

// A ring buffer of save states for rewinding.
//
// Only the newest state is kept whole. Each older state is stored as the
// difference to the one after it (XOR, with runs of unchanged bytes skipped),
// which is small because a frame changes little of a console's memory.
// When the buffer is over its entry or byte limit, the oldest states go first.
class RewindBuffer {
public:
    RewindBuffer(size_t maxEntries = 600, size_t maxBytes = 256u << 20);

    void setLimits(size_t maxEntries, size_t maxBytes);
    void clear();

    // Adds a new newest state.
    void push(const QByteArray &state);
    // Steps back one state: `state` receives the state before the newest,
    // which becomes the newest. False when there's nothing older.
    bool pop(QByteArray &state);

    size_t count() const { return m_deltas.size(); } // how many steps back are available
    size_t memoryUsed() const { return m_used + size_t(m_current.size()); }
    const QByteArray &newest() const { return m_current; }

    // Exposed for tests.
    static QByteArray encodeDelta(const QByteArray &older, const QByteArray &newer);
    static void applyDelta(QByteArray &state, const QByteArray &delta);

private:
    void trim();

    QByteArray m_current;
    std::deque<QByteArray> m_deltas; // back() leads from m_current to the state before it
    size_t m_used = 0;
    size_t m_maxEntries;
    size_t m_maxBytes;
};

// Drives rewinding for one running core on the emulation thread: captures a
// state every few frames and steps back through them while rewind is held.
// Games whose states are missing or very large aren't rewound.
class Rewinder {
public:
    static constexpr size_t kMaxStateSize = 16u << 20; // larger states: rewind unavailable
    static constexpr size_t kMemoryBudget = 384u << 20;

    // Call after a game loads (or with enabled=false to turn rewinding off).
    void configure(LibretroCore &core, bool enabled, int seconds, double fps);
    void clear() { m_buffer.clear(); m_frame = 0; }

    bool enabled() const { return m_enabled; }
    bool available() const { return m_available; }
    QString unavailableReason() const { return m_reason; }
    int interval() const { return m_interval; }

    // After each emulated frame (not while rewinding).
    void frameDone(LibretroCore &core);
    // Restores the previous captured state. False when the buffer is used up.
    bool stepBack(LibretroCore &core);

    const RewindBuffer &buffer() const { return m_buffer; }

private:
    RewindBuffer m_buffer;
    bool m_enabled = false;
    bool m_available = false;
    QString m_reason;
    int m_interval = 1;
    int m_frame = 0;
    QByteArray m_scratch;
};

} // namespace gt
