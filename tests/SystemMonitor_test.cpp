#include <gtest/gtest.h>
#include "SystemMonitor.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QTest>

using magneto::SystemMonitor;

TEST(SystemMonitorTest, ParsesCpuCountersWithoutDoubleCountingGuestTime) {
    const auto sample = SystemMonitor::parseCpuStat(
        "cpu 100 20 30 400 50 5 5 10 999 777\ncpu0 1 2 3 4\n");
    ASSERT_TRUE(sample);
    EXPECT_EQ(sample->total, 620);
    EXPECT_EQ(sample->idle, 450);
    EXPECT_FALSE(SystemMonitor::parseCpuStat("cpu0 1 2 3 4"));
    EXPECT_FALSE(SystemMonitor::parseCpuStat("cpu 1 2 broken 4"));
    EXPECT_FALSE(SystemMonitor::parseCpuStat("cpu 1 2 3"));
    EXPECT_FALSE(SystemMonitor::parseCpuStat("cpu 18446744073709551615 1 0 0"));
}

TEST(SystemMonitorTest, CalculatesUsageAndRejectsCounterResets) {
    const auto usage = SystemMonitor::cpuUsage({100, 70}, {200, 90});
    ASSERT_TRUE(usage);
    EXPECT_EQ(*usage, 80);
    EXPECT_FALSE(SystemMonitor::cpuUsage({100, 70}, {100, 70}));
    EXPECT_FALSE(SystemMonitor::cpuUsage({100, 70}, {90, 60}));
    EXPECT_FALSE(SystemMonitor::cpuUsage({100, 70}, {110, 90}));
}

TEST(SystemMonitorTest, UsesAvailableMemoryAndRejectsInvalidSamples) {
    const auto memory = SystemMonitor::parseMemoryInfo(
        "MemTotal:       16777216 kB\nMemFree:          10000 kB\nMemAvailable:    6291456 kB\n");
    ASSERT_TRUE(memory);
    EXPECT_EQ(memory->totalKiB, 16777216);
    EXPECT_EQ(memory->usedKiB, 10485760);
    EXPECT_FALSE(SystemMonitor::parseMemoryInfo("MemTotal: 100 kB\n"));
    EXPECT_FALSE(SystemMonitor::parseMemoryInfo("MemTotal: 100 kB\nMemAvailable: 101 kB\n"));
    EXPECT_FALSE(SystemMonitor::parseMemoryInfo("MemTotal: 100 MB\nMemAvailable: 10 kB\n"));
    EXPECT_FALSE(SystemMonitor::parseMemoryInfo("MemTotal: 0 kB\nMemAvailable: 0 kB\n"));
}

TEST(SystemMonitorTest, RejectsInvalidGpuPercentages) {
    EXPECT_EQ(SystemMonitor::parsePercent(" 0\n"), 0);
    EXPECT_EQ(SystemMonitor::parsePercent("100"), 100);
    EXPECT_FALSE(SystemMonitor::parsePercent("N/A"));
    EXPECT_FALSE(SystemMonitor::parsePercent("-1"));
    EXPECT_FALSE(SystemMonitor::parsePercent("101"));
    EXPECT_FALSE(SystemMonitor::parsePercent("12%"));
}

TEST(SystemMonitorTest, ReadsLiveCpuAndMemory) {
    int argc = 1;
    char name[] = "system-monitor-test";
    char* argv[] = {name, nullptr};
    QCoreApplication app(argc, argv);
    SystemMonitor monitor;
    EXPECT_GT(monitor.memoryTotalKiB(), 0);
    EXPECT_LE(monitor.memoryUsedKiB(), monitor.memoryTotalKiB());
    QElapsedTimer timer;
    timer.start();
    while (monitor.cpuPercent() < 0 && timer.elapsed() < 5000)
        QTest::qWait(20);
    EXPECT_GE(monitor.cpuPercent(), 0);
    EXPECT_LE(monitor.cpuPercent(), 100);
    EXPECT_GE(monitor.gpuPercent(), -1);
    EXPECT_LE(monitor.gpuPercent(), 100);
    const QString nvidiaSmi = QStandardPaths::findExecutable("nvidia-smi");
    if (!nvidiaSmi.isEmpty()) {
        QProcess probe;
        probe.start(nvidiaSmi, {"--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"});
        const bool finished = probe.waitForFinished(5000);
        if (!finished) {
            probe.kill();
            probe.waitForFinished();
        }
        if (finished && probe.exitCode() == 0 &&
            SystemMonitor::parsePercent(probe.readAllStandardOutput().split('\n').value(0))) {
            timer.restart();
            while (monitor.gpuPercent() < 0 && timer.elapsed() < 5000)
                QTest::qWait(20);
            EXPECT_GE(monitor.gpuPercent(), 0);
        }
    }
}
