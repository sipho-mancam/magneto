#include <gtest/gtest.h>
#include "Playback.h"
#include "AudioDeviceManager.h"
#include <vector>

class PlaybackTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_deviceManager = new magneto::AudioDeviceManager();
        m_playback = new magneto::Playback(m_deviceManager);
    }

    void TearDown() override {
        delete m_playback;
        delete m_deviceManager;
    }

    magneto::AudioDeviceManager* m_deviceManager;
    magneto::Playback* m_playback;
};

TEST_F(PlaybackTest, InitialStateIsPlayingFalse) {
    EXPECT_FALSE(m_playback->isPlaying());
}

TEST_F(PlaybackTest, SetAudioDataSetsBuffer) {
    std::vector<float> data = {0.0f, 0.5f, 1.0f, -0.5f, -1.0f};
    m_playback->setAudioData(data, 44100, 1);
    // Since we don't have direct access to m_audioBuffer, we can't assert its content directly
    // but we can verify it doesn't crash.
    EXPECT_FALSE(m_playback->isPlaying());
}

TEST_F(PlaybackTest, StartPlaybackWithoutDataFails) {
    // Assuming default device name is empty or non-existent for this test
    bool result = m_playback->startPlayback("");
    EXPECT_FALSE(result);
}

TEST_F(PlaybackTest, StartPlaybackWithDataFailsIfDeviceNotFound) {
    std::vector<float> data = {0.0f, 0.5f};
    m_playback->setAudioData(data, 44100, 1);
    bool result = m_playback->startPlayback("NonExistentDevice");
    EXPECT_FALSE(result);
}
