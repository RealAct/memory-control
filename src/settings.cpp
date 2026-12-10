// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_s(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("memory-control"), QStringLiteral("memory-control"))
{
}

QString Settings::defaultSisterApp() { return QStringLiteral("disk-control"); }

Settings::DockIcon Settings::dockIcon() const
{
    return m_s.value(QStringLiteral("dock/icon"), QStringLiteral("dynamic")).toString() == QLatin1String("plain")
               ? DockIcon::Plain : DockIcon::Dynamic;
}
void Settings::setDockIcon(DockIcon v)
{
    m_s.setValue(QStringLiteral("dock/icon"), v == DockIcon::Plain ? QStringLiteral("plain") : QStringLiteral("dynamic"));
    emit changed();
}

Settings::CloseAction Settings::closeAction() const
{
    return m_s.value(QStringLiteral("window/close"), QStringLiteral("dock")).toString() == QLatin1String("tray")
               ? CloseAction::HideToTray : CloseAction::MinimizeToDock;
}
void Settings::setCloseAction(CloseAction v)
{
    m_s.setValue(QStringLiteral("window/close"), v == CloseAction::HideToTray ? QStringLiteral("tray") : QStringLiteral("dock"));
    emit changed();
}

bool Settings::showTrayIcon() const { return m_s.value(QStringLiteral("tray/show"), true).toBool(); }
void Settings::setShowTrayIcon(bool v) { m_s.setValue(QStringLiteral("tray/show"), v); emit changed(); }

int Settings::refreshSeconds() const { return qBound(1, m_s.value(QStringLiteral("monitor/interval"), 2).toInt(), 10); }
void Settings::setRefreshSeconds(int v) { m_s.setValue(QStringLiteral("monitor/interval"), qBound(1, v, 10)); emit changed(); }

bool Settings::notifyHighUsage() const { return m_s.value(QStringLiteral("alerts/enabled"), true).toBool(); }
void Settings::setNotifyHighUsage(bool v) { m_s.setValue(QStringLiteral("alerts/enabled"), v); emit changed(); }

int Settings::highUsagePercent() const { return qBound(50, m_s.value(QStringLiteral("alerts/threshold"), 85).toInt(), 98); }
void Settings::setHighUsagePercent(int v) { m_s.setValue(QStringLiteral("alerts/threshold"), qBound(50, v, 98)); emit changed(); }

Settings::CleanLevel Settings::cleanLevel() const
{
    return m_s.value(QStringLiteral("clean/level"), 1).toInt() == 3 ? CleanLevel::PageCacheAndSlab : CleanLevel::PageCache;
}
void Settings::setCleanLevel(CleanLevel v) { m_s.setValue(QStringLiteral("clean/level"), int(v)); emit changed(); }

QString Settings::sisterAppCommand() const
{
    const QString v = m_s.value(QStringLiteral("disk/app"), defaultSisterApp()).toString().trimmed();
    return v.isEmpty() ? defaultSisterApp() : v;
}
void Settings::setSisterAppCommand(const QString &v) { m_s.setValue(QStringLiteral("disk/app"), v.trimmed()); emit changed(); }
