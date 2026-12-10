// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include <QObject>

// Desktop notifications over org.freedesktop.Notifications (Deepin's dde-osd serves it).
class Notifier : public QObject
{
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr);
    void notify(const QString &summary, const QString &body, bool offerFreeAction);

signals:
    void freeMemoryRequested();
    void openRequested();

private slots:
    void onActionInvoked(uint id, const QString &action);

private:
    uint m_lastId = 0;
};
