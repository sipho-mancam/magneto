#include "SttEngine.hpp"
#include "SttWorker.hpp"
#include "AudioCapture.h"
#include <QMetaObject>
#include <QThread>
#include <spdlog/spdlog.h>

SttEngine::SttEngine(const QString& modelPath, QObject* parent)
    : QObject(parent), m_modelPath(modelPath) {
    m_workerThread = new QThread;
    m_worker = new SttWorker(m_modelPath);
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_workerThread->start();
}

SttEngine::~SttEngine() {
    m_workerThread->requestInterruption();
    m_workerThread->quit();
    m_workerThread->wait();
    delete m_workerThread;
}

void SttEngine::setError(const QString& error) {
    m_error = error;
    emit errorChanged();
    spdlog::error("STT: {}", error.toStdString());
    emit errorOccurred(error);
}

void SttEngine::setLiveTranscript(bool live) {
    if (m_liveTranscript == live)
        return;
    m_liveTranscript = live;
    emit liveTranscriptChanged();
}

void SttEngine::transcribe(const std::vector<float>& audio) {
    if (processing() || m_live) {
        setError("A transcription is already in progress.");
        return;
    }
    m_error.clear();
    emit errorChanged();
    m_transcription.clear();
    setLiveTranscript(false);
    emit transcriptionChanged();
    if (audio.empty()) {
        setError("No audio was recorded.");
        return;
    }
    m_jobs.push_back({audio, false, -1});
    processNext();
}

bool SttEngine::beginLive() {
    if (processing() || m_live) {
        setError("A transcription is already in progress.");
        return false;
    }
    m_error.clear();
    emit errorChanged();
    m_transcription.clear();
    setLiveTranscript(true);
    emit transcriptionChanged();
    m_live = true;
    return true;
}

bool SttEngine::transcribeLive(std::vector<float> audio, int command) {
    if (!m_live || audio.empty()) {
        setError("Cannot transcribe an empty or inactive live segment.");
        return false;
    }
    constexpr std::size_t maxQueuedSamples = magneto::AudioCapture::sampleRate * 30;
    if (audio.size() > maxQueuedSamples || m_queuedSamples > maxQueuedSamples - audio.size()) {
        setError("Transcription cannot keep up; live listening stopped.");
        return false;
    }
    m_queuedSamples += audio.size();
    m_jobs.push_back({std::move(audio), true, command});
    if (!m_processing)
        processNext();
    return true;
}

void SttEngine::endLive() {
    m_live = false;
}

void SttEngine::processNext() {
    if (m_jobs.empty()) {
        if (m_processing) {
            m_processing = false;
            emit processingChanged();
        }
        return;
    }
    Job job = std::move(m_jobs.front());
    m_jobs.pop_front();
    if (job.append)
        m_queuedSamples -= job.audio.size();
    if (!m_processing) {
        m_processing = true;
        emit processingChanged();
    }
    QMetaObject::invokeMethod(m_worker, [this, job = std::move(job)]() {
        QString text;
        QString error;
        const bool ok = m_worker->transcribe(job.audio, text, error);
        QMetaObject::invokeMethod(this, [this, ok, text, error, append = job.append, command = job.command]() {
            if (ok) {
                if (append && !text.isEmpty() && !m_transcription.isEmpty())
                    m_transcription += ' ';
                if (append)
                    m_transcription += text;
                else
                    m_transcription = text;
                emit transcriptionChanged();
                if (append && command >= 0)
                    emit liveSegmentReady(command, text);
            } else {
                m_jobs.clear();
                m_queuedSamples = 0;
                m_live = false;
                if (append)
                    emit liveQueueFailed(error);
                setError(error);
            }
            processNext();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}
