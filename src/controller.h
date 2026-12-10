// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include "core/processscanner.h"
#include "sisterapp.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

class Settings;
class MemoryMonitor;
class DockIcon;
class Privileged;
class Notifier;
class MainWindow;
class QSystemTrayIcon;
class QMenu;
class QAction;

// Owns the long-lived pieces and wires them together. The main window is created
// lazily, so a session started in the background costs only the tray icon.
class Controller : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.realact.MemoryControl")
public:
    explicit Controller(QObject *parent = nullptr);
    ~Controller() override;

    void start(bool background);

public slots:
    // Exposed on the session bus so a second launch (or a dock click) raises us.
    Q_SCRIPTABLE void Activate();
    void showMainWindow();
    void toggleMainWindow();
    void showOptions();
    void showAbout();
    void freeMemory();
    void autoFreeMemory();
    void quit();

private:
    void onMemoryUpdated();
    void applySettings();
    void updateTray();
    void checkThreshold();
    void quitApp(const AppGroup &app, bool force);
    void openDiskTool(SisterApp::Module m);
    bool handleClose();
    QWidget *dialogParent() const;

    Settings *m_settings;
    MemoryMonitor *m_monitor;
    DockIcon *m_dock;
    Privileged *m_priv;
    Notifier *m_notifier;
    QPointer<MainWindow> m_window;
    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_trayMenu = nullptr;
    QAction *m_trayStatus = nullptr;
    QTimer m_autoTimer;
    bool m_quitting = false;
    bool m_alerted = false;
    int m_aboveCount = 0;
};
