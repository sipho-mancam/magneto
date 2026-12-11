#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

namespace magneto {

class ChatterboxClient : public QObject {
    Q_OBJECT
public:
    enum class ServiceStatus { Checking, Ready, Loading, Unavailable };

    explicit ChatterboxClient(const QUrl& baseUrl, QObject* parent = nullptr);
    void speak(const QString& text);
    void cancel();
    void setPaused(bool paused);
    void startHealthMonitoring();
    void checkHealth();
    ServiceStatus serviceStatus() const { return m_serviceStatus; }
    QString serviceDetail() const { return m_serviceDetail; }

signals:
    void audioFormat(int sampleRate, int channels);
    void audioReceived(const QByteArray& pcm);
    void completed();
    void errorOccurred(const QString& error);
    void serviceStatusChanged();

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
