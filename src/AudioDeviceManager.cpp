#define MINIAUDIO_IMPLEMENTATION
#include "AudioDeviceManager.h"
#include <iostream>

namespace magneto {

AudioDeviceManager::AudioDeviceManager(QObject* parent) : QObject(parent) {
    ma_result result = ma_context_init(NULL, 0, NULL, &m_context);
    if (result != MA_SUCCESS) {
        emit errorOccurred("Failed to initialize MiniAudio context.");
    } else {
        m_contextInitialized = true;
    }
}

AudioDeviceManager::~AudioDeviceManager() {
    if (m_contextInitialized) {
        ma_context_uninit(&m_context);
    }
}

std::vector<AudioDeviceInfo> AudioDeviceManager::listDevices() const {
    return enumerateDevices();
}

QList<QVariantMap> AudioDeviceManager::listDevicesForQml() const {
    auto devices = enumerateDevices();
    QList<QVariantMap> qmlDevices;
    for (const auto& info : devices) {
        QVariantMap map;
        map["name"] = info.name;
        map["type"] = static_cast<int>(info.type);
        map["isDefault"] = info.isDefault;
        qmlDevices.append(map);
    }
    return qmlDevices;
}

ma_context* AudioDeviceManager::getContext() {
    return m_contextInitialized ? &m_context : nullptr;
}

void AudioDeviceManager::refreshDevices() {
    emit devicesChanged();
}

std::vector<AudioDeviceInfo> AudioDeviceManager::enumerateDevices() const {
    std::vector<AudioDeviceInfo> devices;
    if (!m_contextInitialized) {
        return devices;
    }

    ma_device_info* pPlaybackDeviceInfos = nullptr;
    ma_uint32 playbackDeviceCount = 0;
    ma_device_info* pCaptureDeviceInfos = nullptr;
    ma_uint32 captureDeviceCount = 0;

    // Get playback devices
    ma_result result = ma_context_get_devices(&m_context, &pPlaybackDeviceInfos, &playbackDeviceCount, nullptr, nullptr);
    if (result == MA_SUCCESS) {
        for (ma_uint32 i = 0; i < playbackDeviceCount; ++i) {
            AudioDeviceInfo info;
            info.id = pPlaybackDeviceInfos[i].id;
            info.name = QString::fromLocal8Bit(pPlaybackDeviceInfos[i].name);
            info.type = DeviceType::Playback;
            info.isDefault = false; 
            devices.push_back(info);
        }
    }

    // Get capture devices
    result = ma_context_get_devices(&m_context, nullptr, nullptr, &pCaptureDeviceInfos, &captureDeviceCount);
    if (result == MA_SUCCESS) {
        for (ma_uint32 i = 0; i < captureDeviceCount; ++i) {
            AudioDeviceInfo info;
            info.id = pCaptureDeviceInfos[i].id;
            info.name = QString::fromLocal8Bit(pCaptureDeviceInfos[i].name);
            info.type = DeviceType::Capture;
            info.isDefault = false;
            devices.push_back(info);
        }
    }

    return devices;
}

} // namespace magneto
