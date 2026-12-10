// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#pragma once
#include "core/processscanner.h"
#include <QVector>
#include <QWidget>

class MemoryMonitor;
class QLineEdit;
class QCheckBox;
class QVBoxLayout;
class QLabel;
class AppRow;

class AppsPage : public QWidget
{
    Q_OBJECT
public:
    explicit AppsPage(MemoryMonitor *monitor, QWidget *parent = nullptr);

signals:
    void quitRequested(const AppGroup &app, bool force);

private:
    void refresh();

    MemoryMonitor *m_monitor;
    QLineEdit *m_search;
    QCheckBox *m_mineOnly;
    QVBoxLayout *m_list;
    QLabel *m_summary;
    QVector<AppRow *> m_rows;
};

// One app in the list. Rows are reused between refreshes.
class AppRow : public QWidget
{
    Q_OBJECT
public:
    explicit AppRow(QWidget *parent = nullptr);
    void setApp(const AppGroup &app, double fractionOfTotal);
    const AppGroup &app() const { return m_app; }
    QSize sizeHint() const override { return {400, 52}; }

signals:
    void quitRequested(const AppGroup &app, bool force);

protected:
    void paintEvent(QPaintEvent *) override;
    bool event(QEvent *e) override;

private:
    AppGroup m_app;
    double m_fraction = 0;
    bool m_hover = false;
    class QWidget *m_buttons;
};
