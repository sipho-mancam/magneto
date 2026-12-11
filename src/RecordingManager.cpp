#include "RecordingManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "AudioDeviceManager.h"
#include <spdlog/spdlog.h>
#include <iostream>

namespace magneto {

RecordingManager::RecordingManager(AudioCapture* capture, Playback* playback, AudioDeviceManager* deviceManager, QObject* parent)
    : QObject(parent), m_capture(capture), m_playback(playback), m_deviceManager(deviceManager) {
    
    connect(m_capture, &AudioCapture::audioCaptured, this, &RecordingManager::handleAudioCaptured);
    connect(m_capture, &AudioCapture::errorOccurred, this, &RecordingManager::handleCaptureError);
    
    connect(m_playback, &Playback::playbackStarted, this, &RecordingManager::handlePlaybackStarted);
    connect(m_playback, &Playback::playbackStopped, this, &RecordingManager::handlePlaybackStopped);
    connect(m_playback, &Playback::errorOccurred, this, &RecordingManager::handlePlaybackError);
}

bool RecordingManager::startRecording(const QString& deviceName) {
    if (m_isRecording) return false;

    // Requirement: "if i start capture, it must stop playback and capture only"
    m_playback->stopPlayback();
    m_isPlayingRecorded = false;
    emit playbackStatusChanged();

    m_recordedData.clear();
    
    if (m_capture->isCapturing()) {
        m_isRecording = true;
        emit recordingStatusChanged();
        return true;
    }

    if (m_capture->startCapture(deviceName)) {
        m_isRecording = true;
        emit recordingStatusChanged();
        return true;
    }
    return false;
}

void RecordingManager::stopRecording() {
    if (!m_isRecording) return;

    m_capture->stopCapture();
    m_isRecording = false;
    emit recordingStatusChanged();
    emit manualRecordingFinished(m_recordedData);
}

void RecordingManager::setRecording(bool active) {
    if (m_isRecording == active) return;

    if (active) {
        m_recordedData.clear();
        m_isRecording = true;
    } else {
        m_isRecording = false;
        emit recordingFinished(m_recordedData);
    }
    emit recordingStatusChanged();
}

bool RecordingManager::playRecorded(const QString& deviceName) {
    if (m_recordedData.empty()) {
        spdlog::error("Playback failed: No recorded data to play.");
        emit errorOccurred("No recorded data to play.");
        return false;
    }

    // Requirement: "if i start capture, it must stop playback and capture only"
    // To ensure we don't have conflicting audio streams.
    m_capture->stopCapture();
    if (m_isRecording) {
        m_isRecording = false;
        emit recordingStatusChanged();
    }

    // If already playing, stop it first
    if (m_isPlayingRecorded) {
        m_playback->stopPlayback();
    }

    // Use the recorded data
    // Note: setAudioData takes std::vector<float>
    m_playback->setAudioData(m_recordedData, AudioCapture::sampleRate, 1);
    
    if (m_playback->startPlayback(deviceName)) {
        // m_isPlayingRecorded will be set in handlePlaybackStarted
        return true;
    }
    return false;
}

void RecordingManager::stopPlayback() {
    m_playback->stopPlayback();
}

void RecordingManager::handleAudioCaptured(const QList<float>& data) {
    if (m_isRecording) {
        // Append to the vector
        m_recordedData.insert(m_recordedData.end(), data.begin(), data.end());
    }
}

void RecordingManager::handlePlaybackStarted() {
    m_isPlayingRecorded = true;
    emit playbackStatusChanged();
}

void RecordingManager::handlePlaybackStopped() {
    m_isPlayingRecorded = false;
    emit playbackStatusChanged();
}

void RecordingManager::handleCaptureError(const QString& error) {
    emit errorOccurred("Capture Error: " + error);
}

void RecordingManager::handlePlaybackError(const QString& error) {
    emit errorOccurred("Playback Error: " + error);
}

} // namespace magneto
