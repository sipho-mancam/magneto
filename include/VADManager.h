#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <deque>

namespace magneto {

/**
 * @brief A robust DSP-based Voice Activity Detection (VAD) class.
 * 
 * This class uses a combination of RMS energy and Zero-Crossing Rate (ZCR)
 * with hysteresis and a hangover period to distinguish speech from background noise.
 */
class VADManager {
public:
    struct Config {
        float sampleRate = 44100.0f;
        float energyThreshold = 0.01f;      // RMS threshold
        float zcrThresholdLow = 0.05f;      // Min ZCR for speech
        float zcrThresholdHigh = 0.5f;      // Max ZCR for speech (to avoid high freq noise)
        int minSpeechFrames = 5;           // Min frames to trigger SPEECH
        int hangoverFrames = 15;           // Frames to stay in SPEECH after silence
        size_t frameSize = 512;            // Expected frame size in samples
    };

    enum class State {
        SILENCE,
        SPEECH
    };

    explicit VADManager(const Config& config);
    ~VADManager() = default;

    /**
     * @brief Processes a chunk of audio samples and updates the detection state.
     * @param samples Pointer to the audio data.
     * @param count Number of samples in the chunk.
     * @return true if speech is detected in this chunk, false otherwise.
     */
    bool process(const float* samples, size_t count);

    /**
     * @brief Returns the current detection state.
     */
    State getState() const { return m_currentState; }

    /**
     * @brief Returns true if the current state is SPEECH.
     */
    bool isSpeech() const { return m_currentState == State::SPEECH; }

    bool hasSpeechActivity() const { return m_hasSpeechActivity; }

    /**
     * @brief Resets the VAD state.
     */
    void reset();

private:
    Config m_config;
    State m_currentState = State::SILENCE;
    
    int m_consecutiveSpeechFrames = 0;
    int m_consecutiveSilenceFrames = 0;
    bool m_hasSpeechActivity = false;
    
    // For ZCR and RMS calculation, we might want to keep a small history if frames don't align
    // But for simplicity, we process the provided chunk.
};

} // namespace magneto

