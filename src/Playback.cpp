#include "Playback.h"
#include "AudioDeviceManager.h"
#include "miniaudio.h"
#include <spdlog/spdlog.h>
#include <iostream>
#include <algorithm>

namespace magneto {

Playback::Playback(AudioDeviceManager* deviceManager, QObject* parent)
    : QObject(parent), m_deviceManager(deviceManager), m_playingActive(false), m_deviceInitialized(false) {
}

Playback::~Playback() {
    stopPlayback();
}

bool Playback::reportFailure(const QString& message, ma_result result) {
    if (result == MA_SUCCESS)
        spdlog::error("Playback failed: {}", message.toStdString());
    else
        spdlog::error("Playback failed: {} ({})", message.toStdString(), ma_result_description(result));
    emit errorOccurred(message);
    return false;
}

bool Playback::startPlayback(const QString& deviceName) {
    if (m_playingActive.load()) {
        spdlog::warn("Playback was not started: playback is already running.");
        return false;
    }

    if (!m_deviceManager)
        return reportFailure("AudioDeviceManager is null.");

    if (m_audioBuffer.empty())
        return reportFailure("No audio data set for playback.");

    ma_context* context = m_deviceManager->getContext();
    if (!context)
        return reportFailure("No valid audio context available.");

    // Find the device by name
    std::string targetName = deviceName.toStdString();
    ma_device_id selectedId;
    bool found = false;

    auto devices = m_deviceManager->listDevices();
    for (const auto& info : devices) {
        if (info.name.toStdString() == targetName && info.type == DeviceType::Playback) {
            selectedId = info.id;
            found = true;
            break;
        }
    }

    if (!found)
        return reportFailure("Playback device not found: " + deviceName);

    // Configure the device
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format   = ma_format_f32;
    config.playback.channels = m_channels;
    config.sampleRate        = m_sampleRate;
    config.dataCallback      = Playback::onPlaybackCallback;
    config.pUserData         = this;

    // To use a specific device, we need to set the device ID in the config
    // In miniaudio, ma_device_config has pDeviceID in its playback/capture sub-structs.
    config.playback.pDeviceID = &selectedId;

    const ma_result initResult = ma_device_init(context, &config, &m_device);
    if (initResult != MA_SUCCESS)
        return reportFailure("Failed to initialize playback device.", initResult);
    m_deviceInitialized = true;

    const ma_result startResult = ma_device_start(&m_device);
    if (startResult != MA_SUCCESS) {
        ma_device_uninit(&m_device);
        m_deviceInitialized = false;
        return reportFailure("Failed to start playback device.", startResult);
    }

    m_playingActive.store(true);
    m_currentFrame = 0;
    emit playbackStarted();
    std::cout << "SUCCESS: Playback started on device: " << targetName << std::endl;

    return true;
}

void Playback::stopPlayback() {
    if (m_playingActive.load()) {
        if (m_deviceInitialized) {
            ma_device_stop(&m_device);
            ma_device_uninit(&m_device);
            m_deviceInitialized = false;
        }
        m_playingActive.store(false);
        emit playbackStopped();
        std::cout << "INFO: Playback stopped." << std::endl;
    }
}

void Playback::setAudioData(const std::vector<float>& data, uint32_t sampleRate, uint16_t channels) {
    m_audioBuffer = data;
    m_sampleRate = sampleRate;
    m_channels = channels;
    m_currentFrame = 0;
}

void Playback::onPlaybackCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    Playback* playback = static_cast<Playback*>(pDevice->pUserData);
    if (!playback || !playback->m_playingActive.load()) {
        return;
    }

    float* out = static_cast<float*>(pOutput);
    size_t totalFramesAvailable = playback->m_audioBuffer.size() / playback->m_channels;
    size_t framesToCopy = std::min((size_t)frameCount, totalFramesAvailable - playback->m_currentFrame);

    if (framesToCopy > 0) {
        std::copy(playback->m_audioBuffer.begin() + (playback->m_currentFrame * playback->m_channels),
                  playback->m_audioBuffer.begin() + ((playback->m_currentFrame + framesToCopy) * playback->m_channels),
                  out);
        playback->m_currentFrame += framesToCopy;
    } else {
        // Fill with silence if no more data
        std::fill(out, out + (frameCount * playback->m_channels), 0.0f);
    }
}

} // namespace magneto
