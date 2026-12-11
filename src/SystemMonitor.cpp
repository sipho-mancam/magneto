#include "SystemMonitor.h"
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <limits>
#include <spdlog/spdlog.h>

namespace magneto {

SystemMonitor::SystemMonitor(QObject* parent) : QObject(parent) {
    m_nvidiaSmi = QStandardPaths::findExecutable("nvidia-smi");
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &SystemMonitor::refresh);
    m_gpuTimeout.setSingleShot(true);
    m_gpuTimeout.setInterval(5000);
    connect(&m_gpuTimeout, &QTimer::timeout, this, [this]() {
        m_gpuTimedOut = true;
        reportError(m_gpuError, "nvidia-smi timed out");
        setGpu(-1);
        m_gpuProcess.kill();
    });
    connect(&m_gpuProcess, &QProcess::finished, this, &SystemMonitor::finishGpu);
    connect(&m_gpuProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_gpuTimeout.stop();
            reportError(m_gpuError, "nvidia-smi failed to start: " + m_gpuProcess.errorString());
            setGpu(-1);
        }
    });
    refresh();
    m_timer.start();
}

SystemMonitor::~SystemMonitor() {
    if (m_gpuProcess.state() != QProcess::NotRunning) {
        m_gpuProcess.kill();
        m_gpuProcess.waitForFinished();
    }
}

std::optional<SystemMonitor::CpuTimes> SystemMonitor::parseCpuStat(const QByteArray& data) {
    const auto fields = data.left(data.indexOf('\n')).simplified().split(' ');
    if (fields.size() < 5 || fields[0] != "cpu")
        return std::nullopt;
    CpuTimes times{0, 0};
    for (qsizetype i = 1; i < fields.size() && i <= 8; ++i) {
        bool ok = false;
        const quint64 value = fields[i].toULongLong(&ok);
        if (!ok || value > std::numeric_limits<quint64>::max() - times.total)
            return std::nullopt;
        times.total += value;
        if (i == 4 || i == 5)
            times.idle += value;
    }
    return times;
}

std::optional<int> SystemMonitor::cpuUsage(const CpuTimes& previous, const CpuTimes& current) {
    if (current.total <= previous.total || current.idle < previous.idle)
        return std::nullopt;
    const quint64 total = current.total - previous.total;
    const quint64 idle = current.idle - previous.idle;
    if (idle > total)
        return std::nullopt;
    return qRound(100.0 * static_cast<double>(total - idle) / static_cast<double>(total));
}

std::optional<SystemMonitor::Memory> SystemMonitor::parseMemoryInfo(const QByteArray& data) {
    std::optional<quint64> total;
    std::optional<quint64> available;
    for (const auto& line : data.split('\n')) {
        const auto fields = line.simplified().split(' ');
        if (fields.isEmpty() || (fields[0] != "MemTotal:" && fields[0] != "MemAvailable:"))
            continue;
        if (fields.size() != 3 || fields[2] != "kB")
            return std::nullopt;
        bool ok = false;
        const quint64 value = fields[1].toULongLong(&ok);
        if (!ok)
            return std::nullopt;
        if (fields[0] == "MemTotal:")
            total = value;
        else
            available = value;
    }
    if (!total || !available || *total == 0 || *available > *total)
        return std::nullopt;
    return Memory{*total - *available, *total};
}

std::optional<int> SystemMonitor::parsePercent(const QByteArray& data) {
    bool ok = false;
    const int value = data.trimmed().toInt(&ok);
    if (!ok || value < 0 || value > 100)
        return std::nullopt;
    return value;
}

void SystemMonitor::reportError(QString& previous, const QString& error) {
    if (previous != error && !error.isEmpty())
        spdlog::warn("System monitoring: {}", error.toStdString());
    previous = error;
}

void SystemMonitor::refresh() {
    bool changed = false;
    QFile cpuFile("/proc/stat");
    const bool cpuOpen = cpuFile.open(QIODevice::ReadOnly);
    const auto cpu = cpuOpen ? parseCpuStat(cpuFile.readLine()) : std::nullopt;
    int cpuPercent = -1;
    if (!cpu) {
        reportError(m_cpuError, cpuOpen ? "Invalid /proc/stat" : "Cannot read /proc/stat: " + cpuFile.errorString());
        m_previousCpu.reset();
    } else {
        if (m_previousCpu) {
            const auto usage = cpuUsage(*m_previousCpu, *cpu);
            if (usage) {
                cpuPercent = *usage;
                reportError(m_cpuError, {});
            } else {
                reportError(m_cpuError, "CPU counters did not advance normally");
            }
        }
        m_previousCpu = cpu;
    }
    if (m_cpuPercent != cpuPercent) {
        m_cpuPercent = cpuPercent;
        changed = true;
    }

    QFile memoryFile("/proc/meminfo");
    const bool memoryOpen = memoryFile.open(QIODevice::ReadOnly);
    const auto memory = memoryOpen ? parseMemoryInfo(memoryFile.readAll()) : std::nullopt;
    if (!memory) {
        reportError(m_memoryError, memoryOpen ? "Invalid /proc/meminfo" : "Cannot read /proc/meminfo: " + memoryFile.errorString());
    } else {
        reportError(m_memoryError, {});
    }
    const Memory currentMemory = memory.value_or(Memory{0, 0});
    if (m_memory.usedKiB != currentMemory.usedKiB || m_memory.totalKiB != currentMemory.totalKiB) {
        m_memory = currentMemory;
        changed = true;
    }
    if (changed)
        emit metricsChanged();
    refreshGpu();
}

void SystemMonitor::refreshGpu() {
    if (m_gpuProcess.state() != QProcess::NotRunning)
        return;
    const QDir drm("/sys/class/drm");
    static const QRegularExpression cardName("^card[0-9]+$");
    QString sysfsError;
    for (const auto& card : drm.entryList({"card*"}, QDir::Dirs)) {
        if (!cardName.match(card).hasMatch())
            continue;
        QFile file(drm.filePath(card + "/device/gpu_busy_percent"));
        if (!file.exists())
            continue;
        if (!file.open(QIODevice::ReadOnly)) {
            sysfsError = "Cannot read GPU utilization: " + file.errorString();
            continue;
        }
        const auto usage = parsePercent(file.readAll());
        if (!usage) {
            sysfsError = "Invalid GPU utilization in " + file.fileName();
            continue;
        }
        reportError(m_gpuError, {});
        setGpu(*usage);
        return;
    }
    if (m_nvidiaSmi.isEmpty()) {
        reportError(m_gpuError, sysfsError.isEmpty() ? "GPU utilization is unavailable" : sysfsError);
        setGpu(-1);
        return;
    }
    m_gpuTimedOut = false;
    m_gpuTimeout.start();
    m_gpuProcess.start(m_nvidiaSmi, {"--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"});
}

void SystemMonitor::finishGpu(int exitCode, QProcess::ExitStatus exitStatus) {
    m_gpuTimeout.stop();
    if (m_gpuTimedOut)
        return;
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        const QString details = QString::fromLocal8Bit(m_gpuProcess.readAllStandardError()).trimmed();
        reportError(m_gpuError, "nvidia-smi failed" + (details.isEmpty() ? QString() : ": " + details));
        setGpu(-1);
        return;
    }
    const auto usage = parsePercent(m_gpuProcess.readAllStandardOutput().split('\n').value(0));
    if (!usage) {
        reportError(m_gpuError, "Invalid GPU utilization from nvidia-smi");
        setGpu(-1);
        return;
    }
    reportError(m_gpuError, {});
    setGpu(*usage);
}

void SystemMonitor::setGpu(int percent) {
    if (m_gpuPercent == percent)
        return;
    m_gpuPercent = percent;
    emit metricsChanged();
}

} // namespace magneto
