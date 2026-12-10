// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "sisterapp.h"

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

QString SisterApp::moduleArgument(Module m)
{
    switch (m) {
    case Module::Junk: return QStringLiteral("--module=junk");
    case Module::LargeFiles: return QStringLiteral("--module=large-files");
    case Module::Duplicates: return QStringLiteral("--module=duplicates");
    case Module::Leftovers: return QStringLiteral("--module=leftovers");
    case Module::Overview: break;
    }
    return QStringLiteral("--module=overview");
}

QString SisterApp::resolve(const QString &command)
{
    const QString c = command.trimmed();
    if (c.isEmpty())
        return {};
    if (c.startsWith(QLatin1Char('/'))) {
        const QFileInfo fi(c);
        // Only a regular, executable file, never a directory or a dangling path.
        return (fi.isFile() && fi.isExecutable()) ? fi.canonicalFilePath() : QString();
    }
    // A bare program name: no paths, spaces or shell metacharacters.
    static const QRegularExpression safeName(QStringLiteral("^[A-Za-z0-9._+-]+$"));
    if (!safeName.match(c).hasMatch())
        return {};
    return QStandardPaths::findExecutable(c);
}

SisterApp::Result SisterApp::launch(const QString &command, Module m)
{
    const QString program = resolve(command);
    if (program.isEmpty())
        return Result::NotInstalled;
    // argv list, no shell: the module argument cannot be reinterpreted.
    return QProcess::startDetached(program, {moduleArgument(m)}) ? Result::Launched : Result::Failed;
}
