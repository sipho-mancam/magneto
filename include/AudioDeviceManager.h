#pragma once

#include <vector>
#include <string>
#include <memory>
#include "miniaudio.h"

// Enum to distinguish device types
enum class DeviceType {
    Capture,
    Playback,
    Unknown
};

// Structure to hold device information
struct AudioDeviceInfo {
    ma_device_id id;
    std::string name;
    DeviceType type;
    bool isDefault = false;
};

class AudioDeviceManager {
public:
    AudioDeviceManager();
    ~AudioDeviceManager();

    /**
     * @brief Scans the system for all available audio devices (capture and playback).
     * @return A vector of AudioDeviceInfo structures.
     */
    std::vector<AudioDeviceInfo> listDevices() const;

    /**
     * @brief Gets the underlying MiniAudio context.
     * @return A pointer to the initialized context, or nullptr on failure.
     */
    ma_context* getContext();

private:
    // Private helper to perform device enumeration
    std::vector<AudioDeviceInfo> enumerateDevices() const;

    ma_context m_context;
    bool m_contextInitialized = false;
};