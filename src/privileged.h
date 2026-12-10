// SPDX-License-Identifier: GPL-3.0-or-later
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
    void freeMemory(int level);

signals:
    void started();
    // freedKiB is how much MemFree grew; message is empty on success.
    void finished(bool ok, qint64 freedKiB, const QString &message);

private:
    QPointer<QProcess> m_proc;
    quint64 m_freeBefore = 0;
};
