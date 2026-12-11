#pragma once

#include "SpeechSynthesizer.h"
#include <QString>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

namespace magneto {

class ChatterboxClient : public SpeechSynthesizer {
    Q_OBJECT
public:
    explicit ChatterboxClient(const QUrl& baseUrl, QObject* parent = nullptr);
    void speak(const QString& text) override;
    void cancel() override;
    void setPaused(bool paused) override;
    void startHealthMonitoring() override;
    void checkHealth();
    ServiceStatus serviceStatus() const override { return m_serviceStatus; }
    QString serviceDetail() const override { return m_serviceDetail; }

private:
    void readAvailable();
    void finishReply();
    void processEvent(const QByteArray& data);
    void fail(const QString& error);
    void setServiceStatus(ServiceStatus status, const QString& detail);

    QUrl m_baseUrl;
    QNetworkAccessManager* m_network;
    QNetworkReply* m_reply = nullptr;
    QNetworkReply* m_healthReply = nullptr;
    QTimer m_healthTimer;
    QByteArray m_healthData;
    bool m_healthTooLarge = false;
    ServiceStatus m_serviceStatus = ServiceStatus::Checking;
    QString m_serviceDetail = "Checking Chatterbox service.";
    QByteArray m_buffer;
    QByteArray m_eventData;
    bool m_failed = false;
    bool m_formatSeen = false;
    bool m_audioSeen = false;
    bool m_done = false;
    bool m_paused = false;
    bool m_reading = false;
    bool m_replyFinished = false;
    bool m_eofHandled = false;
};

} // namespace magneto
