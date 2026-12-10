// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "overviewpage.h"
#include "core/format.h"
#include "memorymonitor.h"
#include "theme.h"
#include "widgets.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

OverviewPage::OverviewPage(MemoryMonitor *monitor, QWidget *parent)
    : QWidget(parent)
    , m_monitor(monitor)
{
    auto *grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(14);

    // ---- Main card: gauge, breakdown, action ----
    auto *main = new Card;
    auto *mainLay = new QHBoxLayout(main);
    mainLay->setContentsMargins(24, 22, 24, 22);
    mainLay->setSpacing(28);

    auto *gaugeCol = new QVBoxLayout;
    m_gauge = new RingGauge;
    gaugeCol->addWidget(m_gauge, 1);
    mainLay->addLayout(gaugeCol, 5);

    auto *info = new QVBoxLayout;
    info->setSpacing(6);
    auto *titleRow = new QHBoxLayout;
    titleRow->addWidget(makeLabel(tr("Memory"), 1.45, true));
    titleRow->addStretch();
    m_pressure = new Badge;
    m_pressure->setToolTip(tr("Memory pressure: how often programs had to wait for memory in the last 10 seconds."));
    titleRow->addWidget(m_pressure);
    info->addLayout(titleRow);
    info->addSpacing(6);
    m_appRow = new LegendRow(tr("App memory"));
    m_cacheRow = new LegendRow(tr("Cached files"));
    m_freeRow = new LegendRow(tr("Free"));
    m_usableRow = new LegendRow(tr("Usable"));
    m_usableRow->setToolTip(tr("Memory the system can use: the installed RAM minus what the firmware, "
                               "the kernel and built-in graphics reserve at startup."));
    m_installed = installedRam();
    if (m_installed) {
        m_installedRow = new LegendRow(tr("Installed"));
        m_installedRow->setToolTip(tr("Total size of the memory modules in this computer."));
    }
    m_appRow->setToolTip(tr("Memory used by running apps and the system. It cannot be reclaimed without closing apps."));
    m_cacheRow->setToolTip(tr("Recently used files kept in RAM to speed things up. Linux gives this memory back automatically when apps need it."));
    for (LegendRow *r : {m_appRow, m_cacheRow, m_freeRow, m_usableRow, m_installedRow})
        if (r)
            info->addWidget(r);
    info->addSpacing(6);
    m_swapRow = new LegendRow(tr("Swap used"));
    info->addWidget(m_swapRow);
    m_swapBar = new UsageBar;
    info->addWidget(m_swapBar);
    info->addStretch();

    auto *actionRow = new QHBoxLayout;
    m_freeButton = new PillButton(tr("Free Up Memory"), PillButton::Primary);
    m_freeButton->setToolTip(tr("Ask the kernel to drop clean caches and compact memory. Needs your password."));
    connect(m_freeButton, &QAbstractButton::clicked, this, &OverviewPage::freeMemoryRequested);
    actionRow->addWidget(m_freeButton);
    actionRow->addStretch();
    info->addLayout(actionRow);
    m_result = makeLabel(QString(), 0.9, false, true);
    m_result->setWordWrap(true);
    info->addWidget(m_result);
    mainLay->addLayout(info, 6);
    grid->addWidget(main, 0, 0, 1, 2);

    // ---- History ----
    auto *hist = new Card;
    auto *histLay = new QVBoxLayout(hist);
    histLay->setContentsMargins(20, 16, 20, 16);
    histLay->addWidget(makeLabel(tr("Recent usage"), 1.1, true));
    m_graph = new HistoryGraph;
    histLay->addWidget(m_graph, 1);
    grid->addWidget(hist, 1, 0);

    // ---- Top apps ----
    auto *top = new Card;
    auto *topLay = new QVBoxLayout(top);
    topLay->setContentsMargins(20, 16, 20, 16);
    auto *topHead = new QHBoxLayout;
    topHead->addWidget(makeLabel(tr("Top apps"), 1.1, true));
    topHead->addStretch();
    auto *seeAll = new PillButton(tr("See all"));
    connect(seeAll, &QAbstractButton::clicked, this, &OverviewPage::showAppsRequested);
    topHead->addWidget(seeAll);
    topLay->addLayout(topHead);
    m_topLayout = new QVBoxLayout;
    m_topLayout->setSpacing(2);
    topLay->addLayout(m_topLayout);
    topLay->addStretch();
    grid->addWidget(top, 1, 1);

    grid->setRowStretch(0, 3);
    grid->setRowStretch(1, 2);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    connect(monitor, &MemoryMonitor::updated, this, &OverviewPage::refresh);
    connect(monitor, &MemoryMonitor::processesUpdated, this, &OverviewPage::refreshTopApps);
    connect(Theme::instance(), &Theme::changed, this, &OverviewPage::refresh);
    refresh();
}

void OverviewPage::refresh()
{
    const MemInfo &m = m_monitor->info();
    if (!m.valid)
        return;
    const Theme *t = Theme::instance();
    const double total = double(m.total);
    m_gauge->setValues(m.appMemory() / total, m.cache() / total, m.usedFraction(),
                       tr("%1 of %2 in use").arg(Format::kib(m.used()), Format::kib(m.total)));
    m_appRow->setValue(Format::kib(m.appMemory()), t->levelColor(m.usedFraction()));
    m_cacheRow->setValue(Format::kib(m.cache()), t->cacheColor());
    m_freeRow->setValue(Format::kib(m.free), t->freeColor());
    m_usableRow->setValue(Format::kib(m.total), Qt::transparent);
    if (m_installedRow) {
        // Whole sizes ("32 GB") read better than "32.0 GB".
        const bool whole = m_installed % (1024 * 1024) == 0;
        m_installedRow->setValue(Format::kib(m_installed, whole ? 0 : 1), Qt::transparent);
    }
    if (m.swapTotal) {
        m_swapRow->setValue(tr("%1 of %2").arg(Format::kib(m.swapUsed()), Format::kib(m.swapTotal)), t->swapColor());
        m_swapBar->setFraction(m.swapFraction(), t->swapColor());
    } else {
        m_swapRow->setValue(tr("No swap"), t->swapColor());
        m_swapBar->setFraction(0, t->swapColor());
    }
    m_graph->setSamples(m_monitor->history(), MemoryMonitor::HistoryLength);

    const MemPressure &pr = m_monitor->pressure();
    switch (pr.level()) {
    case MemPressure::Low: m_pressure->set(tr("Pressure: low"), t->good()); break;
    case MemPressure::Moderate: m_pressure->set(tr("Pressure: moderate"), t->warn()); break;
    case MemPressure::High: m_pressure->set(tr("Pressure: high"), t->bad()); break;
    case MemPressure::Unknown: m_pressure->set(tr("Pressure: n/a"), t->secondaryText()); break;
    }
}

void OverviewPage::refreshTopApps()
{
    // Five rows, created once and only relabelled afterwards. (Swapping row widgets
    // in and out of the layout left a stray, unmanaged row on top of the card that
    // swallowed clicks on "See all".)
    const QVector<AppGroup> &apps = m_monitor->apps();
    while (m_topLayout->count() < 5)
        m_topLayout->addWidget(new LegendRow(QString()));
    const Theme *t = Theme::instance();
    for (int i = 0; i < 5; ++i) {
        auto *row = static_cast<LegendRow *>(m_topLayout->itemAt(i)->widget());
        if (i < apps.size()) {
            row->setLabel(apps[i].title);
            const int n = apps[i].processes.size();
            row->setToolTip((n == 1 ? tr("1 process") : tr("%1 processes").arg(n)));
            row->setValue(Format::kib(apps[i].memKiB), i == 0 ? t->accent() : t->cacheColor());
            row->show();
        } else {
            row->hide();
        }
    }
}

void OverviewPage::setCleaning(bool busy)
{
    m_freeButton->setBusy(busy);
    if (busy)
        m_result->setText(tr("Waiting for authorization…"));
}

void OverviewPage::setResult(const QString &text, bool ok)
{
    Q_UNUSED(ok)
    m_result->setText(text);
}
