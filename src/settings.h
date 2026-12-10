// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QSettings>

// Typed wrapper around the user's settings (~/.config/memory-control/memory-control.conf).
class Settings : public QObject
{
    Q_OBJECT
public:
    enum class DockIcon { Dynamic, Plain };
    enum class CloseAction { MinimizeToDock, HideToTray };
    enum class CleanLevel { PageCache = 1, PageCacheAndSlab = 3 };

    explicit Settings(QObject *parent = nullptr);

    DockIcon dockIcon() const;
    void setDockIcon(DockIcon v);
    CloseAction closeAction() const;
    void setCloseAction(CloseAction v);
    bool showTrayIcon() const;
    void setShowTrayIcon(bool v);
    int refreshSeconds() const; // 1..10
    void setRefreshSeconds(int v);
    bool notifyHighUsage() const;
    void setNotifyHighUsage(bool v);
    int highUsagePercent() const; // 50..98
    void setHighUsagePercent(int v);
    CleanLevel cleanLevel() const;
    void setCleanLevel(CleanLevel v);
    QString sisterAppCommand() const; // program name or absolute path, no arguments
    void setSisterAppCommand(const QString &v);

    static QString defaultSisterApp();

signals:
    void changed();

private:
    QSettings m_s;
};
