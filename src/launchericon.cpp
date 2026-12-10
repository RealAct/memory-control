// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
// Memory Control: Created by Eli Linares for https://deepinenespañol.org/ - https://realact.net
#include "launchericon.h"
#include "config.h"
#include "credits.h"
#include "dockicon.h"
#include "theme.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageWriter>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QStandardPaths>

// Turn on with QT_LOGGING_RULES="memorycontrol.dock.debug=true".
Q_LOGGING_CATEGORY(lcDock, "memorycontrol.dock", QtWarningMsg)

namespace {
const char kMarker[] = "X-MemoryControl-LiveIcon=true";
const int kThrottleMs = 15 * 1000; // at most one rewrite every 15 s
const int kIconSize = 256;         // sharp on HiDPI docks
const char kIconVersion[] = "v1";  // bump when the gauge's look changes
} // namespace

LauncherIcon::LauncherIcon(QObject *parent)
    : QObject(parent)
{
    m_throttle.setSingleShot(true);
    m_throttle.setInterval(kThrottleMs);
    m_throttle.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_throttle, &QTimer::timeout, this, &LauncherIcon::flush);
}

LauncherIcon::~LauncherIcon()
{
    // Back to the packaged launcher (and its plain icon) once we are gone.
    if (m_written >= 0)
        remove();
}

bool LauncherIcon::wanted()
{
    const QByteArray de = qgetenv("XDG_CURRENT_DESKTOP").toLower();
    return de.contains("deepin") || de.split(':').contains("dde");
}

void LauncherIcon::setEnabled(bool enabled)
{
    if (enabled == m_enabled && !m_firstCall)
        return;
    m_firstCall = false;
    m_enabled = enabled;
    if (!enabled) {
        m_throttle.stop();
        m_pending = -1;
        m_written = -1;
        remove(); // also clears a copy left behind by a crash
    } else if (m_pending >= 0) {
        flush();
    }
}

void LauncherIcon::setPercent(int percent)
{
    m_pending = qBound(0, percent, 100);
    if (!m_enabled || m_throttle.isActive())
        return; // the running throttle picks the latest value up when it fires
    flush();
}

void LauncherIcon::flush()
{
    if (!m_enabled || m_pending < 0 || m_pending == m_written)
        return;
    if (write(m_pending)) {
        m_written = m_pending;
        reloadApplications();
    }
    m_throttle.start();
}

QString LauncherIcon::overridePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/applications/" MC_APP_ID ".desktop");
}

QString LauncherIcon::systemDesktopFile() const
{
    const QString own = QFileInfo(overridePath()).absoluteFilePath();
    const QStringList all = QStandardPaths::locateAll(QStandardPaths::ApplicationsLocation,
                                                      QStringLiteral(MC_APP_ID ".desktop"));
    for (const QString &f : all) {
        if (QFileInfo(f).absoluteFilePath() != own)
            return f;
    }
    return {};
}

QString LauncherIcon::iconFor(int percent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
                        + QStringLiteral("/memory-control/dock-icons");
    const QString path = dir + QStringLiteral("/live-%1-%2.png").arg(QLatin1String(kIconVersion)).arg(percent);
    if (QFileInfo::exists(path))
        return path;
    if (!QDir().mkpath(dir))
        return {};
    QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    QImageWriter w(&f, "png");
    w.setText(QStringLiteral("Author"), QStringLiteral("Eli Linares"));
    w.setText(QStringLiteral("Copyright"), QString::fromUtf8(MC_CREDITS_LINE));
    if (!w.write(DockIcon::renderDynamic(percent / 100.0, kIconSize, Theme::instance()->isDark()).toImage()) || !f.commit())
        return {};
    return path;
}

bool LauncherIcon::write(int percent)
{
    const QString target = overridePath();
    QFile existing(target);
    if (existing.exists()) {
        // Never overwrite a launcher the user customised themselves.
        if (!existing.open(QIODevice::ReadOnly) || !existing.readAll().contains(kMarker)) {
            qCDebug(lcDock) << "leaving the user's own" << target << "alone";
            m_enabled = false;
            return false;
        }
        existing.close();
    }

    const QString source = systemDesktopFile();
    QFile in(source);
    if (source.isEmpty() || !in.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCDebug(lcDock) << "no installed desktop file to base the live launcher on";
        return false;
    }
    const QString icon = iconFor(percent);
    if (icon.isEmpty())
        return false;

    QByteArray out = "# Memory Control: Created by Eli Linares for https://deepinenespañol.org/ - https://realact.net\n"
                     "# Written by Memory Control to show live RAM usage on the dock. It is removed\n"
                     "# when the app quits or the live dock icon is turned off in Options.\n";
    bool inMain = false;
    bool hasTryExec = false;
    QByteArray exec;
    const QList<QByteArray> lines = in.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("TryExec="))
            hasTryExec = true;
        if (line.startsWith("Exec=") && exec.isEmpty())
            exec = line.mid(5).split(' ').value(0);
    }
    for (const QByteArray &line : lines) {
        if (line.startsWith('#'))
            continue;
        if (line.startsWith('[')) {
            inMain = line.trimmed() == "[Desktop Entry]";
            out += line + '\n';
            if (inMain) {
                out += QByteArray(kMarker) + '\n';
                // Hide this copy if the app is uninstalled while it is still here.
                if (!hasTryExec && !exec.isEmpty())
                    out += "TryExec=" + exec + '\n';
            }
            continue;
        }
        if (inMain && line.startsWith("Icon="))
            out += "Icon=" + QFile::encodeName(icon) + '\n';
        else if (!line.isEmpty())
            out += line + '\n';
    }

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly) || f.write(out) != out.size() || !f.commit()) {
        qCDebug(lcDock) << "could not write" << target;
        return false;
    }
    qCDebug(lcDock) << "launcher icon set to" << icon;
    return true;
}

void LauncherIcon::remove()
{
    QFile f(overridePath());
    if (f.open(QIODevice::ReadOnly) && f.readAll().contains(kMarker)) {
        f.close();
        f.remove();
        qCDebug(lcDock) << "live launcher removed";
        reloadApplications();
    }
}

void LauncherIcon::reloadApplications()
{
    // Deepin's application manager serves the dock its launcher icons; ask it to
    // re-read the .desktop files so the new Icon= shows. Fire and forget.
    static const QString service = QStringLiteral("org.desktopspec.ApplicationManager1");
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.interface() || !bus.interface()->isServiceRegistered(service))
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(service, QStringLiteral("/org/desktopspec/ApplicationManager1"),
                                                      service, QStringLiteral("ReloadApplications"));
    msg.setAutoStartService(false);
    bus.send(msg);
}
