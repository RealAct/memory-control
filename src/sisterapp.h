// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QString>

// Launches the companion disk-cleaning app. It does not exist yet, so the command is
// configurable (Options > Disk cleanup app) and a missing app is reported, not fatal.
// Contract: <program> --module=<junk|large-files|duplicates|leftovers|overview>
namespace SisterApp {
enum class Module { Overview, Junk, LargeFiles, Duplicates, Leftovers };
enum class Result { Launched, NotInstalled, Failed };

QString moduleArgument(Module m);
// Resolves the configured command to an absolute executable path, or empty.
QString resolve(const QString &command);
Result launch(const QString &command, Module m);
}
