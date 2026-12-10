// SPDX-License-Identifier: GPL-3.0-or-later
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
#include <QRadioButton>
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
    setMinimumWidth(500);
    auto *root = new QVBoxLayout(this);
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
}

void OptionsDialog::updateSisterStatus()
{
    const QString path = SisterApp::resolve(m_sister->text().isEmpty() ? Settings::defaultSisterApp() : m_sister->text());
    m_sisterStatus->setText(path.isEmpty()
                                ? tr("Not found. Enter a program name on your PATH or an absolute path, without arguments.")
                                : tr("Found: %1").arg(path));
}
