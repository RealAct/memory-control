// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QString>

namespace Format {
// Human-readable size from KiB, e.g. "9.8 GB" (binary units, as desktop tools show them).
QString kib(quint64 kib, int precision = 1);
QString percent(double fraction);
}
