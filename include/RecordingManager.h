#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <vector>
#include <atomic>

namespace magneto {

class AudioCapture;
class Playback;
class AudioDeviceManager;

class RecordingManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isRecording READ isRecording NOTIFY recordingStatusChanged)
    Q_PROPERTY(bool isPlayingRecorded READ isPlayingRecorded NOTIFY playbackStatusChanged)
    Q_PROPERTY(bool hasRecording READ hasRecording NOTIFY recordingStatusChanged)

public:
    explicit RecordingManager(AudioCapture* capture, Playback* playback, AudioDeviceManager* deviceManager, QObject* parent = nullptr);
    ~RecordingManager() override = default;

    /**
     * @brief Starts recording audio from the specified device.
     * Stops any ongoing playback and clears previous recordings.
     * @param deviceName The name of the capture device.
     * @return true on successful start, false otherwise.
     */
    Q_INVOKABLE bool startRecording(const QString& deviceName);

    /**
     * @brief Stops the current recording and stops audio capture.
     */
    Q_INVOKABLE void stopRecording();

    /**
     * @brief Toggles the recording state without affecting the audio capture device.
     * Useful when audio capture is already running (e.g., for VAD).
     * @param active True to start recording, false to stop.
     */
    Q_INVOKABLE void setRecording(bool active);

    /**
     * @brief Plays back the most recent recording.
     * Stops any ongoing capture and playback.
     * @param deviceName The name of the playback device to use.
     * @return true on successful start, false otherwise.
     */
    Q_INVOKABLE bool playRecorded(const QString& deviceName);

    /**
     * @brief Stops any ongoing playback.
     */
    Q_INVOKABLE void stopPlayback();

    bool isRecording() const { return m_isRecording; }
    bool isPlayingRecorded() const { return m_isPlayingRecorded; }
    bool hasRecording() const { return !m_recordedData.empty(); }

signals:
    void recordingStatusChanged();
    void playbackStatusChanged();
    void errorOccurred(const QString& error);
    void recordingFinished(const std::vector<float>& data);
    void manualRecordingFinished(const std::vector<float>& data);

private slots:
    void handleAudioCaptured(const QList<float>& data);
    void handlePlaybackStarted();
    void handlePlaybackStopped();
    void handleCaptureError(const QString& error);
    void handlePlaybackError(const QString& error);

private:
    AudioCapture* m_capture;
    Playback* m_playback;
    AudioDeviceManager* m_deviceManager;

    bool m_isRecording = false;
    bool m_isPlayingRecorded = false;
    std::vector<float> m_recordedData;
};

} // namespace magneto

