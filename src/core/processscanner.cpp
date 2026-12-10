// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "processscanner.h"
#include "meminfo.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <algorithm>

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef SYS_pidfd_open
#define SYS_pidfd_open 434
#endif
#ifndef SYS_pidfd_send_signal
#define SYS_pidfd_send_signal 424
#endif

namespace {
quint64 kibField(const QByteArray &value)
{
    const QByteArray v = value.trimmed();
    const int sp = v.indexOf(' ');
    return (sp < 0 ? v : v.left(sp)).toULongLong();
}
} // namespace

bool ProcessScanner::parseStatus(const QByteArray &status, ProcessInfo *out)
{
    bool haveUid = false, haveRss = false;
    quint64 anon = 0, shmem = 0;
    for (const QByteArray &line : status.split('\n')) {
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        const QByteArray key = line.left(colon);
        const QByteArray val = line.mid(colon + 1);
        if (key == "Name") {
            out->name = QString::fromUtf8(val.trimmed());
        } else if (key == "Uid") {
            // real, effective, saved, fs: use the real uid
            const QList<QByteArray> parts = val.simplified().split(' ');
            if (!parts.isEmpty()) {
                bool ok = false;
                out->uid = uid_t(parts.first().toUInt(&ok));
                haveUid = ok;
            }
        } else if (key == "RssAnon") {
            anon = kibField(val);
            haveRss = true;
        } else if (key == "RssShmem") {
            shmem = kibField(val);
        }
    }
    out->privateKiB = anon + shmem;
    return haveUid && haveRss; // kernel threads have no Rss* lines
}

bool ProcessScanner::parseStatStartTime(const QByteArray &stat, quint64 *startTime)
{
    // comm may contain spaces and parentheses: fields resume after the LAST ')'.
    const int close = stat.lastIndexOf(')');
    if (close < 0)
        return false;
    const QList<QByteArray> f = stat.mid(close + 2).split(' ');
    // After comm: state(3) ... starttime is field 22, i.e. index 22-3 = 19 here.
    if (f.size() <= 19)
        return false;
    bool ok = false;
    *startTime = f.at(19).toULongLong(&ok);
    return ok;
}

QVector<ProcessInfo> ProcessScanner::scan(const QString &procRoot)
{
    QVector<ProcessInfo> out;
    const QDir root(procRoot);
    const QStringList entries = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    out.reserve(entries.size());
    for (const QString &e : entries) {
        bool ok = false;
        const int pid = e.toInt(&ok);
        if (!ok || pid <= 0)
            continue;
        const QString base = procRoot + QLatin1Char('/') + e;
        ProcessInfo p;
        p.pid = pid;
        if (!parseStatus(readProcFile(base + QStringLiteral("/status")), &p))
            continue;
        if (!parseStatStartTime(readProcFile(base + QStringLiteral("/stat"), 4096), &p.startTime))
            continue;
        const QByteArray cmd = readProcFile(base + QStringLiteral("/cmdline"), 4096);
        const QByteArray argv0 = cmd.left(cmd.indexOf('\0'));
        QString exe = QFileInfo(QString::fromUtf8(argv0)).fileName();
        // Some processes rewrite argv[0] to a descriptive string ("sshd: user@pts/0")
        if (exe.isEmpty() || exe.contains(QLatin1Char(' ')) || exe.contains(QLatin1Char(':')))
            exe = p.name;
        p.exe = exe;
        out.append(p);
    }
    return out;
}

QVector<AppGroup> ProcessScanner::group(const QVector<ProcessInfo> &procs, const DesktopIndex *index, uid_t me)
{
    QHash<QString, AppGroup> groups;
    for (const ProcessInfo &p : procs) {
        AppGroup &g = groups[p.exe];
        if (g.key.isEmpty()) {
            g.key = p.exe;
            const DesktopIndex::Entry e = index ? index->lookup(p.exe) : DesktopIndex::Entry{};
            g.title = e.name.isEmpty() ? p.exe : e.name;
            g.iconName = e.icon;
        }
        g.memKiB += p.privateKiB;
        g.ownedByUser = g.ownedByUser && p.uid == me;
        g.processes.append(p);
    }
    QVector<AppGroup> out;
    out.reserve(groups.size());
    for (auto it = groups.begin(); it != groups.end(); ++it)
        out.append(std::move(it.value()));
    std::sort(out.begin(), out.end(), [](const AppGroup &a, const AppGroup &b) { return a.memKiB > b.memKiB; });
    return out;
}

ProcessScanner::SignalResult ProcessScanner::sendSignal(const ProcessInfo &p, int sig)
{
    if (sig != SIGTERM && sig != SIGKILL)
        return SignalResult::Failed;
    if (p.pid <= 1 || p.pid == getpid() || p.uid != getuid())
        return SignalResult::NotOwner;

    // Pin the process first, then verify its identity, so a recycled PID can never be hit.
    const int pidfd = int(syscall(SYS_pidfd_open, p.pid, 0));
    const QString base = QStringLiteral("/proc/%1").arg(p.pid);
    ProcessInfo now;
    quint64 start = 0;
    const bool same = parseStatus(readProcFile(base + QStringLiteral("/status")), &now)
                      && parseStatStartTime(readProcFile(base + QStringLiteral("/stat"), 4096), &start)
                      && now.uid == getuid() && start == p.startTime;
    if (!same) {
        if (pidfd >= 0)
            close(pidfd);
        return SignalResult::Gone;
    }
    int rc;
    if (pidfd >= 0) {
        rc = int(syscall(SYS_pidfd_send_signal, pidfd, sig, nullptr, 0));
        close(pidfd);
    } else {
        rc = ::kill(p.pid, sig); // kernels older than 5.3
    }
    if (rc == 0)
        return SignalResult::Ok;
    return errno == ESRCH ? SignalResult::Gone : SignalResult::Failed;
}

// ---- DesktopIndex ----------------------------------------------------------

DesktopIndex::Entry DesktopIndex::parseDesktopFile(const QByteArray &text, const QString &locale, QString *execName)
{
    Entry e;
    QString localName, shortLocaleName;
    const QString shortLocale = locale.section(QLatin1Char('_'), 0, 0);
    bool inMain = false, hidden = false;
    for (const QByteArray &raw : text.split('\n')) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith('[')) {
            inMain = (line == "[Desktop Entry]");
            continue;
        }
        if (!inMain)
            continue;
        const int eq = line.indexOf('=');
        if (eq <= 0)
            continue;
        const QString key = QString::fromUtf8(line.left(eq)).trimmed();
        const QString val = QString::fromUtf8(line.mid(eq + 1)).trimmed();
        if (key == QLatin1String("Name")) e.name = val;
        else if (key == QStringLiteral("Name[%1]").arg(locale)) localName = val;
        else if (key == QStringLiteral("Name[%1]").arg(shortLocale)) shortLocaleName = val;
        else if (key == QLatin1String("Icon")) e.icon = val;
        else if (key == QLatin1String("NoDisplay") || key == QLatin1String("Hidden")) hidden = hidden || val == QLatin1String("true");
        else if (key == QLatin1String("Exec") && execName) {
            // First token that is not an env assignment or a known wrapper.
            for (const QString &tok : val.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                QString t = tok;
                t.remove(QLatin1Char('"'));
                if (t.contains(QLatin1Char('=')) || t == QLatin1String("env") || t.startsWith(QLatin1Char('%')))
                    continue;
                *execName = QFileInfo(t).fileName();
                break;
            }
        }
    }
    if (!localName.isEmpty()) e.name = localName;
    else if (!shortLocaleName.isEmpty()) e.name = shortLocaleName;
    if (hidden && execName)
        execName->clear();
    return e;
}

void DesktopIndex::build()
{
    m_map.clear();
    const QString locale = QLocale().name();
    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    // Earlier dirs (user) take precedence over later ones (system).
    for (auto d = dirs.crbegin(); d != dirs.crend(); ++d) {
        QDirIterator it(*d, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            QString exec;
            const Entry e = parseDesktopFile(readProcFile(path, 256 * 1024), locale, &exec);
            if (!exec.isEmpty() && !e.name.isEmpty())
                m_map.insert(exec, e);
        }
    }
    m_built = true;
}
