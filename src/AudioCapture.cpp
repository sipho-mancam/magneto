#include "AudioCapture.h"
#include "AudioDeviceManager.h"
#include "miniaudio.h"
#include <iostream>
#include <algorithm>

namespace magneto {

AudioCapture::AudioCapture(AudioDeviceManager* deviceManager, QObject* parent)
    : QObject(parent), m_deviceManager(deviceManager), m_captureActive(false), m_deviceInitialized(false) {
}

AudioCapture::~AudioCapture() {
    stopCapture();
}

bool AudioCapture::startCapture(const QString& deviceName) {
    if (m_captureActive.load()) {
        std::cout << "Capture is already running." << std::endl;
        return false;
    }

    if (!m_deviceManager) {
        emit errorOccurred("AudioDeviceManager is null.");
        return false;
    }

    ma_context* context = m_deviceManager->getContext();
    if (!context) {
        emit errorOccurred("No valid audio context available.");
        return false;
    }

    // Find the device by name
    std::string targetName = deviceName.toStdString();
    ma_device_id selectedId;
    bool found = false;

    auto devices = m_deviceManager->listDevices();
    for (const auto& info : devices) {
        if (info.name.toStdString() == targetName && info.type == DeviceType::Capture) {
            selectedId = info.id;
            found = true;
            break;
        }
    }

    if (!found) {
        emit errorOccurred("Capture device not found: " + deviceName);
        return false;
    }

    // Configure the device
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format   = ma_format_f32;
    config.capture.channels = 1; // Mono for now
    config.sampleRate        = sampleRate;
    config.dataCallback      = AudioCapture::onCaptureCallback;
    config.pUserData         = this;
    config.capture.pDeviceID = &selectedId;

    if (ma_device_init(context, &config, &m_device) != MA_SUCCESS) {
        emit errorOccurred("Failed to initialize capture device.");
        return false;
    }
    m_deviceInitialized = true;

    if (ma_device_start(&m_device) != MA_SUCCESS) {
        ma_device_uninit(&m_device);
        m_deviceInitialized = false;
        emit errorOccurred("Failed to start capture device.");
        return false;
    }

    m_captureActive.store(true);
    std::cout << "SUCCESS: Capture started on device: " << targetName << std::endl;

    return true;
}

void AudioCapture::stopCapture() {
    if (m_captureActive.load()) {
        if (m_deviceInitialized) {
            ma_device_stop(&m_device);
            ma_device_uninit(&m_device);
            m_deviceInitialized = false;
        }
        m_captureActive.store(false);
        std::cout << "INFO: Capture stopped." << std::endl;
    }
}

void AudioCapture::onCaptureCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    AudioCapture* capture = static_cast<AudioCapture*>(pDevice->pUserData);
    if (!capture || !capture->m_captureActive.load()) {
        return;
    }

    const float* in = static_cast<const float*>(pInput);
    if (in != nullptr && frameCount > 0) {
        QList<float> dataList;
        dataList.reserve(frameCount);
        for (ma_uint32 i = 0; i < frameCount; ++i) {
            dataList.append(in[i]);
        }
        // std::cout << "Capture callback: " << frameCount << " samples" << std::endl;
        emit capture->audioCaptured(dataList);
    }
}

} // namespace magneto
