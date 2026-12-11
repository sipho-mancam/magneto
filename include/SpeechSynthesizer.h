#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace magneto {

class SpeechSynthesizer : public QObject {
    Q_OBJECT
public:
    enum class ServiceStatus { Checking, Ready, Loading, Unavailable };
    using QObject::QObject;
    virtual void speak(const QString& text) = 0;
    virtual void cancel() = 0;
    virtual void setPaused(bool paused) = 0;
    virtual void startHealthMonitoring() = 0;
    virtual ServiceStatus serviceStatus() const = 0;
    virtual QString serviceDetail() const = 0;

signals:
    void audioFormat(int sampleRate, int channels);
    void audioReceived(const QByteArray& pcm);
    void completed();
    void errorOccurred(const QString& error);
    void serviceStatusChanged();
};

} // namespace magneto
