// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QDialog>

class Settings;
class QLabel;
class QLineEdit;

// Options apply instantly, as Deepin's own settings do; there is no OK/Cancel.
class OptionsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit OptionsDialog(Settings *settings, QWidget *parent = nullptr);

private:
    void updateSisterStatus();
    Settings *m_settings;
    QLineEdit *m_sister;
    QLabel *m_sisterStatus;
};
