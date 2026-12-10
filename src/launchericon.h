// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
// Memory Control: Created by Eli Linares for https://deepinenespañol.org/ - https://realact.net
#pragma once
#include <QObject>
#include <QString>
#include <QTimer>

// Shows the live RAM gauge as the launcher icon on docks that only ever draw the
// icon named in the app's .desktop file, such as Deepin's dock.
//
// It writes a per-user copy of the app's .desktop file in
// ~/.local/share/applications whose Icon= points at a pre-drawn gauge image in
// ~/.cache/memory-control, and asks Deepin's application manager to reload it.
// The copy is marked as ours, never replaces a copy the user made, carries
// TryExec so it disappears with the app, and is removed when the live icon is
// turned off or the app quits. Writes are rate-limited.
class LauncherIcon : public QObject
{
    Q_OBJECT
public:
    explicit LauncherIcon(QObject *parent = nullptr);
    ~LauncherIcon() override;

    // Whether this desktop needs it (Deepin / DDE).
    static bool wanted();

    void setEnabled(bool enabled);
    void setPercent(int percent);

private:
    void flush();
    bool write(int percent);
    void remove();
    void reloadApplications();
    QString overridePath() const;
    QString systemDesktopFile() const;
    QString iconFor(int percent);

    bool m_enabled = false;
    bool m_firstCall = true;
    int m_pending = -1;
    int m_written = -1;
    QTimer m_throttle;
};
