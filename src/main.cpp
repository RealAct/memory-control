// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "config.h"
#include "credits.h"
#include "controller.h"
#include "dockicon.h"

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QLibraryInfo>
#include <QLocale>
#include <QSocketNotifier>
#include <QTranslator>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

namespace {
// SIGTERM/SIGHUP (logout, systemctl stop) end the event loop normally, so the
// app cleans up after itself, e.g. removes its live launcher icon.
int g_sigPipe[2] = {-1, -1};
void onQuitSignal(int)
{
    const char c = 1;
    ssize_t r = ::write(g_sigPipe[1], &c, 1);
    (void)r;
}
void installQuitSignals()
{
    if (::pipe2(g_sigPipe, O_CLOEXEC | O_NONBLOCK) != 0)
        return;
    auto *n = new QSocketNotifier(g_sigPipe[0], QSocketNotifier::Read, qApp);
    QObject::connect(n, &QSocketNotifier::activated, qApp, [] {
        char buf[16];
        while (::read(g_sigPipe[0], buf, sizeof buf) > 0) {}
        QCoreApplication::quit();
    });
    struct sigaction sa = {};
    sa.sa_handler = onQuitSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr);
}
} // namespace

#ifdef MC_WITH_DTK
#include <DApplication>
DWIDGET_USE_NAMESPACE
class App : public DApplication
{
public:
    App(int &argc, char **argv) : DApplication(argc, argv) {}
    Controller *controller = nullptr;
protected:
    // Route DTK's titlebar menu entries to our own dialogs and quit path.
    void handleAboutAction() override { if (controller) controller->showAbout(); }
    void handleQuitAction() override { if (controller) controller->quit(); }
};
#else
#include <QApplication>
class App : public QApplication
{
public:
    App(int &argc, char **argv) : QApplication(argc, argv) {}
    Controller *controller = nullptr;
};
#endif

// Kept in the binary on purpose, so the credit travels with it.
__attribute__((used)) static const char kCredits[] = "Memory Control. " MC_CREDITS_LINE;

static const char *kObjectPath = "/io/github/realact/MemoryControl";

int main(int argc, char *argv[])
{
    // A desktop monitor has no business running as root; the one privileged step
    // goes through pkexec and a separate, minimal helper.
    if (geteuid() == 0) {
        std::fputs("memory-control: refusing to run as root. Start it as your normal user.\n", stderr);
        return 1;
    }

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    App app(argc, argv);

    // Follow the system language (Spanish today; add translations/*.ts for more).
    QTranslator qtTr, appTr;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QString qtTrDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
#else
    const QString qtTrDir = QLibraryInfo::location(QLibraryInfo::TranslationsPath);
#endif
    if (qtTr.load(QLocale(), QStringLiteral("qtbase"), QStringLiteral("_"), qtTrDir))
        App::installTranslator(&qtTr);
    if (appTr.load(QLocale(), QStringLiteral("memory-control"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        App::installTranslator(&appTr);
    App::setApplicationName(QStringLiteral("memory-control"));
    App::setApplicationDisplayName(QObject::tr("Memory Control"));
    App::setApplicationVersion(QStringLiteral(MC_VERSION));
    App::setOrganizationName(QStringLiteral("memory-control"));
    App::setDesktopFileName(QStringLiteral(MC_APP_ID));
    App::setWindowIcon(DockIcon::plainIcon());
    App::setQuitOnLastWindowClosed(false);
#ifdef MC_WITH_DTK
    app.setProductName(QObject::tr("Memory Control"));
    app.setProductIcon(DockIcon::plainIcon());
    app.setApplicationDescription(QObject::tr("Monitor and free up your RAM."));
    app.loadTranslator();
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(QObject::tr("RAM monitor and control for Deepin and Debian-based desktops."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption background(QStringLiteral("background"),
                                  QObject::tr("Start in the system tray without opening the window."));
    parser.addOption(background);
    parser.process(app);

    // Single instance over the session bus: a second launch just raises the first.
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && !bus.registerService(QStringLiteral(MC_APP_ID))) {
        if (!parser.isSet(background)) {
            QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral(MC_APP_ID), QString::fromLatin1(kObjectPath),
                                                            QStringLiteral(MC_APP_ID), QStringLiteral("Activate"));
            bus.call(m, QDBus::Block, 2000);
        }
        return 0;
    }

    Controller controller;
    app.controller = &controller;
    if (bus.isConnected())
        bus.registerObject(QString::fromLatin1(kObjectPath), &controller, QDBusConnection::ExportScriptableSlots);
    controller.start(parser.isSet(background));
    installQuitSignals();
    return app.exec();
}
