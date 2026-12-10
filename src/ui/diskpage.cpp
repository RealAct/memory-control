// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "diskpage.h"
#include "core/format.h"
#include "theme.h"
#include "widgets.h"

#include <QDir>
#include <QGridLayout>
#include <QLabel>
#include <QStorageInfo>
#include <QVBoxLayout>
#include <functional>

namespace {
QWidget *toolTile(const QString &icon, const QString &title, const QString &desc, QObject *ctx,
                  std::function<void()> onOpen)
{
    auto *card = new Card;
    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(18, 16, 18, 16);
    lay->setSpacing(6);
    auto *iconLabel = new QLabel;
    auto setIcon = [iconLabel, icon] {
        iconLabel->setPixmap(tintedIcon(icon, Theme::instance()->accent()).pixmap(28, 28));
    };
    setIcon();
    iconLabel->setFixedSize(28, 28); // keep the whole icon even when the window is short
    QObject::connect(Theme::instance(), &Theme::changed, iconLabel, setIcon);
    lay->addWidget(iconLabel);
    lay->addWidget(makeLabel(title, 1.1, true));
    auto *d = makeLabel(desc, 0.92, false, true);
    d->setWordWrap(true);
    lay->addWidget(d, 1);
    auto *btn = new PillButton(QObject::tr("Open"));
    QObject::connect(btn, &QAbstractButton::clicked, ctx, onOpen);
    auto *row = new QHBoxLayout;
    row->addWidget(btn);
    row->addStretch();
    lay->addLayout(row);
    return card;
}
} // namespace

DiskPage::DiskPage(QWidget *parent)
    : QWidget(parent)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);
    lay->addWidget(makeLabel(tr("Disk cleanup"), 1.45, true));

    m_banner = new Card;
    auto *bl = new QHBoxLayout(m_banner);
    bl->setContentsMargins(18, 12, 18, 12);
    m_bannerText = makeLabel(QString(), 0.95, false, true);
    m_bannerText->setWordWrap(true);
    bl->addWidget(m_bannerText, 1);
    lay->addWidget(m_banner);
    m_banner->hide();

    auto *volCard = new Card;
    m_volumes = new QVBoxLayout(volCard);
    m_volumes->setContentsMargins(20, 16, 20, 16);
    m_volumes->setSpacing(8);
    lay->addWidget(volCard);

    auto *grid = new QGridLayout;
    grid->setSpacing(14);
    using M = SisterApp::Module;
    grid->addWidget(toolTile(QStringLiteral(":/icons/junk.svg"), tr("Junk files"),
                             tr("Caches, logs, thumbnails and trash you no longer need."), this,
                             [this] { emit toolRequested(M::Junk); }), 0, 0);
    grid->addWidget(toolTile(QStringLiteral(":/icons/large.svg"), tr("Large & old files"),
                             tr("Find the biggest and longest-untouched files in your home folder."), this,
                             [this] { emit toolRequested(M::LargeFiles); }), 0, 1);
    grid->addWidget(toolTile(QStringLiteral(":/icons/duplicates.svg"), tr("Duplicates"),
                             tr("Spot identical copies of files and keep just one."), this,
                             [this] { emit toolRequested(M::Duplicates); }), 1, 0);
    grid->addWidget(toolTile(QStringLiteral(":/icons/leftovers.svg"), tr("App leftovers"),
                             tr("Settings and caches left behind by apps you removed."), this,
                             [this] { emit toolRequested(M::Leftovers); }), 1, 1);
    lay->addLayout(grid, 1);
}

void DiskPage::setSisterAppInstalled(bool installed, const QString &command)
{
    m_banner->setVisible(!installed);
    m_bannerText->setText(tr("The disk cleanup app (“%1”) is not installed yet. "
                             "These tools will open it once it is available; you can set its command in Options.")
                              .arg(command));
}

void DiskPage::refresh()
{
    // Rebuild the volume list inside a fresh container. (Taking items out of the
    // layout one by one and deleting them is easy to get wrong: a nested layout
    // item *is* its layout, and deleting both crashed the app.)
    if (m_volumesHost) {
        m_volumes->removeWidget(m_volumesHost);
        m_volumesHost->hide();
        m_volumesHost->deleteLater();
    }
    m_volumesHost = new QWidget;
    auto *vl = new QVBoxLayout(m_volumesHost);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(8);
    m_volumes->addWidget(m_volumesHost);
    vl->addWidget(makeLabel(tr("Storage"), 1.1, true));

    QList<QStorageInfo> vols{QStorageInfo::root()};
    const QStorageInfo home(QDir::homePath());
    if (home.isValid() && home.device() != vols.first().device())
        vols.append(home);

    const Theme *t = Theme::instance();
    for (const QStorageInfo &v : vols) {
        if (!v.isValid() || v.bytesTotal() <= 0)
            continue;
        const quint64 total = quint64(v.bytesTotal()) / 1024, avail = quint64(v.bytesAvailable()) / 1024;
        const quint64 used = total > avail ? total - avail : 0;
        const double f = total ? double(used) / double(total) : 0;
        auto *row = new QHBoxLayout;
        const QString name = v.isRoot() ? tr("System (/)") : tr("Home (%1)").arg(v.rootPath());
        row->addWidget(makeLabel(name));
        row->addStretch();
        row->addWidget(makeLabel(tr("%1 free of %2").arg(Format::kib(avail), Format::kib(total)), 1.0, false, true));
        vl->addLayout(row);
        auto *bar = new UsageBar;
        bar->setFraction(f, f > 0.9 ? t->bad() : (f > 0.75 ? t->warn() : t->accent()));
        vl->addWidget(bar);
    }
}
