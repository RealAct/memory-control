// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include "sisterapp.h"
#include <QPointer>
#include <QWidget>

class QVBoxLayout;
class QLabel;
class Card;

// Disk usage at a glance, plus entry points into the companion cleanup app.
class DiskPage : public QWidget
{
    Q_OBJECT
public:
    explicit DiskPage(QWidget *parent = nullptr);
    void refresh(); // re-reads volumes; called when the page is shown
    void setSisterAppInstalled(bool installed, const QString &command);

signals:
    void toolRequested(SisterApp::Module module);

private:
    QVBoxLayout *m_volumes;
    QPointer<QWidget> m_volumesHost;
    Card *m_banner;
    QLabel *m_bannerText;
};
