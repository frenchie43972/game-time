#include "cheats/MemorySearch.h"

namespace gt {

quint16 MemorySearch::read(const QByteArray &ram, quint32 address) const
{
    if (qsizetype(address) + m_bytes > ram.size())
        return 0;
    const auto *p = reinterpret_cast<const uint8_t *>(ram.constData()) + address;
    return m_bytes == 2 ? quint16(p[0] | (p[1] << 8)) : quint16(p[0]);
}

void MemorySearch::start(const QByteArray &ram, int bytes)
{
    m_bytes = bytes == 2 ? 2 : 1;
    m_active = true;
    m_filters = 0;
    m_last = ram;
    m_now = ram;
    m_addresses.clear();
    const qsizetype last = ram.size() - m_bytes;
    if (last >= 0) {
        m_addresses.reserve(size_t(last + 1));
        for (qsizetype a = 0; a <= last; ++a)
            m_addresses.push_back(quint32(a));
    }
}

void MemorySearch::filter(const QByteArray &ram, Compare compare, quint16 value)
{
    if (!m_active)
        return;
    std::vector<quint32> kept;
    for (quint32 address : m_addresses) {
        const quint16 before = read(m_last, address);
        const quint16 now = read(ram, address);
        bool keep = false;
        switch (compare) {
        case Compare::Equal: keep = now == value; break;
        case Compare::Changed: keep = now != before; break;
        case Compare::Unchanged: keep = now == before; break;
        case Compare::Increased: keep = now > before; break;
        case Compare::Decreased: keep = now < before; break;
        }
        if (keep && qsizetype(address) + m_bytes <= ram.size())
            kept.push_back(address);
    }
    m_addresses.swap(kept);
    m_last = ram;
    m_now = ram;
    ++m_filters;
}

void MemorySearch::refresh(const QByteArray &ram)
{
    if (m_active && ram.size() == m_last.size())
        m_now = ram;
}

void MemorySearch::clear()
{
    m_active = false;
    m_filters = 0;
    m_addresses.clear();
    m_addresses.shrink_to_fit();
    m_last.clear();
    m_now.clear();
}

QList<MemorySearch::Candidate> MemorySearch::candidates(size_t limit) const
{
    QList<Candidate> list;
    for (size_t i = 0; i < m_addresses.size() && i < limit; ++i) {
        const quint32 a = m_addresses[i];
        list.append({a, read(m_last, a), read(m_now, a)});
    }
    return list;
}

} // namespace gt
