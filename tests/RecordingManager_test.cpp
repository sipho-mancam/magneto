#include <gtest/gtest.h>
#include "RecordingManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "AudioDeviceManager.h"
#include <QSignalSpy>

class RecordingManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_deviceManager = new magneto::AudioDeviceManager();
        m_capture = new magneto::AudioCapture(m_deviceManager);
        m_playback = new magneto::Playback(m_deviceManager);
        m_recordingManager = new magneto::RecordingManager(m_capture, m_playback, m_deviceManager);
    }

    void TearDown() override {
        delete m_recordingManager;
        delete m_playback;
        delete m_capture;
        delete m_deviceManager;
    }

    magneto::AudioDeviceManager* m_deviceManager;
    magneto::AudioCapture* m_capture;
    magneto::Playback* m_playback;
    magneto::RecordingManager* m_recordingManager;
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

TEST_F(RecordingManagerTest, ManualStopEmitsCapturedAudioOnce) {
    std::vector<float> received;
    int calls = 0;
    QObject::connect(m_recordingManager, &magneto::RecordingManager::manualRecordingFinished,
                     [&](const std::vector<float>& audio) { received = audio; ++calls; });
    m_recordingManager->setRecording(true);
    emit m_capture->audioCaptured(QList<float>{0.25f, -0.5f});
    m_recordingManager->stopRecording();
    m_recordingManager->stopRecording();
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(received, (std::vector<float>{0.25f, -0.5f}));
}
