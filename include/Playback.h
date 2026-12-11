#pragma once

#include <QObject>
#include <QString>
#include <atomic>
#include <vector>
#include "miniaudio.h"

namespace magneto {

class AudioDeviceManager;

class Playback : public QObject {
    Q_OBJECT
public:
    explicit Playback(AudioDeviceManager* deviceManager, QObject* parent = nullptr);
    ~Playback() override;

    /**
     * @brief Starts the audio playback process on the specified device.
     * @param deviceName The name of the device to use for playback.
     * @return true on successful start, false otherwise.
     */
    Q_INVOKABLE bool startPlayback(const QString& deviceName);

    /**
     * @brief Stops the audio playback process.
     */
    Q_INVOKABLE void stopPlayback();

    /**
     * @brief Checks if playback is currently active.
     * @return true if playback is active, false otherwise.
     */
    Q_INVOKABLE bool isPlaying() const { return m_playingActive.load(); }

    /**
     * @brief Sets the audio data to be played.
     * @param data A vector of float samples (PCM).
     * @param sampleRate The sample rate of the audio data.
     * @param channels The number of channels.
     */
    Q_INVOKABLE void setAudioData(const std::vector<float>& data, uint32_t sampleRate, uint16_t channels);

signals:
    void playbackStarted();
    void playbackStopped();
    void errorOccurred(const QString& error);

private:
    bool reportFailure(const QString& message, ma_result result = MA_SUCCESS);
    AudioDeviceManager* m_deviceManager;
    std::atomic<bool> m_playingActive;

    std::vector<float> m_audioBuffer;
    uint32_t m_sampleRate = 0;
    uint16_t m_channels = 0;
    size_t m_currentFrame = 0;

    ma_device m_device;
    bool m_deviceInitialized = false;

    static void onPlaybackCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);
};

} // namespace magneto

