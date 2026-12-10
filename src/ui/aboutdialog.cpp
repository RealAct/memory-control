// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "aboutdialog.h"
#include "config.h"
#include "credits.h"
#include "dockicon.h"
#include "widgets.h"

#include <QLabel>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
QLabel *link(const QString &url, const QString &text = QString())
{
    auto *l = new QLabel(QStringLiteral("<a href=\"%1\">%2</a>").arg(url.toHtmlEscaped(), (text.isEmpty() ? url : text).toHtmlEscaped()));
    l->setOpenExternalLinks(true);
    l->setTextInteractionFlags(Qt::TextBrowserInteraction);
    l->setAlignment(Qt::AlignCenter);
    return l;
}

QLabel *centered(QLabel *l)
{
    l->setAlignment(Qt::AlignCenter);
    l->setWordWrap(true);
    return l;
}
}

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("About Memory Control"));
    setWindowIcon(DockIcon::plainIcon());
    setFixedWidth(420);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 20);
    auto *tabs = new QTabWidget;
    tabs->setDocumentMode(true);
    root->addWidget(tabs);

    // ---- About ----
    auto *about = new QWidget;
    auto *lay = new QVBoxLayout(about);
    lay->setContentsMargins(12, 18, 12, 12);
    lay->setSpacing(8);
    auto *icon = new QLabel;
    icon->setPixmap(DockIcon::plainIcon().pixmap(96, 96));
    icon->setAlignment(Qt::AlignCenter);
    lay->addWidget(icon);
    lay->addWidget(centered(makeLabel(tr("Memory Control"), 1.6, true)));
    lay->addWidget(centered(makeLabel(tr("Version %1").arg(QStringLiteral(MC_VERSION)), 1.0, false, true)));
    lay->addSpacing(8);
    lay->addWidget(centered(makeLabel(tr("Keep an eye on your RAM, see which apps use it and free it up when you need to. "
                                         "Made for Deepin and other Debian-based desktops."))));
    lay->addSpacing(8);
    {
        const QString url = QString::fromUtf8(MC_COMMUNITY_URL);
        auto *by = centered(makeLabel(tr("Created by %1 for %2")
                                          .arg(QStringLiteral(MC_AUTHOR),
                                               QStringLiteral("<a href=\"%1\">%1</a>").arg(url.toHtmlEscaped()))));
        by->setTextFormat(Qt::RichText);
        by->setOpenExternalLinks(true);
        by->setTextInteractionFlags(Qt::TextBrowserInteraction);
        lay->addWidget(by);
    }
    lay->addSpacing(8);
    lay->addWidget(link(QStringLiteral("https://github.com/RealAct/memory-control"), tr("Project page")));
    lay->addWidget(centered(makeLabel(tr("Licensed under the GNU GPL, version 3 or later."), 0.9, false, true)));
    lay->addStretch();
    tabs->addTab(about, tr("About"));

    // ---- Credits ----
    auto *credits = new QWidget;
    auto *cl = new QVBoxLayout(credits);
    cl->setContentsMargins(12, 18, 12, 12);
    cl->setSpacing(8);
    cl->addStretch();
    cl->addWidget(centered(makeLabel(tr("Created by %1").arg(QStringLiteral(MC_AUTHOR)), 1.2, true)));
    cl->addSpacing(12);
    cl->addWidget(link(QStringLiteral(MC_AUTHOR_URL)));
    cl->addStretch();
    tabs->addTab(credits, tr("Credits"));
}
