// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "mainwindow.h"
#include "appspage.h"
#include "diskpage.h"
#include "dockicon.h"
#include "overviewpage.h"
#include "theme.h"
#include "widgets.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#ifdef MC_WITH_DTK
#include <DTitlebar>
#include <DWindowManagerHelper>
DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE
#endif

namespace {
// Paints the window body: a tint over the blurred desktop (DTK), or opaque otherwise.
class Backdrop : public QWidget
{
public:
    explicit Backdrop(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        connect(Theme::instance(), &Theme::changed, this, qOverload<>(&QWidget::update));
    }
    void setTranslucent(bool on) { m_translucent = on; update(); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        QColor c = Theme::instance()->windowTint();
        if (!m_translucent)
            c.setAlpha(255);
        p.fillRect(rect(), c);
    }
private:
    bool m_translucent = false;
};

class Sidebar : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::instance()->isDark();
        p.fillRect(rect(), dark ? QColor(255, 255, 255, 8) : QColor(255, 255, 255, 90));
        p.setPen(Theme::instance()->cardBorder());
        p.drawLine(rect().topRight(), rect().bottomRight());
    }
};
}

MainWindow::MainWindow(MemoryMonitor *monitor, QWidget *parent)
    : MainWindowBase(parent)
{
    setWindowTitle(tr("Memory Control"));
    setMinimumSize(860, 580);
    resize(940, 640);

#ifdef MC_WITH_DTK
    titlebar()->setIcon(DockIcon::plainIcon());
    titlebar()->setTitle(QString());
    titlebar()->setBackgroundTransparent(true);
    auto *menu = new QMenu(this);
    menu->addAction(tr("Options…"), this, &MainWindow::optionsRequested);
    titlebar()->setMenu(menu);
#endif

    auto *body = new Backdrop;
#ifdef MC_WITH_DTK
    // Deepin: rounded corners come from the window manager; we add translucency with
    // blur behind, but only when the compositor can blur (otherwise it would be unreadable).
    auto applyBlur = [this, body] {
        const bool blur = DWindowManagerHelper::instance()->hasBlurWindow();
        setTranslucentBackground(blur);
        setEnableBlurWindow(blur);
        body->setTranslucent(blur);
    };
    applyBlur();
    connect(DWindowManagerHelper::instance(), &DWindowManagerHelper::hasBlurWindowChanged, this, applyBlur);
#endif
    auto *h = new QHBoxLayout(body);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    // ---- Sidebar ----
    auto *side = new Sidebar;
    auto *sv = new QVBoxLayout(side);
    sv->setContentsMargins(12, 18, 12, 16);
    sv->setSpacing(4);
    auto *brand = new QHBoxLayout;
    auto *logo = new QLabel;
    logo->setPixmap(DockIcon::plainIcon().pixmap(32, 32));
    brand->addWidget(logo);
    brand->addWidget(makeLabel(tr("Memory Control"), 1.08, true));
    brand->addStretch();
    sv->addLayout(brand);
    sv->addSpacing(18);
    m_nav[Overview] = new SidebarButton(QStringLiteral(":/icons/nav-overview.svg"), tr("Overview"));
    m_nav[Apps] = new SidebarButton(QStringLiteral(":/icons/nav-apps.svg"), tr("Apps"));
    m_nav[Disk] = new SidebarButton(QStringLiteral(":/icons/nav-disk.svg"), tr("Disk Cleanup"));
    for (int i = 0; i < 3; ++i) {
        sv->addWidget(m_nav[i]);
        connect(m_nav[i], &QAbstractButton::clicked, this, [this, i] { showPage(Page(i)); });
    }
    sv->addStretch();
    auto *opts = new SidebarButton(QStringLiteral(":/icons/nav-options.svg"), tr("Options"));
    opts->setCheckable(false);
    connect(opts, &QAbstractButton::clicked, this, &MainWindow::optionsRequested);
    sv->addWidget(opts);
    auto *about = new SidebarButton(QStringLiteral(":/icons/nav-about.svg"), tr("About"));
    about->setCheckable(false);
    connect(about, &QAbstractButton::clicked, this, &MainWindow::aboutRequested);
    sv->addWidget(about);
    // Wide enough for the longest entry in the current language and font size.
    int sideW = 200;
    for (QWidget *w : side->findChildren<QWidget *>())
        if (qobject_cast<SidebarButton *>(w) || qobject_cast<QLabel *>(w))
            sideW = qMax(sideW, w->sizeHint().width() + 24 + (qobject_cast<QLabel *>(w) ? 40 : 0));
    side->setFixedWidth(qMin(sideW, 280));
    h->addWidget(side);

    // ---- Pages ----
    m_stack = new QStackedWidget;
    m_overview = new OverviewPage(monitor);
    m_apps = new AppsPage(monitor);
    m_disk = new DiskPage;
    for (QWidget *w : {static_cast<QWidget *>(m_overview), static_cast<QWidget *>(m_apps), static_cast<QWidget *>(m_disk)}) {
        auto *wrap = new QWidget;
        auto *wl = new QVBoxLayout(wrap);
        wl->setContentsMargins(24, 20, 24, 24);
        wl->addWidget(w);
        if (w == m_disk) {
            // The tool cards need their full height: scroll rather than squash them
            // when the window is short or the system font is large.
            auto *scroll = new QScrollArea;
            scroll->setWidget(wrap);
            scroll->setWidgetResizable(true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->viewport()->setAutoFillBackground(false);
            wrap->setAutoFillBackground(false);
            m_stack->addWidget(scroll);
            continue;
        }
        m_stack->addWidget(wrap);
    }
    h->addWidget(m_stack, 1);
    connect(m_overview, &OverviewPage::showAppsRequested, this, [this] { showPage(Apps); });

    setCentralWidget(body);
    showPage(Overview);
}

void MainWindow::showPage(Page p)
{
    m_nav[p]->setChecked(true);
    m_stack->setCurrentIndex(p);
    if (p == Disk)
        m_disk->refresh();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (m_closeHandler && !m_closeHandler())
        e->ignore();
    else
        MainWindowBase::closeEvent(e);
}

void MainWindow::showEvent(QShowEvent *e)
{
    MainWindowBase::showEvent(e);
    emit visibilityChanged(true);
}

void MainWindow::hideEvent(QHideEvent *e)
{
    MainWindowBase::hideEvent(e);
    emit visibilityChanged(false);
}

void MainWindow::changeEvent(QEvent *e)
{
    MainWindowBase::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange)
        emit visibilityChanged(!isMinimized() && isVisible());
}
