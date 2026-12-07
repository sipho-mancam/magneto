#include <gtest/gtest.h>
#include "RecordingManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "AudioDeviceManager.h"
#include <QSignalSpy>

class RecordingManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_deviceManager = new AudioDeviceManager();
        m_capture = new AudioCapture(m_deviceManager);
        m_playback = new Playback(m_deviceManager);
        m_recordingManager = new RecordingManager(m_capture, m_playback, m_deviceManager);
    }

    void TearDown() override {
        delete m_recordingManager;
        delete m_playback;
        delete m_capture;
        delete m_deviceManager;
    }

    AudioDeviceManager* m_deviceManager;
    AudioCapture* m_capture;
    Playback* m_playback;
    RecordingManager* m_recordingManager;
};

TEST_F(RecordingManagerTest, InitialState) {
    EXPECT_FALSE(m_recordingManager->isRecording());
    EXPECT_FALSE(m_recordingManager->isPlayingRecorded());
    EXPECT_FALSE(m_recordingManager->hasRecording());
}

TEST_F(RecordingManagerTest, StartRecordingWithInvalidDeviceFails) {
    bool result = m_recordingManager->startRecording("NonExistentDevice");
    EXPECT_FALSE(result);
    EXPECT_FALSE(m_recordingManager->isRecording());
}

TEST_F(RecordingManagerTest, PlayRecordedWithoutDataFails) {
    // No recording has been made yet
    bool result = m_recordingManager->playRecorded("SomeDevice");
    EXPECT_FALSE(result);
}

TEST_F(RecordingManagerTest, StopPlaybackIsSafe) {
    // Should not crash even if not playing
    m_recordingManager->stopPlayback();
    EXPECT_FALSE(m_recordingManager->isPlayingRecorded());
}
