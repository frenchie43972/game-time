#pragma once

#include <QByteArray>
#include <QList>

#include <cstdint>
#include <vector>

namespace gt {

// Cheat finder over a snapshot of system RAM. start() takes every address as a
// candidate; each filter() compares the RAM now with the previous snapshot (or
// with a given value) and keeps the addresses that match. Values are 8-bit or
// 16-bit little-endian; candidates are at every byte offset.
class MemorySearch {
public:
    enum class Compare {
        Equal,       // equal to `value`
        Changed,     // differs from the last snapshot
        Unchanged,   // same as the last snapshot
        Increased,   // greater than the last snapshot
        Decreased,   // less than the last snapshot
    };

    struct Candidate {
        quint32 address;
        quint16 last; // at the last start() / filter()
        quint16 now;  // in the latest snapshot (refresh())
    };

    void start(const QByteArray &ram, int bytes); // bytes: 1 or 2
    void filter(const QByteArray &ram, Compare compare, quint16 value = 0);
    // Updates the "now" values shown for candidates without filtering.
    void refresh(const QByteArray &ram);
    void clear();

    bool isActive() const { return m_active; }
    int bytes() const { return m_bytes; }
    size_t count() const { return m_addresses.size(); }
    int filters() const { return m_filters; }
    // The first `limit` candidates.
    QList<Candidate> candidates(size_t limit) const;
    // Value at `address` in a snapshot (0 if out of range).
    quint16 read(const QByteArray &ram, quint32 address) const;

private:
    bool m_active = false;
    int m_bytes = 1;
    int m_filters = 0;
    std::vector<quint32> m_addresses;
    QByteArray m_last; // snapshot filters compare against
    QByteArray m_now;  // latest snapshot, for display
};

} // namespace gt
