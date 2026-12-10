// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "optionsdialog.h"
#include "autostart.h"
#include "dockicon.h"
#include "settings.h"
#include "sisterapp.h"
#include "theme.h"
#include "widgets.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QGuiApplication>
#include <QRadioButton>
#include <QScreen>
#include <QScrollArea>
#include <QStyle>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QWidget *section(const QString &title, QLayout *content)
{
    auto *box = new QWidget;
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    v->addWidget(makeLabel(title, 1.1, true));
    auto *card = new Card;
    content->setContentsMargins(16, 12, 16, 12);
    card->setLayout(content);
    v->addWidget(card);
    return box;
}

QWidget *iconChoice(QRadioButton *radio, const QPixmap &preview)
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);
    auto *img = new QLabel;
    img->setPixmap(preview);
    img->setAlignment(Qt::AlignCenter);
    v->addWidget(img);
    v->addWidget(radio, 0, Qt::AlignHCenter);
    return w;
}
}

OptionsDialog::OptionsDialog(Settings *s, QWidget *parent)
    : QDialog(parent)
    , m_settings(s)
{
    setWindowTitle(tr("Options"));
    setWindowIcon(DockIcon::plainIcon());
    setMinimumWidth(520);
    // The sections scroll, so the dialog fits small screens.
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto *content = new QWidget;
    content->setAutoFillBackground(false);
    scroll->setWidget(content);
    outer->addWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(20, 16, 20, 20);
    root->setSpacing(16);

    // ---- General ----
    auto *general = new QVBoxLayout;
    auto *login = new QCheckBox(tr("Launch Memory Control at login"));
    login->setChecked(Autostart::isEnabled());
    connect(login, &QCheckBox::toggled, this, [login](bool on) {
        if (!Autostart::setEnabled(on)) {
            QSignalBlocker b(login);
            login->setChecked(!on);
        }
    });
    general->addWidget(login);
    auto *tray = new QCheckBox(tr("Show icon in the system tray"));
    tray->setChecked(s->showTrayIcon());
    connect(tray, &QCheckBox::toggled, s, &Settings::setShowTrayIcon);
    general->addWidget(tray);
    auto *closeRow = new QHBoxLayout;
    closeRow->addWidget(new QLabel(tr("Closing the window:")));
    auto *close = new QComboBox;
    close->addItem(tr("Minimize to the dock"));
    close->addItem(tr("Hide to the system tray"));
    close->setCurrentIndex(s->closeAction() == Settings::CloseAction::HideToTray ? 1 : 0);
    connect(close, QOverload<int>::of(&QComboBox::currentIndexChanged), s, [s](int i) {
        s->setCloseAction(i == 1 ? Settings::CloseAction::HideToTray : Settings::CloseAction::MinimizeToDock);
    });
    closeRow->addWidget(close, 1);
    general->addLayout(closeRow);
    root->addWidget(section(tr("General"), general));

    // ---- Dock icon ----
    auto *dock = new QHBoxLayout;
    auto *dyn = new QRadioButton(tr("Live RAM usage"));
    auto *plain = new QRadioButton(tr("Plain app icon"));
    auto *grp = new QButtonGroup(this);
    grp->addButton(dyn);
    grp->addButton(plain);
    (s->dockIcon() == Settings::DockIcon::Plain ? plain : dyn)->setChecked(true);
    const qreal dpr = devicePixelRatioF();
    QPixmap dynPm = DockIcon::renderDynamic(0.62, int(64 * dpr), Theme::instance()->isDark());
    dynPm.setDevicePixelRatio(dpr);
    dock->addStretch();
    dock->addWidget(iconChoice(dyn, dynPm));
    dock->addSpacing(40);
    dock->addWidget(iconChoice(plain, DockIcon::plainIcon().pixmap(64, 64)));
    dock->addStretch();
    connect(dyn, &QRadioButton::toggled, s, [s](bool on) {
        s->setDockIcon(on ? Settings::DockIcon::Dynamic : Settings::DockIcon::Plain);
    });
    root->addWidget(section(tr("Dock icon"), dock));

    // ---- Monitoring ----
    auto *mon = new QFormLayout;
    mon->setLabelAlignment(Qt::AlignLeft);
    auto *interval = new QSpinBox;
    interval->setRange(1, 10);
    interval->setSuffix(tr(" s"));
    interval->setValue(s->refreshSeconds());
    connect(interval, QOverload<int>::of(&QSpinBox::valueChanged), s, &Settings::setRefreshSeconds);
    mon->addRow(tr("Refresh every"), interval);
    auto *alertRow = new QHBoxLayout;
    auto *alert = new QCheckBox(tr("Notify me when usage is above"));
    alert->setChecked(s->notifyHighUsage());
    auto *threshold = new QSpinBox;
    threshold->setRange(50, 98);
    threshold->setSuffix(QStringLiteral("%"));
    threshold->setValue(s->highUsagePercent());
    threshold->setEnabled(alert->isChecked());
    connect(alert, &QCheckBox::toggled, s, &Settings::setNotifyHighUsage);
    connect(alert, &QCheckBox::toggled, threshold, &QWidget::setEnabled);
    connect(threshold, QOverload<int>::of(&QSpinBox::valueChanged), s, &Settings::setHighUsagePercent);
    alertRow->addWidget(alert);
    alertRow->addWidget(threshold);
    alertRow->addStretch();
    mon->addRow(alertRow);
    auto *level = new QComboBox;
    level->addItem(tr("Standard: drop the file cache"));
    level->addItem(tr("Deep: also drop directory and inode caches"));
    level->setCurrentIndex(s->cleanLevel() == Settings::CleanLevel::PageCacheAndSlab ? 1 : 0);
    connect(level, QOverload<int>::of(&QComboBox::currentIndexChanged), s, [s](int i) {
        s->setCleanLevel(i == 1 ? Settings::CleanLevel::PageCacheAndSlab : Settings::CleanLevel::PageCache);
    });
    mon->addRow(tr("Free Up Memory"), level);
    root->addWidget(section(tr("Memory"), mon));

    // ---- Automatic cleanup ----
    auto *autoLay = new QVBoxLayout;
    auto *autoRow = new QHBoxLayout;
    auto *autoFree = new QCheckBox(tr("Free up memory automatically every"));
    autoFree->setChecked(s->autoFree());
    auto *minutes = new QComboBox;
    for (int m : Settings::autoFreeChoices())
        minutes->addItem(m == 1 ? tr("1 minute") : tr("%1 minutes").arg(m), m);
    minutes->setCurrentIndex(qMax(0, minutes->findData(s->autoFreeMinutes())));
    minutes->setEnabled(autoFree->isChecked());
    autoRow->addWidget(autoFree);
    autoRow->addWidget(minutes);
    autoRow->addStretch();
    autoLay->addLayout(autoRow);
    auto *notify = new QCheckBox(tr("Send a notification each time memory is freed"));
    notify->setChecked(s->notifyOnFree());
    autoLay->addWidget(notify);
    auto *autoHint = makeLabel(tr("Runs in the background without asking for your password. "
                                  "Your account needs to be an administrator (sudo group)."),
                               0.9, false, true);
    autoHint->setWordWrap(true);
    autoLay->addWidget(autoHint);
    connect(autoFree, &QCheckBox::toggled, s, &Settings::setAutoFree);
    connect(autoFree, &QCheckBox::toggled, minutes, &QWidget::setEnabled);
    connect(minutes, QOverload<int>::of(&QComboBox::currentIndexChanged), s,
            [s, minutes](int i) { s->setAutoFreeMinutes(minutes->itemData(i).toInt()); });
    connect(notify, &QCheckBox::toggled, s, &Settings::setNotifyOnFree);
    // The app can switch this off itself (e.g. when not allowed); keep the box in sync.
    connect(s, &Settings::changed, autoFree, [s, autoFree, minutes] {
        if (autoFree->isChecked() != s->autoFree()) {
            QSignalBlocker b(autoFree);
            autoFree->setChecked(s->autoFree());
            minutes->setEnabled(s->autoFree());
        }
    });
    root->addWidget(section(tr("Automatic cleanup"), autoLay));

    // ---- Disk cleanup app ----
    auto *disk = new QVBoxLayout;
    auto *diskRow = new QHBoxLayout;
    diskRow->addWidget(new QLabel(tr("Command")));
    m_sister = new QLineEdit(s->sisterAppCommand());
    m_sister->setPlaceholderText(Settings::defaultSisterApp());
    diskRow->addWidget(m_sister, 1);
    disk->addLayout(diskRow);
    m_sisterStatus = makeLabel(QString(), 0.9, false, true);
    m_sisterStatus->setWordWrap(true);
    disk->addWidget(m_sisterStatus);
    connect(m_sister, &QLineEdit::editingFinished, this, [this] {
        m_settings->setSisterAppCommand(m_sister->text());
        updateSisterStatus();
    });
    connect(m_sister, &QLineEdit::textChanged, this, &OptionsDialog::updateSisterStatus);
    updateSisterStatus();
    root->addWidget(section(tr("Disk cleanup app"), disk));
    root->addStretch();

    const QScreen *screen = parent ? parent->screen() : QGuiApplication::primaryScreen();
    const int maxH = screen ? screen->availableGeometry().height() - 120 : 640;
    const int sb = style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    resize(qMax(560, content->sizeHint().width() + sb + 8), qMin(content->sizeHint().height() + 4, qMax(400, maxH)));
}

void OptionsDialog::updateSisterStatus()
{
    const QString path = SisterApp::resolve(m_sister->text().isEmpty() ? Settings::defaultSisterApp() : m_sister->text());
    m_sisterStatus->setText(path.isEmpty()
                                ? tr("Not found. Enter a program name on your PATH or an absolute path, without arguments.")
                                : tr("Found: %1").arg(path));
}
