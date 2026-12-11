#include "LiveTranscription.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "SttEngine.hpp"
#include <QMetaObject>
#include <QTimer>

namespace magneto {

LiveTranscription::LiveTranscription(AudioCapture* capture, Playback* playback, SttEngine* stt, QObject* parent)
    : QObject(parent), m_capture(capture), m_playback(playback), m_stt(stt) {
    connect(m_capture, &AudioCapture::audioCaptured, this, &LiveTranscription::onAudio);
    connect(m_stt, &SttEngine::liveSegmentReady, &m_commands, &CommandListModel::segmentReady);
    connect(m_stt, &SttEngine::liveQueueFailed, &m_commands, &CommandListModel::failPending);
    connect(m_stt, &SttEngine::errorOccurred, this, [this](const QString&) {
        if (m_listening)
            abortListening();
    });
}

LiveTranscription::~LiveTranscription() {
    abortListening();
}

bool LiveTranscription::start(const QString& device) {
    if (m_listening)
        return true;
    if (m_capture->isCapturing() || m_playback->isPlaying() || m_speechSuppressed) {
        emit errorOccurred("Stop recording or playback before starting live transcription.");
        return false;
    }
    if (!m_stt->beginLive())
        return false;
    m_segmenter.reset();
    if (!m_capture->startCapture(device)) {
        m_stt->endLive();
        return false;
    }
    m_commands.clear();
    m_listening = true;
    ++m_session;
    emit listeningChanged();
    return true;
}

void LiveTranscription::onAudio(const QList<float>& data) {
    if (!m_listening || m_speechSuppressed)
        return;
    handleEvents(m_segmenter.process(data.constData(), data.size()));
}

void LiveTranscription::setSpeechPlaybackActive(bool active) {
    const auto generation = ++m_speechGeneration;
    if (active) {
        m_speechSuppressed = true;
        m_segmenter.reset();
        cancelCommand();
    } else {
        QTimer::singleShot(750, this, [this, generation]() {
            if (generation == m_speechGeneration)
                m_speechSuppressed = false;
        });
    }
}

void LiveTranscription::handleEvents(std::vector<SpeechSegmenter::Event> events) {
    for (auto& event : events) {
        if (!m_listening)
            return;
        switch (event.type) {
        case SpeechSegmenter::Event::Type::CommandStarted:
            m_activeCommand = m_commands.startCommand();
            m_commandActive = true;
            emit commandActiveChanged();
            emit commandStarted();
            break;
        case SpeechSegmenter::Event::Type::Audio: {
            const int command = m_activeCommand;
            Q_ASSERT(command >= 0);
            m_commands.segmentQueued(command);
            if (!m_stt->transcribeLive(std::move(event.audio), command)) {
                m_commands.segmentRejected(command, m_stt->error());
                return;
            }
            break;
        }
        case SpeechSegmenter::Event::Type::CommandEnded:
            m_commands.endCommand(m_activeCommand, false);
            m_activeCommand = -1;
            m_commandActive = false;
            emit commandActiveChanged();
            emit commandEnded();
            break;
        }
    }
}

void LiveTranscription::cancelCommand() {
    if (!m_commandActive)
        return;
    m_commands.endCommand(m_activeCommand, true);
    m_activeCommand = -1;
    m_commandActive = false;
    emit commandActiveChanged();
    emit commandCancelled();
}

void LiveTranscription::stop() {
    if (!m_listening || m_stopping)
        return;
    m_stopping = true;
    m_capture->stopCapture();
    const auto session = m_session;
    // Let capture callbacks already queued on this thread arrive before flushing.
    QMetaObject::invokeMethod(this, [this, session]() {
        if (!m_listening || session != m_session)
            return;
        handleEvents(m_segmenter.finish());
        if (!m_listening)
            return;
        cancelCommand();
        m_stt->endLive();
        m_listening = false;
        m_stopping = false;
        emit listeningChanged();
    }, Qt::QueuedConnection);
}

void LiveTranscription::abortListening() {
    if (!m_listening)
        return;
    m_listening = false;
    m_stopping = false;
    ++m_session;
    m_capture->stopCapture();
    m_segmenter.reset();
    cancelCommand();
    m_stt->endLive();
    emit listeningChanged();
}

} // namespace magneto
