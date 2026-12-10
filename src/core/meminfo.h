// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QByteArray>
#include <QString>

// Snapshot of /proc/meminfo. All sizes are KiB, as the kernel reports them.
struct MemInfo
{
    bool valid = false;
    quint64 total = 0;
    quint64 free = 0;
    quint64 available = 0;
    quint64 buffers = 0;
    quint64 cached = 0;
    quint64 sReclaimable = 0;
    quint64 shmem = 0;
    quint64 swapTotal = 0;
    quint64 swapFree = 0;
    quint64 dirty = 0;

    // "Used" the way modern tools count it: what is not available to new allocations.
    quint64 used() const { return total > available ? total - available : 0; }
    // Memory held by applications and the kernel (not cache, not free).
    quint64 appMemory() const;
    // Reclaimable caches: page cache, buffers and reclaimable slab.
    quint64 cache() const;
    quint64 swapUsed() const { return swapTotal > swapFree ? swapTotal - swapFree : 0; }
    double usedFraction() const { return total ? double(used()) / double(total) : 0.0; }
    double swapFraction() const { return swapTotal ? double(swapUsed()) / double(swapTotal) : 0.0; }
};

// Kernel pressure-stall information (/proc/pressure/memory), percentages.
struct MemPressure
{
    bool valid = false;
    double some10 = 0; // share of time at least one task stalled on memory (10 s avg)
    double full10 = 0; // share of time all tasks stalled on memory (10 s avg)

    enum Level { Unknown, Low, Moderate, High };
    Level level() const;
};

MemInfo parseMemInfo(const QByteArray &text);
MemInfo readMemInfo(const QString &path = QStringLiteral("/proc/meminfo"));
MemPressure parsePressure(const QByteArray &text);
MemPressure readPressure(const QString &path = QStringLiteral("/proc/pressure/memory"));

// Physical RAM installed, in KiB, summed from the memory modules that systemd's
// udev reads from the firmware (SMBIOS) and stores, world-readable, in
// /run/udev/data/+dmi:id as MEMORY_DEVICE_<n>_SIZE. MemTotal is less than this:
// the firmware, the kernel and built-in graphics reserve part of it at boot.
// Returns 0 when it is not known (no udev data, a VM, an old systemd).
quint64 parseInstalledRam(const QByteArray &udevData);
quint64 installedRam(const QString &path = QStringLiteral("/run/udev/data/+dmi:id"));

// Reads a small /proc or /sys file in one go (their stat size is 0, so QFile::size is useless).
QByteArray readProcFile(const QString &path, qint64 maxBytes = 64 * 1024);
