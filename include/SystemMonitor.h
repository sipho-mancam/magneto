#pragma once

#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <optional>

namespace magneto {

class SystemMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(int cpuPercent READ cpuPercent NOTIFY metricsChanged)
    Q_PROPERTY(qulonglong memoryUsedKiB READ memoryUsedKiB NOTIFY metricsChanged)
    Q_PROPERTY(qulonglong memoryTotalKiB READ memoryTotalKiB NOTIFY metricsChanged)
    Q_PROPERTY(int gpuPercent READ gpuPercent NOTIFY metricsChanged)

public:
    struct CpuTimes {
        quint64 total;
        quint64 idle;
    };
    struct Memory {
        quint64 usedKiB;
        quint64 totalKiB;
    };

    explicit SystemMonitor(QObject* parent = nullptr);
    ~SystemMonitor() override;

    int cpuPercent() const { return m_cpuPercent; }
    qulonglong memoryUsedKiB() const { return m_memory.usedKiB; }
    qulonglong memoryTotalKiB() const { return m_memory.totalKiB; }
    int gpuPercent() const { return m_gpuPercent; }

    static std::optional<CpuTimes> parseCpuStat(const QByteArray& data);
    static std::optional<int> cpuUsage(const CpuTimes& previous, const CpuTimes& current);
    static std::optional<Memory> parseMemoryInfo(const QByteArray& data);
    static std::optional<int> parsePercent(const QByteArray& data);

signals:
    void metricsChanged();

private:
    void refresh();
    void refreshGpu();
    void finishGpu(int exitCode, QProcess::ExitStatus exitStatus);
    void setGpu(int percent);
    void reportError(QString& previous, const QString& error);

    QTimer m_timer;
    QTimer m_gpuTimeout;
    QProcess m_gpuProcess;
    std::optional<CpuTimes> m_previousCpu;
    int m_cpuPercent = -1;
    Memory m_memory{0, 0};
    int m_gpuPercent = -1;
    bool m_gpuTimedOut = false;
    QString m_nvidiaSmi;
    QString m_cpuError;
    QString m_memoryError;
    QString m_gpuError;
};

} // namespace magneto
