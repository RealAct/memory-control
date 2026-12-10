// SPDX-License-Identifier: GPL-3.0-or-later
#include "aboutdialog.h"
#include "config.h"
#include "dockicon.h"
#include "widgets.h"

#include <QLabel>
#include <QVBoxLayout>

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("About Memory Control"));
    setWindowIcon(DockIcon::plainIcon());
    setFixedWidth(380);
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(28, 24, 28, 28);
    lay->setSpacing(8);
    auto *icon = new QLabel;
    icon->setPixmap(DockIcon::plainIcon().pixmap(96, 96));
    icon->setAlignment(Qt::AlignCenter);
    lay->addWidget(icon);
    auto *name = makeLabel(tr("Memory Control"), 1.6, true);
    name->setAlignment(Qt::AlignCenter);
    lay->addWidget(name);
    auto *ver = makeLabel(tr("Version %1").arg(QStringLiteral(MC_VERSION)), 1.0, false, true);
    ver->setAlignment(Qt::AlignCenter);
    lay->addWidget(ver);
    lay->addSpacing(8);
    auto *desc = makeLabel(tr("Keep an eye on your RAM, see which apps use it and free it up when you need to. "
                              "Made for Deepin and other Debian-based desktops."), 1.0);
    desc->setWordWrap(true);
    desc->setAlignment(Qt::AlignCenter);
    lay->addWidget(desc);
    lay->addSpacing(8);
    auto *links = new QLabel(QStringLiteral("<a href=\"https://github.com/RealAct/memory-control\">%1</a>")
                                 .arg(tr("Project page")));
    links->setOpenExternalLinks(true);
    links->setAlignment(Qt::AlignCenter);
    lay->addWidget(links);
    auto *lic = makeLabel(tr("Licensed under the GNU GPL, version 3 or later."), 0.9, false, true);
    lic->setAlignment(Qt::AlignCenter);
    lay->addWidget(lic);
}
