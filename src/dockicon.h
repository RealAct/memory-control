// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QIcon>
#include <QObject>
#include <QPointer>
#include <QWidget>

class LauncherIcon;

// Draws the app's dock icon: the plain brand icon, or a live gauge of RAM usage.
// The live icon goes out two ways, so it shows on as many docks as possible:
//  * as the window icon (_NET_WM_ICON), which docks that draw window icons pick up;
//  * as a progress value on the Unity LauncherEntry D-Bus API, which Plank,
//    Dash to Dock, KDE's task manager and others draw on the launcher;
//  * on Deepin, whose dock only draws the .desktop file's icon, through
//    LauncherIcon (see launchericon.h).
class DockIcon : public QObject
{
    Q_OBJECT
public:
    explicit DockIcon(QObject *parent = nullptr);

    static QIcon plainIcon();
    static QPixmap renderDynamic(double usedFraction, int size, bool dark);

    void setWindow(QWidget *w);
    void setDynamic(bool dynamic);
    void update(double usedFraction);

private:
    void apply();
    void sendLauncherEntry();

    QPointer<QWidget> m_window;
    LauncherIcon *m_launcher = nullptr;
    bool m_dynamic = true;
    int m_lastPercent = -1;
    double m_fraction = 0;
};
