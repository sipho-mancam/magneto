#include <gtest/gtest.h>
#include "VADManager.h"
#include "SignalUtils.h"
#include <vector>
#include <cmath>
#include <Eigen/Dense>
#include <random>
#include <iostream>

class VADManagerTest : public ::testing::Test {
protected:
    magneto::VADManager::Config config;

    void SetUp() override {
        config.sampleRate = 16000.0f;
        config.energyThreshold = 0.01f;
        config.zcrThresholdLow = 0.05f;
        config.zcrThresholdHigh = 0.5f;
        config.minSpeechFrames = 3;
        config.hangoverFrames = 3;
        config.frameSize = 512;
    }

    std::vector<float> generateSilence(size_t count) {
        return std::vector<float>(count, 0.0f);
    }

    std::vector<float> generateSineWave(size_t count, float freq, float amp) {
        std::vector<float> samples(count);
        for (size_t i = 0; i < count; ++i) {
            samples[i] = amp * std::sin(2.0f * M_PI * freq * i / config.sampleRate);
        }
        return samples;
    }
};

TEST_F(VADManagerTest, DetectsSilence) {
    magneto::VADManager vad(config);
    auto silence = generateSilence(config.frameSize);
    
    for (int i = 0; i < 10; ++i) {
        vad.process(silence.data(), silence.size());
    }
    
    EXPECT_FALSE(vad.isSpeech());
    EXPECT_EQ(vad.getState(), magneto::VADManager::State::SILENCE);
}

TEST_F(VADManagerTest, DetectsSpeech) {
    magneto::VADManager vad(config);
    auto speech = generateSineWave(config.frameSize, 1000.0f, 0.1f);
    
    // It takes minSpeechFrames to trigger
    for (int i = 0; i < config.minSpeechFrames - 1; ++i) {
        vad.process(speech.data(), speech.size());
        EXPECT_FALSE(vad.isSpeech());
    }
    
    vad.process(speech.data(), speech.size());
    EXPECT_TRUE(vad.isSpeech());
    EXPECT_EQ(vad.getState(), magneto::VADManager::State::SPEECH);
}

TEST_F(VADManagerTest, HangoverWorks) {
    magneto::VADManager vad(config);
    auto speech = generateSineWave(config.frameSize, 1000.0f, 0.1f);
    auto silence = generateSilence(config.frameSize);
    
    // Trigger speech
    for (int i = 0; i < config.minSpeechFrames; ++i) {
        vad.process(speech.data(), speech.size());
    }

    ASSERT_TRUE(vad.isSpeech());

    // Start silence
    for (int i = 0; i < config.hangoverFrames - 1; ++i) {
        vad.process(silence.data(), silence.size());
        EXPECT_TRUE(vad.isSpeech()); // Should still be speech due to hangover
    }

    // After hangover frames
    vad.process(silence.data(), silence.size());
    EXPECT_FALSE(vad.isSpeech());
    EXPECT_EQ(vad.getState(), magneto::VADManager::State::SILENCE);
}

TEST_F(VADManagerTest, ExposesActivityDuringSpeechHangover) {
    magneto::VADManager vad(config);
    auto voice = generateSineWave(config.frameSize, 1000.0f, 0.1f);
    auto silence = generateSilence(config.frameSize);
    for (int i = 0; i < config.minSpeechFrames; ++i)
        vad.process(voice.data(), voice.size());
    ASSERT_TRUE(vad.hasSpeechActivity());
    EXPECT_TRUE(vad.process(silence.data(), silence.size()));
    EXPECT_FALSE(vad.hasSpeechActivity());
    vad.reset();
    EXPECT_FALSE(vad.hasSpeechActivity());
}

TEST_F(VADManagerTest, VoiceModelDetectionAtIntervals) {
    magneto::VADManager vad(config);
    
    // We will create a long signal: 
    // [Silence] -> [Voice] -> [Silence] -> [Voice] -> [Silence]
    
    std::vector<float> long_signal;
    
    // 1. Silence (5 frames)
    auto silence = generateSilence(config.frameSize);
    for(int i=0; i<5; ++i) long_signal.insert(long_signal.end(), silence.begin(), silence.end());
    
    // 2. Voice (10 frames) - enough to trigger minSpeechFrames
    auto voice = generateSineWave(config.frameSize, 1000.0f, 0.2f);
    for(int i=0; i<10; ++i) long_signal.insert(long_signal.end(), voice.begin(), voice.end());
    
    // 3. Silence (10 frames) - enough to trigger hangover and then silence
    for(int i=0; i<10; ++i) long_signal.insert(long_signal.end(), silence.begin(), silence.end());
    
    // 4. Voice (10 frames)
    for(int i=0; i<10; ++i) long_signal.insert(long_signal.end(), voice.begin(), voice.end());
    
    // 5. Silence (5 frames)
    for(int i=0; i<5; ++i) long_signal.insert(long_signal.end(), silence.begin(), silence.end());

    bool speech_detected_in_first_voice = false;
    bool speech_detected_in_second_voice = false;
    bool silence_detected_between = false;

    for (size_t i = 0; i < long_signal.size(); i += config.frameSize) {
        bool result = vad.process(&long_signal[i], config.frameSize);
        size_t current_frame = i / config.frameSize;
        
        // First voice starts at frame 5. Speech should be detected after minSpeechFrames (3).
        // So from frame 5+3-1 = 7 (if we count from 0, first speech frame is 5, 6, 7)
        // Wait, if frame 5 is the first speech frame:
        // 5: speech count 1
        // 6: speech count 2
        // 7: speech count 3 -> SPEECH!
        if (current_frame >= 7 && current_frame < 15) {
            if (result) speech_detected_in_first_voice = true;
        } 
        // Silence starts at frame 5 + 10 = 15.
        // Voice ends at 15.
        // Silence frames: 15, 16, 17, 18, 19, 20, 21, 22, 23, 24.
        // Hangover is 3. So it stays speech during 15, 16, 17.
        // At frame 18 it should be silence.
        else if (current_frame >= 18 && current_frame < 25) {
            if (!result) silence_detected_between = true;
        }
        // Second voice starts at frame 15 + 10 = 25.
        // 25: speech count 1
        // 26: speech count 2
        // 27: speech count 3 -> SPEECH!
        else if (current_frame >= 27 && current_frame < 35) {
            if (result) speech_detected_in_second_voice = true;
        }
    }

    std::cout << "First voice detected: " << (speech_detected_in_first_voice ? "YES" : "NO") << std::endl;
    std::cout << "Second voice detected: " << (speech_detected_in_second_voice ? "YES" : "NO") << std::endl;
    std::cout << "Silence detected between: " << (silence_detected_between ? "YES" : "NO") << std::endl;

    EXPECT_TRUE(speech_detected_in_first_voice);
    EXPECT_TRUE(speech_detected_in_second_voice);
    EXPECT_TRUE(silence_detected_between);
}

TEST_F(VADManagerTest, NoisySpeechAndNoiseReduction) {
    magneto::VADManager vad(config);
    size_t fftSize = 512; // Matches config.frameSize
    
    // 1. Generate clean speech signal
    auto speech = magneto::SignalSimulator::generateSpeechLikeSignal(config.sampleRate, config.sampleRate * 2.0f); // 2 seconds
    
    // 2. Generate noise
    auto noise = magneto::SignalSimulator::generateWhiteNoise(0.02f, speech.size()); // Relatively quiet noise
    
    // 3. Mix them
    std::vector<float> noisy_speech(speech.size());
    for(size_t i=0; i<speech.size(); ++i) {
        noisy_speech[i] = speech[i] + noise[i];
    }

    // 4. Test VAD on noisy speech
    // We expect it to detect speech at some point.
    bool detected_noisy = false;
    for (size_t i = 0; i < noisy_speech.size(); i += config.frameSize) {
        if (vad.process(&noisy_speech[i], config.frameSize)) {
            detected_noisy = true;
            break;
        }
    }
    // Note: Depending on noise level and VAD config, this might fail. 
    // But with 0.02 noise and 0.1-0.4 speech, it should be fine.
    EXPECT_TRUE(detected_noisy);

    // 5. Apply Noise Reduction
    magneto::NoiseReducer reducer(fftSize, config.sampleRate);
    
    // Use the first 10 frames of the signal as noise profile (assuming it's silence at the start of generateSpeechLikeSignal? 
    // Actually, generateSpeechLikeSignal doesn't guarantee silence at start.
    // Let's just take a segment of the noise itself for the profile.
    std::vector<float> noise_profile(fftSize * 10);
    for(size_t i=0; i<noise_profile.size(); ++i) noise_profile[i] = noise[i];
    reducer.learnNoiseProfile(noise_profile);

    std::vector<float> cleaned_speech = noisy_speech;
    reducer.reduceNoise(cleaned_speech);

    // 6. Test VAD on cleaned speech
    vad.reset();
    bool detected_cleaned = false;
    for (size_t i = 0; i < cleaned_speech.size(); i += config.frameSize) {
        if (vad.process(&cleaned_speech[i], cleaned_speech.size())) {
            detected_cleaned = true;
            break;
        }
    }
    EXPECT_TRUE(detected_cleaned);
}

