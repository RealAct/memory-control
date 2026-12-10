// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Eli Linares
#include "core/format.h"
#include "core/meminfo.h"
#include "core/processscanner.h"

#include <QtTest>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

class TestCore : public QObject
{
    Q_OBJECT
private slots:
    void parsesMeminfo()
    {
        const QByteArray text = "MemTotal:       16000000 kB\n"
                                "MemFree:         2000000 kB\n"
                                "MemAvailable:    9000000 kB\n"
                                "Buffers:          500000 kB\n"
                                "Cached:          6000000 kB\n"
                                "SwapCached:            0 kB\n"
                                "Shmem:            400000 kB\n"
                                "SReclaimable:     700000 kB\n"
                                "SwapTotal:       4000000 kB\n"
                                "SwapFree:        3000000 kB\n";
        const MemInfo m = parseMemInfo(text);
        QVERIFY(m.valid);
        QCOMPARE(m.total, 16000000ull);
        QCOMPARE(m.used(), 7000000ull);
        QCOMPARE(m.cache(), 500000ull + 6000000ull + 700000ull - 400000ull);
        QCOMPARE(m.appMemory(), 16000000ull - 2000000ull - m.cache());
        QCOMPARE(m.swapUsed(), 1000000ull);
        QVERIFY(qAbs(m.usedFraction() - 7.0 / 16.0) < 1e-9);
    }

    void rejectsGarbage()
    {
        QVERIFY(!parseMemInfo("").valid);
        QVERIFY(!parseMemInfo("MemTotal: banana kB\n").valid);
        const MemInfo m = parseMemInfo("MemTotal: 100 kB\nMemFree: 10 kB\nMemAvailable: 500 kB\nCached: 5 kB\n");
        QVERIFY(m.valid);
        QCOMPARE(m.available, 100ull); // clamped to total
        QCOMPARE(m.used(), 0ull);
    }

    void parsesInstalledRam()
    {
        const QByteArray udev = "I:123\n"
                                "E:MEMORY_ARRAY_NUM_DEVICES=4\n"
                                "E:MEMORY_DEVICE_0_SIZE=17179869184\n"
                                "E:MEMORY_DEVICE_0_PRESENT=1\n"
                                "E:MEMORY_DEVICE_0_VOLATILE_SIZE=17179869184\n"
                                "E:MEMORY_DEVICE_0_LOGICAL_SIZE=17179869184\n"
                                "E:MEMORY_DEVICE_1_PRESENT=0\n"
                                "E: MEMORY_DEVICE_2_SIZE=17179869184\n"
                                "E:MEMORY_DEVICE_3_SIZE=8589934592\n"
                                "E:MEMORY_DEVICE_3_PRESENT=0\n"
                                "E:MEMORY_DEVICE_4_SIZE=junk\n";
        QCOMPARE(parseInstalledRam(udev), 32ull * 1024 * 1024);
        QCOMPARE(parseInstalledRam(""), 0ull);
        QCOMPARE(installedRam(QStringLiteral("/nonexistent")), 0ull);
    }

    void readsLiveMeminfo()
    {
        const MemInfo m = readMemInfo();
        QVERIFY(m.valid);
        QVERIFY(m.available <= m.total);
    }

    void parsesPressure()
    {
        const MemPressure p = parsePressure("some avg10=12.50 avg60=3.00 avg300=1.00 total=1\n"
                                            "full avg10=1.25 avg60=0.00 avg300=0.00 total=1\n");
        QVERIFY(p.valid);
        QCOMPARE(p.some10, 12.5);
        QCOMPARE(p.full10, 1.25);
        QCOMPARE(p.level(), MemPressure::Moderate);
        QCOMPARE(parsePressure("").level(), MemPressure::Unknown);
    }

    void parsesProcStatus()
    {
        ProcessInfo p;
        QVERIFY(ProcessScanner::parseStatus("Name:\tfirefox\nUid:\t1000\t1000\t1000\t1000\nRssAnon:\t  204800 kB\n"
                                            "RssFile:\t 1000 kB\nRssShmem:\t 1024 kB\n", &p));
        QCOMPARE(p.name, QStringLiteral("firefox"));
        QCOMPARE(p.uid, uid_t(1000));
        QCOMPARE(p.privateKiB, 205824ull);
        ProcessInfo k;
        QVERIFY(!ProcessScanner::parseStatus("Name:\tkthreadd\nUid:\t0\t0\t0\t0\n", &k)); // kernel thread
    }

    void parsesStartTimeWithTrickyComm()
    {
        // comm containing ") " must not shift the fields
        QByteArray stat = "1234 (evil) name) S 1 1234 1234 0 -1 4194560 100 0 0 0 1 2 0 0 20 0 1 0 987654 1000 10";
        quint64 st = 0;
        QVERIFY(ProcessScanner::parseStatStartTime(stat, &st));
        QCOMPARE(st, 987654ull);
        QVERIFY(!ProcessScanner::parseStatStartTime("garbage", &st));
    }

    void scansAndGroups()
    {
        const auto procs = ProcessScanner::scan();
        QVERIFY(!procs.isEmpty());
        bool foundSelf = false;
        for (const auto &p : procs)
            foundSelf = foundSelf || p.pid == getpid();
        QVERIFY(foundSelf);
        const auto groups = ProcessScanner::group(procs, nullptr, getuid());
        for (int i = 1; i < groups.size(); ++i)
            QVERIFY(groups[i - 1].memKiB >= groups[i].memKiB);
    }

    void refusesToSignalForeignOrStale()
    {
        ProcessInfo init;
        init.pid = 1;
        init.uid = 0;
        QCOMPARE(ProcessScanner::sendSignal(init, SIGTERM), ProcessScanner::SignalResult::NotOwner);
        ProcessInfo self;
        self.pid = getpid();
        self.uid = getuid();
        QCOMPARE(ProcessScanner::sendSignal(self, SIGTERM), ProcessScanner::SignalResult::NotOwner);
        QCOMPARE(ProcessScanner::sendSignal(self, SIGHUP), ProcessScanner::SignalResult::Failed);
    }

    void signalsOwnChildButNotARecycledPid()
    {
        int ready[2];
        QVERIFY(pipe(ready) == 0);
        const pid_t child = fork();
        if (child == 0) {
            std::signal(SIGTERM, SIG_DFL); // QtTest installs its own handler
            const char c = 1;
            (void)!write(ready[1], &c, 1); // tell the parent the default handler is back
            pause();
            _exit(0);
        }
        QVERIFY(child > 0);
        close(ready[1]);
        char c = 0;
        QCOMPARE(read(ready[0], &c, 1), ssize_t(1)); // don't signal before the child is ready
        close(ready[0]);
        ProcessInfo p;
        p.pid = child;
        p.uid = getuid();
        QTRY_VERIFY(ProcessScanner::parseStatStartTime(readProcFile(QStringLiteral("/proc/%1/stat").arg(child)), &p.startTime));
        ProcessInfo stale = p;
        stale.startTime += 1; // pretend the PID was reused by another process
        QCOMPARE(ProcessScanner::sendSignal(stale, SIGTERM), ProcessScanner::SignalResult::Gone);
        QCOMPARE(ProcessScanner::sendSignal(p, SIGTERM), ProcessScanner::SignalResult::Ok);
        int status = 0;
        QCOMPARE(waitpid(child, &status, 0), child);
        QVERIFY(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
    }

    void parsesDesktopFiles()
    {
        QString exec;
        const auto e = DesktopIndex::parseDesktopFile("[Desktop Entry]\nName=Web Browser\nName[de]=Webbrowser\n"
                                                      "Icon=browser\nExec=env FOO=1 /usr/bin/firefox-esr %u\n"
                                                      "[Desktop Action new]\nName=New Window\nExec=other\n",
                                                      QStringLiteral("de_DE"), &exec);
        QCOMPARE(exec, QStringLiteral("firefox-esr"));
        QCOMPARE(e.name, QStringLiteral("Webbrowser"));
        QCOMPARE(e.icon, QStringLiteral("browser"));
    }

    void formatsSizes()
    {
        QLocale::setDefault(QLocale::c());
        QCOMPARE(Format::kib(512), QStringLiteral("512 KB"));
        QCOMPARE(Format::kib(1536 * 1024), QStringLiteral("1.5 GB"));
        QCOMPARE(Format::percent(0.456), QStringLiteral("46%"));
        QCOMPARE(Format::percent(2.0), QStringLiteral("100%"));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
