#pragma once

#include <vector>
#include <string>
#include <memory>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include "miniaudio.h"

namespace magneto {

// Enum to distinguish device types
enum class DeviceType {
    Capture,
    Playback,
    Unknown
};

// Structure to hold device information
struct AudioDeviceInfo {
    ma_device_id id;
    QString name;
    DeviceType type;
    bool isDefault = false;
};

class AudioDeviceManager : public QObject {
    Q_OBJECT
public:
    explicit AudioDeviceManager(QObject* parent = nullptr);
    ~AudioDeviceManager() override;

    /**
     * @brief Scans the system for all available audio devices (capture and playback).
     * @return A list of device information as QVariantMaps for easy use in QML.
     */
    Q_INVOKABLE std::vector<AudioDeviceInfo> listDevices() const;
    Q_INVOKABLE QList<QVariantMap> listDevicesForQml() const;

    /**
     * @brief Gets the underlying MiniAudio context.
     * @return A pointer to the initialized context, or nullptr on failure.
     */
    ma_context* getContext();

    /**
     * @brief Refreshes the device list.
     */
    Q_INVOKABLE void refreshDevices();

signals:
    void devicesChanged();
    void errorOccurred(const QString& error);

private:
    // Private helper to perform device enumeration
    std::vector<AudioDeviceInfo> enumerateDevices() const;

    mutable ma_context m_context;
    bool m_contextInitialized = false;
};

} // namespace magneto

