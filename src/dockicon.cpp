// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "dockicon.h"
#include "config.h"
#include "launchericon.h"
#include "theme.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

DockIcon::DockIcon(QObject *parent)
    : QObject(parent)
{
    if (LauncherIcon::wanted())
        m_launcher = new LauncherIcon(this);
}

QIcon DockIcon::plainIcon()
{
    static const QIcon icon = QIcon::fromTheme(QStringLiteral(MC_APP_ID), QIcon(QStringLiteral(":/icons/memory-control.svg")));
    return icon;
}

QPixmap DockIcon::renderDynamic(double f, int size, bool dark)
{
    Q_UNUSED(dark)
    f = qBound(0.0, f, 1.0);
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    // Tile: same shape and gradient family as the brand icon, warming up under load.
    const qreal m = size * 0.06;
    const QRectF tile(m, m, size - 2 * m, size - 2 * m);
    QColor top(0x2F, 0x9B, 0xFF), bottom(0x00, 0x5B, 0xEA);
    if (f >= 0.9) { top = QColor(0xFF, 0x6B, 0x5E); bottom = QColor(0xE0, 0x24, 0x24); }
    else if (f >= 0.75) { top = QColor(0xFF, 0xB8, 0x3D); bottom = QColor(0xF0, 0x7A, 0x00); }
    QLinearGradient g(tile.topLeft(), tile.bottomRight());
    g.setColorAt(0, top);
    g.setColorAt(1, bottom);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(tile, size * 0.22, size * 0.22);

    // Gauge ring.
    const qreal pen = size * 0.085;
    const QRectF ring = tile.adjusted(size * 0.15, size * 0.15, -size * 0.15, -size * 0.15);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 70), pen, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ring, 0, 360 * 16);
    p.setPen(QPen(Qt::white, pen, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ring, 90 * 16, -int(f * 360 * 16));

    // Percentage.
    QFont font = QApplication::font();
    font.setBold(true);
    font.setPixelSize(int(size * 0.24));
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(ring, Qt::AlignCenter, QString::number(qRound(f * 100)));
    return pm;
}

void DockIcon::setWindow(QWidget *w)
{
    m_window = w;
    apply();
}

void DockIcon::setDynamic(bool dynamic)
{
    m_dynamic = dynamic;
    m_lastPercent = -1;
    if (m_launcher)
        m_launcher->setEnabled(dynamic);
    apply();
    sendLauncherEntry();
}

void DockIcon::update(double usedFraction)
{
    m_fraction = usedFraction;
    const int pct = qRound(usedFraction * 100);
    if (pct == m_lastPercent)
        return; // nothing visible changed: skip the repaint and the X/D-Bus round trips
    m_lastPercent = pct;
    if (m_launcher)
        m_launcher->setPercent(pct);
    apply();
    sendLauncherEntry();
}

void DockIcon::apply()
{
    QIcon icon;
    if (m_dynamic) {
        for (int s : {32, 64, 128})
            icon.addPixmap(renderDynamic(m_fraction, s, Theme::instance()->isDark()));
    } else {
        icon = plainIcon();
    }
    if (m_window)
        m_window->setWindowIcon(icon);
}

void DockIcon::sendLauncherEntry()
{
    QDBusMessage msg = QDBusMessage::createSignal(QStringLiteral("/io/github/realact/MemoryControl/launcher"),
                                                  QStringLiteral("com.canonical.Unity.LauncherEntry"),
                                                  QStringLiteral("Update"));
    QVariantMap props;
    props.insert(QStringLiteral("progress"), m_fraction);
    props.insert(QStringLiteral("progress-visible"), m_dynamic);
    msg << QStringLiteral("application://" MC_APP_ID ".desktop") << props;
    QDBusConnection::sessionBus().send(msg);
}
