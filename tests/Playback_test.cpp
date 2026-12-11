#include <gtest/gtest.h>
#include "Playback.h"
#include "AudioDeviceManager.h"
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>
#include <sstream>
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

TEST_F(PlaybackTest, LogsPlaybackStartFailures) {
    std::ostringstream logs;
    struct RestoreLogger {
        std::shared_ptr<spdlog::logger> original;
        ~RestoreLogger() { spdlog::set_default_logger(original); }
    } restore{spdlog::default_logger()};
    auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(logs);
    auto logger = std::make_shared<spdlog::logger>("playback-test", sink);
    logger->set_pattern("%v");
    spdlog::set_default_logger(logger);
    EXPECT_FALSE(m_playback->startPlayback(""));
    m_playback->setAudioData({0.0f}, 44100, 1);
    EXPECT_FALSE(m_playback->startPlayback("NonExistentDevice"));
    EXPECT_NE(logs.str().find("Playback failed: No audio data set for playback."), std::string::npos);
    EXPECT_NE(logs.str().find("Playback failed: Playback device not found: NonExistentDevice"), std::string::npos);
}
