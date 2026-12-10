// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include "core/meminfo.h"
#include "core/processscanner.h"

#include <QObject>
#include <QTimer>
#include <QVector>

// Polls the kernel's memory counters. Cheap by design: one read of /proc/meminfo
// (and PSI) per tick; the per-process scan only runs while a view needs it.
class MemoryMonitor : public QObject
{
    Q_OBJECT
public:
    static constexpr int HistoryLength = 90;

    explicit MemoryMonitor(QObject *parent = nullptr);

    void setInterval(int seconds);
    // While no window is visible the monitor slows down to save wakeups.
    void setIdle(bool idle);
    void setProcessScanEnabled(bool on);

    const MemInfo &info() const { return m_info; }
    const MemPressure &pressure() const { return m_pressure; }
    const QVector<float> &history() const { return m_history; } // used fraction, oldest first
    const QVector<AppGroup> &apps() const { return m_apps; }

public slots:
    void refresh();
    void refreshProcesses();

signals:
    void updated();
    void processesUpdated();

private:
    void applyInterval();

    QTimer m_timer;
    int m_interval = 2;
    bool m_idle = false;
    bool m_scanProcesses = false;
    int m_tick = 0;
    MemInfo m_info;
    MemPressure m_pressure;
    QVector<float> m_history;
    QVector<AppGroup> m_apps;
    DesktopIndex m_desktopIndex;
};
