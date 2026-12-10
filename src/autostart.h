// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// "Launch at login" via the XDG autostart spec (~/.config/autostart).
namespace Autostart {
bool isEnabled();
bool setEnabled(bool on);
}
