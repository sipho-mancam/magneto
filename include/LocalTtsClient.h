#pragma once

#include "SpeechSynthesizer.h"
#include <QThread>
#include <atomic>

namespace magneto {

class LocalTtsClient : public SpeechSynthesizer {
    Q_OBJECT
public:
    explicit LocalTtsClient(const QString& modelPath, QObject* parent = nullptr);
    ~LocalTtsClient() override;
    void speak(const QString& text) override;
    void cancel() override;
    void setPaused(bool paused) override;
    void startHealthMonitoring() override;
    ServiceStatus serviceStatus() const override { return m_status; }
    QString serviceDetail() const override { return m_detail; }

private:
    void deliver();
    void setStatus(ServiceStatus status, const QString& detail);

    QThread m_thread;
    QObject* m_worker;
    QString m_modelPath;
    ServiceStatus m_status = ServiceStatus::Checking;
    QString m_detail = "Checking local speech model.";
    QByteArray m_audio;
    qsizetype m_offset = 0;
    std::atomic<quint64> m_generation{0};
    bool m_busy = false;
    bool m_paused = false;
    bool m_loadStarted = false;
};

} // namespace magneto
