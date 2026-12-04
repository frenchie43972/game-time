#include "core/Rewind.h"

#include "core/LibretroCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace gt {

// --- RewindBuffer ---------------------------------------------------------------
//
// Delta format: a sequence of records [u32 skip][u32 length][length bytes], where
// `skip` bytes are unchanged and the next `length` bytes are XORed with the data.
// A state of a different size can't be expressed as a delta; push() clears the
// buffer in that case.

namespace {

void putU32(QByteArray &out, uint32_t v)
{
    char b[4];
    std::memcpy(b, &v, 4);
    out.append(b, 4);
}

uint32_t getU32(const char *p)
{
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

RewindBuffer::RewindBuffer(size_t maxEntries, size_t maxBytes)
    : m_maxEntries(maxEntries)
    , m_maxBytes(maxBytes)
{
}

void RewindBuffer::setLimits(size_t maxEntries, size_t maxBytes)
{
    m_maxEntries = std::max<size_t>(maxEntries, 1);
    m_maxBytes = maxBytes;
    trim();
}

void RewindBuffer::clear()
{
    m_current.clear();
    m_deltas.clear();
    m_used = 0;
}

QByteArray RewindBuffer::encodeDelta(const QByteArray &older, const QByteArray &newer)
{
    Q_ASSERT(older.size() == newer.size());
    const auto *a = reinterpret_cast<const uint8_t *>(older.constData());
    const auto *b = reinterpret_cast<const uint8_t *>(newer.constData());
    const size_t n = size_t(newer.size());

    QByteArray out;
    size_t i = 0;
    while (i < n) {
        const size_t runStart = i;
        while (i < n && a[i] == b[i])
            ++i;
        if (i == n)
            break; // trailing unchanged bytes need no record
        const size_t skip = i - runStart;
        const size_t litStart = i;
        // A literal ends at the next run of 8+ equal bytes (shorter runs cost more to skip).
        size_t equal = 0;
        while (i < n) {
            if (a[i] == b[i]) {
                if (++equal >= 8)
                    break;
            } else {
                equal = 0;
            }
            ++i;
        }
        const size_t litEnd = i - (i < n ? equal - 1 : equal);
        i = litEnd;
        putU32(out, uint32_t(skip));
        putU32(out, uint32_t(litEnd - litStart));
        const qsizetype at = out.size();
        out.resize(at + qsizetype(litEnd - litStart));
        auto *dst = reinterpret_cast<uint8_t *>(out.data() + at);
        for (size_t k = litStart; k < litEnd; ++k)
            *dst++ = uint8_t(a[k] ^ b[k]);
    }
    return out;
}

void RewindBuffer::applyDelta(QByteArray &state, const QByteArray &delta)
{
    auto *s = reinterpret_cast<uint8_t *>(state.data());
    const size_t n = size_t(state.size());
    const char *p = delta.constData();
    const char *end = p + delta.size();
    size_t pos = 0;
    while (end - p >= 8) {
        pos += getU32(p);
        const uint32_t len = getU32(p + 4);
        p += 8;
        if (pos + len > n || uint32_t(end - p) < len)
            return; // corrupt; can't happen for deltas we made
        for (uint32_t k = 0; k < len; ++k)
            s[pos + k] ^= uint8_t(p[k]);
        p += len;
        pos += len;
    }
}

void RewindBuffer::push(const QByteArray &state)
{
    if (state.isEmpty())
        return;
    if (m_current.size() != state.size()) {
        clear();
        m_current = state;
        m_current.detach();
        return;
    }
    QByteArray delta = encodeDelta(state, m_current); // leads from the new state back to the current one
    m_used += size_t(delta.size());
    m_deltas.push_back(std::move(delta));
    m_current = state;
    m_current.detach();
    trim();
}

bool RewindBuffer::pop(QByteArray &state)
{
    if (m_deltas.empty())
        return false;
    applyDelta(m_current, m_deltas.back());
    m_used -= size_t(m_deltas.back().size());
    m_deltas.pop_back();
    state = m_current;
    return true;
}

void RewindBuffer::trim()
{
    while (!m_deltas.empty() && (m_deltas.size() > m_maxEntries || memoryUsed() > m_maxBytes)) {
        m_used -= size_t(m_deltas.front().size());
        m_deltas.pop_front();
    }
}

// --- Rewinder -------------------------------------------------------------------

void Rewinder::configure(LibretroCore &core, bool enabled, int seconds, double fps)
{
    m_enabled = enabled;
    m_available = false;
    m_reason.clear();
    clear();
    if (!enabled) {
        m_reason = QStringLiteral("Rewind is turned off");
        return;
    }

    const QByteArray probe = core.serialize();
    const size_t size = size_t(probe.size());
    if (size == 0) {
        m_reason = QStringLiteral("This core can't rewind (no save state support)");
        return;
    }
    if (size > kMaxStateSize) {
        m_reason = QStringLiteral("Rewind isn't available for this system (save states are too large)");
        return;
    }

    // Big states are captured less often so serializing stays cheap.
    m_interval = size <= (512u << 10) ? 1 : size <= (2u << 20) ? 2 : size <= (8u << 20) ? 4 : 8;
    const double capturesPerSecond = (fps > 1.0 ? fps : 60.0) / m_interval;
    const auto entries = size_t(std::ceil(std::max(seconds, 1) * capturesPerSecond));
    m_buffer.setLimits(entries, kMemoryBudget);
    m_available = true;
}

void Rewinder::frameDone(LibretroCore &core)
{
    if (!m_available)
        return;
    if (++m_frame < m_interval)
        return;
    m_frame = 0;
    m_scratch = core.serialize();
    m_buffer.push(m_scratch);
}

bool Rewinder::stepBack(LibretroCore &core)
{
    if (!m_available || !m_buffer.pop(m_scratch))
        return false;
    m_frame = 0;
    return core.unserialize(m_scratch);
}

} // namespace gt
