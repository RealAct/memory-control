// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "memorymonitor.h"
#include <unistd.h>

MemoryMonitor::MemoryMonitor(QObject *parent)
    : QObject(parent)
{
    m_timer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &MemoryMonitor::refresh);
    m_history.reserve(HistoryLength);
    applyInterval();
}

void MemoryMonitor::setInterval(int seconds)
{
    m_interval = qBound(1, seconds, 10);
    applyInterval();
}

void MemoryMonitor::setIdle(bool idle)
{
    m_idle = idle;
    applyInterval();
}

void MemoryMonitor::setProcessScanEnabled(bool on)
{
    if (m_scanProcesses == on)
        return;
    m_scanProcesses = on;
    if (on)
        refreshProcesses();
    else
        m_apps.clear(); // free the memory while nobody looks
}

void MemoryMonitor::applyInterval()
{
    const int s = m_idle ? qMax(m_interval, 5) : m_interval;
    m_timer.start(s * 1000);
}

void MemoryMonitor::refresh()
{
    const MemInfo m = readMemInfo();
    if (m.valid)
        m_info = m;
    m_pressure = readPressure();
    if (m_history.size() >= HistoryLength)
        m_history.removeFirst();
    m_history.append(float(m_info.usedFraction()));
    emit updated();

    // Process scans are the expensive part: at most every other tick.
    if (m_scanProcesses && (++m_tick % 2 == 0 || m_interval >= 3))
        refreshProcesses();
}

void MemoryMonitor::refreshProcesses()
{
    if (!m_desktopIndex.isBuilt())
        m_desktopIndex.build();
    m_apps = ProcessScanner::group(ProcessScanner::scan(), &m_desktopIndex, getuid());
    emit processesUpdated();
}
