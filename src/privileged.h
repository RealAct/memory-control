// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QObject>
#include <QPointer>
#include <QProcess>

// Runs the privileged helper through pkexec. The helper path is fixed at build time
// and the arguments come from a two-value set; nothing user-supplied reaches root.
class Privileged : public QObject
{
    Q_OBJECT
public:
    explicit Privileged(QObject *parent = nullptr);

    bool isAvailable() const;
    bool isBusy() const { return m_proc != nullptr; }
    // level must be 1 (page cache) or 3 (page cache + dentries/inodes)
    // automatic: the scheduled cleanup, which uses its own polkit action (no prompt).
    void freeMemory(int level, bool automatic = false);

signals:
    void started();
    // freedKiB is how much MemFree grew; message is empty on success.
    // denied is true when polkit refused (not merely an error in the helper).
    void finished(bool ok, qint64 freedKiB, const QString &message, bool automatic, bool denied);

private:
    QPointer<QProcess> m_proc;
    quint64 m_freeBefore = 0;
    bool m_automatic = false;
};
