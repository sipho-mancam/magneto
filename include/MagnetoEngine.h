#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include "AudioCapture.h"
#include "VADManager.h"
#include "RecordingManager.h"
#include "OllamaClient.h"
#include "Playback.h"
#include "AudioDeviceManager.h"

namespace magneto {

/**
 * @brief Orchestrates the main Magneto workflow: 
 * Listen -> Detect Speech -> Record -> (STT) -> (Ollama) -> (TTS) -> Playback.
 */
class MagnetoEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isListening READ isListening NOTIFY listeningStatusChanged)
    Q_PROPERTY(bool isProcessing READ isProcessing NOTIFY processingStatusChanged)

public:
    explicit MagnetoEngine(AudioDeviceManager* deviceManager,
                           AudioCapture* capture,
                           RecordingManager* recordingManager,
                           Playback* playback,
                           OllamaClient* ollamaClient,
                           QObject* parent = nullptr);
    ~MagnetoEngine() override;

    /**
     * @brief Starts the engine (starts listening to audio).
     * @param captureDevice The name of the capture device.
     * @return true if successful.
     */
    Q_INVOKABLE bool start(const QString& captureDevice);

    /**
     * @brief Stops the engine.
     */
    Q_INVOKABLE void stop();

    bool isListening() const { return m_isListening; }
    bool isProcessing() const { return m_isProcessing; }

signals:
    void listeningStatusChanged();
    void processingStatusChanged();
    void statusMessage(const QString& message);
    void errorOccurred(const QString& error);

private slots:
    void onAudioCaptured(const QList<float>& data);
    void processRecordedAudio(const std::vector<float>& data);

private:
    void handleSpeechDetection(bool isSpeech);

    AudioDeviceManager* m_deviceManager;
    AudioCapture* m_capture;
    RecordingManager* m_recordingManager;
    Playback* m_playback;
    OllamaClient* m_ollamaClient;

    VADManager m_vad;
    
    bool m_isListening = false;
    bool m_isProcessing = false;
    bool m_isCurrentlyRecording = false;

    // For state management
    QString m_activeCaptureDevice;
    QString m_activePlaybackDevice;
};

} // namespace magneto
