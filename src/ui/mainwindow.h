// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <functional>

#ifdef MC_WITH_DTK
#include <DMainWindow>
using MainWindowBase = Dtk::Widget::DMainWindow;
#else
#include <QMainWindow>
using MainWindowBase = QMainWindow;
#endif

class MemoryMonitor;
class OverviewPage;
class AppsPage;
class DiskPage;
class QStackedWidget;
class SidebarButton;

class MainWindow : public MainWindowBase
{
    Q_OBJECT
public:
    enum Page { Overview, Apps, Disk };

    explicit MainWindow(MemoryMonitor *monitor, QWidget *parent = nullptr);

    OverviewPage *overview() const { return m_overview; }
    AppsPage *apps() const { return m_apps; }
    DiskPage *disk() const { return m_disk; }
    void showPage(Page p);
    // Decides what closing the window means (minimize, hide, or really close).
    void setCloseHandler(std::function<bool()> handler) { m_closeHandler = std::move(handler); }

signals:
    void visibilityChanged(bool visible);
    void optionsRequested();
    void aboutRequested();

protected:
    void closeEvent(QCloseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    QStackedWidget *m_stack;
    OverviewPage *m_overview;
    AppsPage *m_apps;
    DiskPage *m_disk;
    SidebarButton *m_nav[3];
    std::function<bool()> m_closeHandler;
};
