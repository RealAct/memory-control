// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "meminfo.h"

#include <QHash>
#include <algorithm>

#include <QFile>
#include <QList>

quint64 MemInfo::appMemory() const
{
    const quint64 nonApp = free + cache();
    return total > nonApp ? total - nonApp : 0;
}

quint64 MemInfo::cache() const
{
    // Shared memory (tmpfs, shm) lives in Cached but cannot be dropped: count it as app memory.
    const quint64 c = buffers + cached + sReclaimable;
    return c > shmem ? c - shmem : c;
}

MemPressure::Level MemPressure::level() const
{
    if (!valid)
        return Unknown;
    if (full10 >= 5.0 || some10 >= 25.0)
        return High;
    if (some10 >= 5.0)
        return Moderate;
    return Low;
}

QByteArray readProcFile(const QString &path, qint64 maxBytes)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return {};
    QByteArray out;
    char buf[4096];
    while (out.size() < maxBytes) {
        const qint64 n = f.read(buf, sizeof buf);
        if (n <= 0)
            break;
        out.append(buf, int(n));
    }
    return out;
}

MemInfo parseMemInfo(const QByteArray &text)
{
    MemInfo m;
    int found = 0;
    for (const QByteArray &line : text.split('\n')) {
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        const QByteArray key = line.left(colon);
        bool ok = false;
        const QByteArray rest = line.mid(colon + 1).trimmed();
        const int sp = rest.indexOf(' ');
        const quint64 v = (sp < 0 ? rest : rest.left(sp)).toULongLong(&ok);
        if (!ok)
            continue;
        quint64 *dst = nullptr;
        if (key == "MemTotal") dst = &m.total;
        else if (key == "MemFree") dst = &m.free;
        else if (key == "MemAvailable") dst = &m.available;
        else if (key == "Buffers") dst = &m.buffers;
        else if (key == "Cached") dst = &m.cached;
        else if (key == "SReclaimable") dst = &m.sReclaimable;
        else if (key == "Shmem") dst = &m.shmem;
        else if (key == "SwapTotal") dst = &m.swapTotal;
        else if (key == "SwapFree") dst = &m.swapFree;
        else if (key == "Dirty") dst = &m.dirty;
        if (dst) {
            *dst = v;
            ++found;
        }
    }
    m.valid = m.total > 0 && found >= 3;
    if (m.valid && m.available == 0) // pre-3.14 kernels: rough estimate
        m.available = m.free + m.cache();
    if (m.available > m.total)
        m.available = m.total;
    return m;
}

MemInfo readMemInfo(const QString &path)
{
    return parseMemInfo(readProcFile(path));
}

MemPressure parsePressure(const QByteArray &text)
{
    MemPressure p;
    for (const QByteArray &line : text.split('\n')) {
        const bool some = line.startsWith("some ");
        const bool full = line.startsWith("full ");
        if (!some && !full)
            continue;
        for (const QByteArray &field : line.split(' ')) {
            if (field.startsWith("avg10=")) {
                bool ok = false;
                const double v = field.mid(6).toDouble(&ok);
                if (ok) {
                    (some ? p.some10 : p.full10) = v;
                    p.valid = true;
                }
            }
        }
    }
    return p;
}

MemPressure readPressure(const QString &path)
{
    return parsePressure(readProcFile(path));
}

quint64 parseInstalledRam(const QByteArray &udevData)
{
    QHash<QByteArray, QByteArray> props;
    for (const QByteArray &line : udevData.split('\n')) {
        if (!line.startsWith("E:"))
            continue;
        const QByteArray kv = line.mid(2).trimmed();
        const int eq = kv.indexOf('=');
        if (eq > 0 && kv.startsWith("MEMORY_DEVICE_"))
            props.insert(kv.left(eq), kv.mid(eq + 1).trimmed());
    }
    quint64 bytes = 0;
    for (auto it = props.cbegin(); it != props.cend(); ++it) {
        // Only MEMORY_DEVICE_<n>_SIZE: newer firmware also reports
        // _VOLATILE_SIZE, _LOGICAL_SIZE... for the same module, which must not add up.
        const QByteArray &key = it.key();
        if (!key.endsWith("_SIZE"))
            continue;
        const QByteArray num = key.mid(14, key.size() - 14 - 5); // between "MEMORY_DEVICE_" and "_SIZE"
        if (num.isEmpty() || !std::all_of(num.cbegin(), num.cend(), [](char c) { return c >= '0' && c <= '9'; }))
            continue;
        const QByteArray prefix = key.left(key.size() - 4); // "MEMORY_DEVICE_<n>_"
        if (props.value(prefix + "PRESENT", "1") == "0")
            continue;
        bool ok = false;
        const quint64 v = it.value().toULongLong(&ok);
        if (ok && v < (quint64(1) << 50)) // ignore absurd values (> 1 PiB per module)
            bytes += v;
    }
    return bytes / 1024;
}

quint64 installedRam(const QString &path)
{
    return parseInstalledRam(readProcFile(path, 256 * 1024));
}
