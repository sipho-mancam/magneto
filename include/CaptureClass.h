#pragma once

#include "AudioDeviceManager.h"
#include <atomic>

class CaptureClass : public AudioDeviceManager {
public:
    CaptureClass();
    ~CaptureClass();

    /**
     * @brief Starts the audio capture process on the specified device.
     * @param deviceId The ID of the device to use for capture.
     * @return true on successful start, false otherwise.
     */
    bool startCapture(const std::string& deviceId);

    /**
     * @brief Stops the audio capture process.
     */
    void stopCapture();

    /**
     * @brief Checks if capture is currently active.
     */
    bool isCapturing() const { return captureActive.load(); }

private:
    std::atomic<bool> captureActive;
    ma_context* currentContext; // Pointer to the initialized capture stream context
};