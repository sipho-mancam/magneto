#pragma once

#include "SpeechSegmenter.h"
#include "CommandListModel.h"
#include <QObject>
#include <QList>
#include <QString>
#include <cstdint>

class SttEngine;

namespace magneto {

class AudioCapture;
class Playback;

class LiveTranscription : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged)
    Q_PROPERTY(bool commandActive READ commandActive NOTIFY commandActiveChanged)
    Q_PROPERTY(QAbstractItemModel* commandModel READ commandModel CONSTANT)

public:
    LiveTranscription(AudioCapture* capture, Playback* playback, SttEngine* stt, QObject* parent = nullptr);
    ~LiveTranscription() override;
    bool listening() const { return m_listening; }
    bool commandActive() const { return m_commandActive; }
    QAbstractItemModel* commandModel() { return &m_commands; }
    CommandListModel* commandListModel() { return &m_commands; }
    Q_INVOKABLE bool start(const QString& device);
    Q_INVOKABLE void stop();
    void setSpeechPlaybackActive(bool active);

signals:
    void listeningChanged();
    void commandActiveChanged();
    void commandStarted();
    void commandEnded();
    void commandCancelled();
    void errorOccurred(const QString& error);

private:
    void onAudio(const QList<float>& data);
    void handleEvents(std::vector<SpeechSegmenter::Event> events);
    void cancelCommand();
    void abortListening();
    AudioCapture* m_capture;
    Playback* m_playback;
    SttEngine* m_stt;
    SpeechSegmenter m_segmenter;
    CommandListModel m_commands;
    int m_activeCommand = -1;
    bool m_listening = false;
    bool m_stopping = false;
    bool m_commandActive = false;
    bool m_speechSuppressed = false;
    std::uint64_t m_speechGeneration = 0;
    std::uint64_t m_session = 0;
};

} // namespace magneto
