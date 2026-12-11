#pragma once

#include <QString>
#include <QList>
#include <atomic>
#include <QObject>
#include "miniaudio.h"

namespace magneto {

class AudioDeviceManager;

class AudioCapture : public QObject {
    Q_OBJECT
public:
    static constexpr unsigned int sampleRate = 44100;
    explicit AudioCapture(AudioDeviceManager* deviceManager, QObject* parent = nullptr);
    ~AudioCapture() override;

    /**
     * @brief Starts the audio capture process on the specified device.
     * @param deviceName The name of the device to use for capture.
     * @return true on successful start, false otherwise.
     */
    Q_INVOKABLE bool startCapture(const QString& deviceName);

    /**
     * @brief Stops the audio capture process.
     */
    Q_INVOKABLE void stopCapture();

    /**
     * @brief Checks if capture is currently active.
     * @return true if capture is active, false otherwise.
     */
    Q_INVOKABLE bool isCapturing() const { return m_captureActive.load(); }

signals:
    void audioCaptured(const QList<float>& data);
    void errorOccurred(const QString& error);

private:
    AudioDeviceManager* m_deviceManager;
    std::atomic<bool> m_captureActive;

    ma_device m_device;
    bool m_deviceInitialized = false;

    static void onCaptureCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);
};

} // namespace magneto

