#include "MagnetoEngine.h"
#include <iostream>
#include <QTimer>

namespace magneto {

MagnetoEngine::MagnetoEngine(AudioDeviceManager* deviceManager,
                             AudioCapture* capture,
                             RecordingManager* recordingManager,
                             Playback* playback,
                             OllamaClient* ollamaClient,
                             QObject* parent)
    : QObject(parent),
      m_deviceManager(deviceManager),
      m_capture(capture),
      m_recordingManager(recordingManager),
      m_playback(playback),
      m_ollamaClient(ollamaClient),
      m_vad(VADManager::Config()) {

    // Configure VAD
    // Using reasonable defaults for speech detection
    m_vad.reset();
    
    // Connect signals
    connect(m_capture, &AudioCapture::audioCaptured, this, &MagnetoEngine::onAudioCaptured);
    connect(m_recordingManager, &RecordingManager::recordingFinished, this, &MagnetoEngine::processRecordedAudio);
}

MagnetoEngine::~MagnetoEngine() {
    stop();
}

bool MagnetoEngine::start(const QString& captureDevice) {
    if (m_isListening) return true;

    if (m_capture->startCapture(captureDevice)) {
        m_isListening = true;
        m_activeCaptureDevice = captureDevice;
        
        // Find a suitable playback device for later
        auto devices = m_deviceManager->listDevices();
        for (const auto& dev : devices) {
            if (dev.type == DeviceType::Playback) {
                m_activePlaybackDevice = dev.name;
                break;
            }
        }

        emit listeningStatusChanged();
        emit statusMessage("Magneto is listening...");
        return true;
    }

    emit errorOccurred("Failed to start audio capture.");
    return false;
}

void MagnetoEngine::stop() {
    if (!m_isListening) return;

    m_isListening = false;
    m_capture->stopCapture();
    m_recordingManager->stopRecording();
    m_isProcessing = false;

    emit listeningStatusChanged();
    emit processingStatusChanged();
    emit statusMessage("Magneto stopped.");
}

void MagnetoEngine::onAudioCaptured(const QList<float>& data) {
    if (!m_isListening || m_isProcessing) {
        return;
    }

    // 1. Process with VAD
    bool isSpeech = m_vad.process(data.constData(), data.size());

    // 2. Handle State Transitions
    handleSpeechDetection(isSpeech);
}

void MagnetoEngine::handleSpeechDetection(bool isSpeech) {
    if (isSpeech && !m_isCurrentlyRecording && !m_isProcessing) {
        // Speech detected, start recording
        m_isCurrentlyRecording = true;
        m_recordingManager->setRecording(true);
        emit statusMessage("Speech detected. Recording...");
    } else if (!isSpeech && m_isCurrentlyRecording) {
        // Silence detected after speech, stop recording
        m_isCurrentlyRecording = false;
        m_recordingManager->setRecording(false);
        emit statusMessage("Silence detected. Processing...");
    }
}

void MagnetoEngine::processRecordedAudio(const std::vector<float>& data) {
    if (data.empty()) {
        m_isProcessing = false;
        emit processingStatusChanged();
        return;
    }

    m_isProcessing = true;
    emit processingStatusChanged();
    emit statusMessage("Processing audio (STT placeholder)...");

    // Simulate a delay
    QTimer::singleShot(2000, this, [this]() {
        emit statusMessage("LLM processing...");
        
        // Simulate an Ollama call
        m_ollamaClient->generate("gemma4:26b", "Hello, how can I help you today?", false,
            [this](const magneto::OllamaClient::JSON& response) {
                // Handle complete response
            },
            [](const magneto::OllamaClient::JSON& chunk) {
                // Handle stream chunk
            },
            [this](const std::string& error) {
                emit errorOccurred("Ollama error: " + QString::fromStdString(error));
            }
        );

        // Simulate TTS delay
        QTimer::singleShot(1000, this, [this]() {
            emit statusMessage("Playing response...");
            m_isProcessing = false;
            emit processingStatusChanged();
        });
    });
}

} // namespace magneto
