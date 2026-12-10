// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "controller.h"
#include "core/format.h"
#include "dockicon.h"
#include "memorymonitor.h"
#include "notifier.h"
#include "privileged.h"
#include "settings.h"
#include "ui/aboutdialog.h"
#include "ui/appspage.h"
#include "ui/diskpage.h"
#include "ui/mainwindow.h"
#include "ui/optionsdialog.h"
#include "ui/overviewpage.h"

#include <QApplication>
#include <QMenu>
#include <QMessageBox>
#include <QSystemTrayIcon>

#include <csignal>

Controller::Controller(QObject *parent)
    : QObject(parent)
    , m_settings(new Settings(this))
    , m_monitor(new MemoryMonitor(this))
    , m_dock(new DockIcon(this))
    , m_priv(new Privileged(this))
    , m_notifier(new Notifier(this))
{
    connect(m_monitor, &MemoryMonitor::updated, this, &Controller::onMemoryUpdated);
    connect(m_settings, &Settings::changed, this, &Controller::applySettings);
    connect(m_notifier, &Notifier::freeMemoryRequested, this, &Controller::freeMemory);
    connect(m_notifier, &Notifier::openRequested, this, &Controller::showMainWindow);

    connect(m_priv, &Privileged::started, this, [this] {
        if (m_window)
            m_window->overview()->setCleaning(true);
    });
    m_autoTimer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_autoTimer, &QTimer::timeout, this, &Controller::autoFreeMemory);

    connect(m_priv, &Privileged::finished, this,
            [this](bool ok, qint64 freed, const QString &msg, bool automatic, bool denied) {
        const QString text = ok ? tr("Done. %1 of memory was released.").arg(Format::kib(quint64(freed))) : msg;
        if (m_window) {
            m_window->overview()->setCleaning(false);
            m_window->overview()->setResult(automatic && ok ? tr("Freed automatically. %1 of memory was released.")
                                                                  .arg(Format::kib(quint64(freed)))
                                                            : text, ok);
        }
        if (automatic) {
            if (ok) {
                if (m_settings->notifyOnFree())
                    m_notifier->notify(tr("Memory freed automatically"),
                                       tr("%1 of memory was released.").arg(Format::kib(quint64(freed))), false);
            } else if (denied) {
                // Not allowed for this account: switch it off rather than fail every few minutes.
                m_settings->setAutoFree(false);
                m_notifier->notify(tr("Automatic memory cleanup turned off"),
                                   tr("Your account is not allowed to free memory automatically. "
                                      "It needs to be an administrator (sudo group)."), false);
            }
        } else if (!m_window || !m_window->isVisible() || m_window->isMinimized()) {
            if (!ok || m_settings->notifyOnFree())
                m_notifier->notify(ok ? tr("Memory freed") : tr("Could not free memory"), text, false);
        }
        m_monitor->refresh();
    });
}

Controller::~Controller()
{
    delete m_window;
}

void Controller::start(bool background)
{
    m_monitor->refresh();
    applySettings();
    if (!background)
        showMainWindow();
    else
        m_monitor->setIdle(true);
}

void Controller::applySettings()
{
    m_monitor->setInterval(m_settings->refreshSeconds());

    // Scheduled cleanup. Restart the countdown only when the schedule itself changed.
    const int autoMs = m_settings->autoFreeMinutes() * 60 * 1000;
    if (!m_settings->autoFree())
        m_autoTimer.stop();
    else if (!m_autoTimer.isActive() || m_autoTimer.interval() != autoMs)
        m_autoTimer.start(autoMs);
    m_dock->setDynamic(m_settings->dockIcon() == Settings::DockIcon::Dynamic);
    m_dock->update(m_monitor->info().usedFraction());

    const bool wantTray = m_settings->showTrayIcon() && QSystemTrayIcon::isSystemTrayAvailable();
    if (wantTray && !m_tray) {
        m_trayMenu = new QMenu;
        m_trayStatus = m_trayMenu->addAction(QString());
        m_trayStatus->setEnabled(false);
        m_trayMenu->addSeparator();
        QAction *open = m_trayMenu->addAction(tr("Open Memory Control"), this, &Controller::showMainWindow);
        QFont f = open->font();
        f.setBold(true);
        open->setFont(f);
        m_trayMenu->addAction(tr("Free Up Memory"), this, &Controller::freeMemory);
        m_trayMenu->addAction(tr("Clean Junk Files…"), this, [this] { openDiskTool(SisterApp::Module::Junk); });
        m_trayMenu->addSeparator();
        m_trayMenu->addAction(tr("Options…"), this, &Controller::showOptions);
        m_trayMenu->addAction(tr("About Memory Control"), this, &Controller::showAbout);
        m_trayMenu->addSeparator();
        m_trayMenu->addAction(tr("Quit"), this, &Controller::quit);

        m_tray = new QSystemTrayIcon(DockIcon::plainIcon(), this);
        m_tray->setContextMenu(m_trayMenu);
        connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick)
                toggleMainWindow();
        });
        m_tray->show();
        updateTray();
    } else if (!wantTray && m_tray) {
        m_tray->hide();
        m_tray->deleteLater();
        m_tray = nullptr;
        m_trayMenu->deleteLater();
        m_trayMenu = nullptr;
        m_trayStatus = nullptr;
    }
    if (m_window)
        m_window->disk()->setSisterAppInstalled(!SisterApp::resolve(m_settings->sisterAppCommand()).isEmpty(),
                                                m_settings->sisterAppCommand());
}

void Controller::onMemoryUpdated()
{
    m_dock->update(m_monitor->info().usedFraction());
    updateTray();
    checkThreshold();
}

void Controller::updateTray()
{
    if (!m_tray)
        return;
    const MemInfo &m = m_monitor->info();
    const QString status = tr("Memory: %1 used (%2 of %3)")
                               .arg(Format::percent(m.usedFraction()), Format::kib(m.used()), Format::kib(m.total));
    m_tray->setToolTip(status);
    if (m_trayStatus)
        m_trayStatus->setText(status);
}

void Controller::checkThreshold()
{
    if (!m_settings->notifyHighUsage())
        return;
    const int pct = qRound(m_monitor->info().usedFraction() * 100);
    const int limit = m_settings->highUsagePercent();
    if (pct >= limit) {
        // Two consecutive samples, so a short spike does not nag.
        if (++m_aboveCount >= 2 && !m_alerted) {
            m_alerted = true;
            m_notifier->notify(tr("Memory is running low"),
                               tr("%1% of your RAM is in use. Close apps you are not using, or free up memory.").arg(pct),
                               m_priv->isAvailable());
        }
    } else {
        m_aboveCount = 0;
        if (pct < limit - 5) // hysteresis before alerting again
            m_alerted = false;
    }
}

void Controller::Activate()
{
    showMainWindow();
}

void Controller::showMainWindow()
{
    if (!m_window) {
        m_window = new MainWindow(m_monitor);
        m_window->setAttribute(Qt::WA_DeleteOnClose, false);
        m_window->setCloseHandler([this] { return handleClose(); });
        m_dock->setWindow(m_window);
        connect(m_window, &MainWindow::visibilityChanged, this, [this](bool visible) {
            m_monitor->setIdle(!visible);
            m_monitor->setProcessScanEnabled(visible);
        });
        connect(m_window, &MainWindow::optionsRequested, this, &Controller::showOptions);
        connect(m_window, &MainWindow::aboutRequested, this, &Controller::showAbout);
        connect(m_window->overview(), &OverviewPage::freeMemoryRequested, this, &Controller::freeMemory);
        connect(m_window->apps(), &AppsPage::quitRequested, this, &Controller::quitApp);
        connect(m_window->disk(), &DiskPage::toolRequested, this, &Controller::openDiskTool);
        applySettings();
    }
    if (m_window->isMinimized())
        m_window->setWindowState(m_window->windowState() & ~Qt::WindowMinimized);
    m_window->show();
    m_window->raise();
    m_window->activateWindow();
}

void Controller::toggleMainWindow()
{
    if (m_window && m_window->isVisible() && !m_window->isMinimized() && m_window->isActiveWindow())
        handleClose();
    else
        showMainWindow();
}

bool Controller::handleClose()
{
    if (m_quitting)
        return true;
    if (m_settings->closeAction() == Settings::CloseAction::HideToTray && m_tray) {
        m_window->hide();
    } else {
        m_window->showMinimized(); // stays in the dock with its live icon
    }
    return false;
}

QWidget *Controller::dialogParent() const
{
    return (m_window && m_window->isVisible() && !m_window->isMinimized()) ? m_window.data() : nullptr;
}

void Controller::showOptions()
{
    static QPointer<OptionsDialog> dlg;
    if (!dlg) {
        dlg = new OptionsDialog(m_settings, dialogParent());
        dlg->setAttribute(Qt::WA_DeleteOnClose);
    }
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void Controller::showAbout()
{
    static QPointer<AboutDialog> dlg;
    if (!dlg) {
        dlg = new AboutDialog(dialogParent());
        dlg->setAttribute(Qt::WA_DeleteOnClose);
    }
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void Controller::freeMemory()
{
    m_priv->freeMemory(int(m_settings->cleanLevel()));
}

void Controller::autoFreeMemory()
{
    if (!m_priv->isBusy())
        m_priv->freeMemory(int(m_settings->cleanLevel()), true);
}

void Controller::quitApp(const AppGroup &app, bool force)
{
    if (force) {
        const auto answer = QMessageBox::warning(
            dialogParent(), tr("Force quit %1?").arg(app.title),
            tr("%1 will stop immediately and any unsaved work in it will be lost.").arg(app.title),
            QMessageBox::Cancel | QMessageBox::Yes, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes)
            return;
    }
    int failed = 0;
    for (const ProcessInfo &p : app.processes) {
        const auto r = ProcessScanner::sendSignal(p, force ? SIGKILL : SIGTERM);
        if (r == ProcessScanner::SignalResult::NotOwner || r == ProcessScanner::SignalResult::Failed)
            ++failed;
    }
    if (failed)
        QMessageBox::information(dialogParent(), tr("Memory Control"),
                                 tr("Some processes of %1 could not be stopped. Only your own apps can be closed here.")
                                     .arg(app.title));
    m_monitor->refreshProcesses();
}

void Controller::openDiskTool(SisterApp::Module m)
{
    const QString cmd = m_settings->sisterAppCommand();
    switch (SisterApp::launch(cmd, m)) {
    case SisterApp::Result::Launched:
        return;
    case SisterApp::Result::NotInstalled:
        QMessageBox::information(dialogParent(), tr("Disk cleanup"),
                                 tr("The disk cleanup app (“%1”) is not installed yet. "
                                    "Once it is, this button will open it. You can change the command in Options.")
                                     .arg(cmd));
        return;
    case SisterApp::Result::Failed:
        QMessageBox::warning(dialogParent(), tr("Disk cleanup"), tr("Could not start “%1”.").arg(cmd));
        return;
    }
}

void Controller::quit()
{
    m_quitting = true;
    qApp->quit();
}
