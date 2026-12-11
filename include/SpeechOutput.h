#pragma once

#include "SpeechSynthesizer.h"
#include "StreamPlayer.h"
#include <QObject>
#include <QQueue>
#include <QString>
#include <QUrl>
#include <deque>

namespace magneto {

class AudioDeviceManager;
class Playback;
class RecordingManager;

class SpeechOutput : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString deviceName READ deviceName WRITE setDeviceName NOTIFY deviceNameChanged)
    Q_PROPERTY(QString serviceStatus READ serviceStatus NOTIFY serviceStatusChanged)
    Q_PROPERTY(QString serviceDetail READ serviceDetail NOTIFY serviceStatusChanged)
    Q_PROPERTY(QString outputError READ outputError NOTIFY outputErrorChanged)
    Q_PROPERTY(QString currentText READ currentText NOTIFY currentTextChanged)
public:
    SpeechOutput(const QUrl& baseUrl, AudioDeviceManager* devices, Playback* playback,
                 RecordingManager* recording, QObject* parent = nullptr);
    SpeechOutput(SpeechSynthesizer* client, AudioDeviceManager* devices, Playback* playback,
                 RecordingManager* recording, QObject* parent = nullptr);
    bool active() const { return !m_responses.empty() || m_requestActive || m_playerSession; }
    QString deviceName() const { return m_deviceName; }
    QString serviceStatus() const;
    QString serviceDetail() const { return m_client->serviceDetail(); }
    QString outputError() const { return m_outputError; }
    QString currentText() const { return m_currentText; }
    void startHealthMonitoring() { m_client->startHealthMonitoring(); }
    void setDeviceName(const QString& name);
    void beginResponse(int command);
    void appendResponse(int command, const QString& text);
    void finishResponse(int command);
    void failResponse(int command);
    void reset();

signals:
    void activeChanged();
    void deviceNameChanged();
    void serviceStatusChanged();
    void outputErrorChanged();
    void currentTextChanged();
    void speechSegmentStarted();
    void playbackActiveChanged(bool active);
    void errorOccurred(const QString& error);

private:
    struct Response {
        int command;
        QString pending;
        QQueue<QString> segments;
        bool finished = false;
        QString annotationClosers;
        bool separateAfterAnnotation = false;
        bool lineStart = true;
        bool fenceLine = false;
        int openingBackticks = 0;
        QString linePrefix;
        QChar highSurrogate;
        QString htmlTag;
        QString bracketLabel;
        bool awaitingLinkTarget = false;
        bool imageLabel = false;
    };
    Response* findResponse(int command);
    void queueSpeech(Response& response);
    void pump();
    void setCurrentText(const QString& text);
    void failRequest(const QString& error);
    void setOutputError(const QString& error);
    void reportError(const QString& error);
    void fail(const QString& error);

    SpeechSynthesizer* m_client;
    StreamPlayer m_player;
    AudioDeviceManager* m_devices;
    Playback* m_playback;
    RecordingManager* m_recording;
    std::deque<Response> m_responses;
    QString m_deviceName;
    QString m_sessionDeviceName;
    QString m_outputError;
    QString m_currentText;
    QString m_requestText;
    bool m_requestActive = false;
    bool m_playerSession = false;
    bool m_inputFinishing = false;
    bool m_segmentBegun = false;
    int m_sampleRate = 0;
    int m_channels = 0;
    int m_segmentsAhead = 0;
};

} // namespace magneto
