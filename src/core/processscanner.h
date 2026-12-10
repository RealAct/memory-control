// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QHash>
#include <QString>
#include <QVector>
#include <sys/types.h>

struct ProcessInfo
{
    pid_t pid = 0;
    uid_t uid = 0;
    quint64 startTime = 0; // clock ticks since boot; guards against PID reuse
    quint64 privateKiB = 0; // RssAnon + RssShmem: memory this process alone keeps resident
    QString name;          // kernel comm
    QString exe;           // basename of argv[0]
};

struct AppGroup
{
    QString key;      // grouping key (executable name)
    QString title;    // human name (from a .desktop file when known)
    QString iconName; // freedesktop icon name, may be empty
    quint64 memKiB = 0;
    bool ownedByUser = true; // every process belongs to the current user
    QVector<ProcessInfo> processes;
};

// Maps executable names to the Name= and Icon= of installed .desktop files.
class DesktopIndex
{
public:
    struct Entry { QString name; QString icon; };
    void build(); // scans XDG application dirs once; cheap enough to call lazily
    bool isBuilt() const { return m_built; }
    Entry lookup(const QString &exe) const { return m_map.value(exe); }
    static Entry parseDesktopFile(const QByteArray &text, const QString &locale, QString *execName);

private:
    bool m_built = false;
    QHash<QString, Entry> m_map;
};

namespace ProcessScanner {
// Parses /proc/<pid>/status and /proc/<pid>/stat contents. Exposed for tests.
bool parseStatus(const QByteArray &status, ProcessInfo *out);
bool parseStatStartTime(const QByteArray &stat, quint64 *startTime);

// Lists user-space processes with their private resident memory.
QVector<ProcessInfo> scan(const QString &procRoot = QStringLiteral("/proc"));

// Groups processes into apps, biggest first.
QVector<AppGroup> group(const QVector<ProcessInfo> &procs, const DesktopIndex *index, uid_t me);

enum class SignalResult { Ok, NotOwner, Gone, Failed };
// Sends SIGTERM/SIGKILL to a process of the current user only, after checking that
// the PID still names the same process (uid and start time) through a pidfd.
SignalResult sendSignal(const ProcessInfo &p, int sig);
}
