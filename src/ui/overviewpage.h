// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QWidget>

class MemoryMonitor;
class RingGauge;
class HistoryGraph;
class LegendRow;
class UsageBar;
class Badge;
class PillButton;
class QLabel;
class QVBoxLayout;

class OverviewPage : public QWidget
{
    Q_OBJECT
public:
    explicit OverviewPage(MemoryMonitor *monitor, QWidget *parent = nullptr);
    void setCleaning(bool busy);
    void setResult(const QString &text, bool ok);

signals:
    void freeMemoryRequested();
    void showAppsRequested();

private:
    void refresh();
    void refreshTopApps();

    MemoryMonitor *m_monitor;
    RingGauge *m_gauge;
    HistoryGraph *m_graph;
    LegendRow *m_appRow, *m_cacheRow, *m_freeRow, *m_usableRow, *m_installedRow = nullptr;
    quint64 m_installed = 0; // physical RAM in KiB, 0 if unknown
    LegendRow *m_swapRow;
    UsageBar *m_swapBar;
    Badge *m_pressure;
    PillButton *m_freeButton;
    QLabel *m_result;
    QVBoxLayout *m_topLayout;
};
