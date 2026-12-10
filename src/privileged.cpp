// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "privileged.h"
#include "config.h"
#include "core/meminfo.h"

#include <QFileInfo>

namespace {
const char *kPkexec = "/usr/bin/pkexec";
}

Privileged::Privileged(QObject *parent)
    : QObject(parent)
{
}

bool Privileged::isAvailable() const
{
    return QFileInfo(QString::fromLatin1(kPkexec)).isExecutable()
           && QFileInfo(QStringLiteral(MC_HELPER_PATH)).isExecutable();
}

void Privileged::freeMemory(int level, bool automatic)
{
    if (m_proc)
        return;
    if (level != 1 && level != 3)
        level = 1;
    if (!isAvailable()) {
        emit finished(false, 0, tr("The privileged helper is not installed (%1).").arg(QStringLiteral(MC_HELPER_PATH)),
                      automatic, false);
        return;
    }
    m_freeBefore = readMemInfo().free;
    m_automatic = automatic;
    m_proc = new QProcess(this);
    m_proc->setProcessChannelMode(QProcess::SeparateChannels);
    m_proc->setProgram(QString::fromLatin1(kPkexec));
    m_proc->setArguments({QStringLiteral("--disable-internal-agent"), QStringLiteral(MC_HELPER_PATH),
                          automatic ? QStringLiteral("auto-free-memory") : QStringLiteral("free-memory"),
                          QString::number(level)});
    connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus status) {
        const QString err = QString::fromUtf8(m_proc->readAllStandardError()).trimmed();
        m_proc->deleteLater();
        m_proc = nullptr;
        const quint64 after = readMemInfo().free;
        const qint64 freed = after > m_freeBefore ? qint64(after - m_freeBefore) : 0;
        if (status == QProcess::NormalExit && code == 0)
            emit finished(true, freed, QString(), m_automatic, false);
        else if (code == 126 || code == 127)
            emit finished(false, 0, tr("Authorization was cancelled or denied."), m_automatic, true);
        else
            emit finished(false, 0, err.isEmpty() ? tr("The helper failed (exit code %1).").arg(code) : err,
                          m_automatic, false);
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || !m_proc)
            return;
        m_proc->deleteLater();
        m_proc = nullptr;
        emit finished(false, 0, tr("Could not start pkexec."), m_automatic, false);
    });
    emit started();
    m_proc->start(QIODevice::ReadOnly);
}
