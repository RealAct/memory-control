// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "appspage.h"
#include "core/format.h"
#include "memorymonitor.h"
#include "theme.h"
#include "widgets.h"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {
constexpr int MaxRows = 60;

QIcon appIcon(const QString &name)
{
    static QHash<QString, QIcon> cache;
    auto it = cache.constFind(name);
    if (it != cache.constEnd())
        return *it;
    QIcon icon;
    if (name.startsWith(QLatin1Char('/')))
        icon = QIcon(name);
    else if (!name.isEmpty())
        icon = QIcon::fromTheme(name);
    if (icon.isNull())
        icon = QIcon::fromTheme(QStringLiteral("application-x-executable"),
                                QIcon(QStringLiteral(":/icons/app-generic.svg")));
    cache.insert(name, icon);
    return icon;
}
} // namespace

AppsPage::AppsPage(MemoryMonitor *monitor, QWidget *parent)
    : QWidget(parent)
    , m_monitor(monitor)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);

    auto *head = new QHBoxLayout;
    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    titles->addWidget(makeLabel(tr("Apps by memory"), 1.45, true));
    m_summary = makeLabel(QString(), 0.95, false, true);
    titles->addWidget(m_summary);
    head->addLayout(titles);
    head->addStretch();
    m_mineOnly = new QCheckBox(tr("Only my apps"));
    m_mineOnly->setChecked(true);
    head->addWidget(m_mineOnly);
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(200);
    head->addWidget(m_search);
    lay->addLayout(head);

    auto *card = new Card;
    auto *cardLay = new QVBoxLayout(card);
    cardLay->setContentsMargins(8, 8, 8, 8);
    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto *inner = new QWidget;
    inner->setAutoFillBackground(false);
    m_list = new QVBoxLayout(inner);
    m_list->setContentsMargins(0, 0, 4, 0);
    m_list->setSpacing(2);
    m_list->addStretch();
    scroll->setWidget(inner);
    cardLay->addWidget(scroll);
    lay->addWidget(card, 1);

    connect(monitor, &MemoryMonitor::processesUpdated, this, &AppsPage::refresh);
    connect(m_search, &QLineEdit::textChanged, this, &AppsPage::refresh);
    connect(m_mineOnly, &QCheckBox::toggled, this, &AppsPage::refresh);
}

void AppsPage::refresh()
{
    const QVector<AppGroup> &apps = m_monitor->apps();
    const quint64 total = m_monitor->info().total;
    const QString needle = m_search->text().trimmed();
    int shown = 0, matched = 0;
    quint64 sum = 0;
    for (const AppGroup &a : apps) {
        if (m_mineOnly->isChecked() && !a.ownedByUser)
            continue;
        if (!needle.isEmpty() && !a.title.contains(needle, Qt::CaseInsensitive) && !a.key.contains(needle, Qt::CaseInsensitive))
            continue;
        ++matched;
        sum += a.memKiB;
        if (shown >= MaxRows)
            continue;
        if (shown >= m_rows.size()) {
            auto *row = new AppRow;
            connect(row, &AppRow::quitRequested, this, &AppsPage::quitRequested);
            m_list->insertWidget(m_list->count() - 1, row);
            m_rows.append(row);
        }
        m_rows[shown]->setApp(a, total ? double(a.memKiB) / double(total) : 0.0);
        m_rows[shown]->show();
        ++shown;
    }
    for (int i = shown; i < m_rows.size(); ++i)
        m_rows[i]->hide();
    m_summary->setText((matched == 1 ? tr("1 app using %1").arg(Format::kib(sum)) : tr("%1 apps using %2").arg(matched).arg(Format::kib(sum))));
}

// ---- AppRow -----------------------------------------------------------------

AppRow::AppRow(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(52);
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 12, 0);
    lay->addStretch();
    m_buttons = new QWidget;
    auto *bl = new QHBoxLayout(m_buttons);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(6);
    auto *quit = new PillButton(tr("Quit"));
    auto *force = new PillButton(tr("Force Quit"), PillButton::Danger);
    quit->setToolTip(tr("Ask the app to close (SIGTERM). Unsaved work may prompt first."));
    force->setToolTip(tr("Stop the app immediately (SIGKILL). Unsaved work is lost."));
    connect(quit, &QAbstractButton::clicked, this, [this] { emit quitRequested(m_app, false); });
    connect(force, &QAbstractButton::clicked, this, [this] { emit quitRequested(m_app, true); });
    bl->addWidget(quit);
    bl->addWidget(force);
    lay->addWidget(m_buttons);
    m_buttons->hide();
    setAttribute(Qt::WA_Hover);
    connect(Theme::instance(), &Theme::changed, this, qOverload<>(&QWidget::update));
}

void AppRow::setApp(const AppGroup &app, double fraction)
{
    m_app = app;
    m_fraction = fraction;
    m_buttons->setVisible(m_hover && m_app.ownedByUser);
    update();
}

bool AppRow::event(QEvent *e)
{
    if (e->type() == QEvent::HoverEnter || e->type() == QEvent::HoverLeave) {
        m_hover = e->type() == QEvent::HoverEnter;
        m_buttons->setVisible(m_hover && m_app.ownedByUser);
        update();
    }
    return QWidget::event(e);
}

void AppRow::paintEvent(QPaintEvent *)
{
    const Theme *t = Theme::instance();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_hover) {
        p.setPen(Qt::NoPen);
        p.setBrush(t->isDark() ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 10));
        p.drawRoundedRect(QRectF(rect()), Theme::SmallRadius, Theme::SmallRadius);
    }
    const int is = 32;
    appIcon(m_app.iconName).paint(&p, QRect(12, (height() - is) / 2, is, is));

    const int textX = 12 + is + 12;
    const int rightW = m_buttons->isVisible() ? m_buttons->sizeHint().width() + 24 : 12;
    const int valueW = 90;
    const int barW = 120;
    const int textW = width() - textX - rightW - valueW - barW - 24;

    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    p.setPen(t->text());
    const QFontMetrics fm(f);
    p.drawText(QRect(textX, 7, textW, fm.height()), Qt::AlignLeft | Qt::AlignVCenter,
               fm.elidedText(m_app.title, Qt::ElideRight, textW));
    p.setFont(font());
    p.setPen(t->secondaryText());
    const QString sub = (m_app.title != m_app.key ? m_app.key + QStringLiteral(" · ") : QString())
                        + (m_app.processes.size() == 1 ? tr("1 process") : tr("%1 processes").arg(m_app.processes.size()));
    p.drawText(QRect(textX, height() / 2 + 1, textW, fontMetrics().height()), Qt::AlignLeft | Qt::AlignVCenter,
               fontMetrics().elidedText(sub, Qt::ElideRight, textW));

    // Bar and value on the right, left of the hover buttons.
    const int valueX = width() - rightW - valueW;
    const int barX = valueX - barW - 12;
    const QRectF bar(barX, height() / 2.0 - 3, barW, 6);
    p.setPen(Qt::NoPen);
    p.setBrush(t->track());
    p.drawRoundedRect(bar, 3, 3);
    p.setBrush(t->accent());
    // Scale so a quarter of RAM fills the bar: most apps are small.
    const double shown = qBound(0.02, m_fraction * 4.0, 1.0);
    p.drawRoundedRect(QRectF(bar.left(), bar.top(), bar.width() * shown, bar.height()), 3, 3);
    p.setPen(t->text());
    p.drawText(QRect(valueX, 0, valueW, height()), Qt::AlignRight | Qt::AlignVCenter, Format::kib(m_app.memKiB));
}
