#include "VADManager.h"
#include <iostream>

namespace magneto {

VADManager::VADManager(const Config& config)
    : m_config(config) {
}

void VADManager::reset() {
    m_currentState = State::SILENCE;
    m_consecutiveSpeechFrames = 0;
    m_consecutiveSilenceFrames = 0;
    m_hasSpeechActivity = false;
}

bool VADManager::process(const float* samples, size_t count) {
    if (count == 0 || samples == nullptr) {
        m_hasSpeechActivity = false;
        return false;
    }

    // 1. Calculate Features
    float sumSquares = 0.0f;
    int zeroCrossings = 0;

    for (size_t i = 0; i < count; ++i) {
        sumSquares += samples[i] * samples[i];
        if (i > 0) {
            // Check for sign change: (s[i] > 0 and s[i-1] < 0) or (s[i] < 0 and s[i-1] > 0)
            if ((samples[i] > 0 && samples[i - 1] < 0) || (samples[i] < 0 && samples[i - 1] > 0)) {
                zeroCrossings++;
            }
        }
    }

    float rms = std::sqrt(sumSquares / static_cast<float>(count));
    float zcr = static_cast<float>(zeroCrossings) / static_cast<float>(count);

    // 2. Evaluate local activity
    // Speech typically has moderate energy and moderate ZCR.
    // Pure silence has very low energy.
    // High frequency noise has very high ZCR.
    // Low frequency hum has very low ZCR.
    m_hasSpeechActivity = (rms > m_config.energyThreshold) &&
                          (zcr > m_config.zcrThresholdLow && zcr < m_config.zcrThresholdHigh);

    // 3. State Machine with Hysteresis
    if (m_currentState == State::SILENCE) {
        if (m_hasSpeechActivity) {
            m_consecutiveSpeechFrames++;
            if (m_consecutiveSpeechFrames >= m_config.minSpeechFrames) {
                m_currentState = State::SPEECH;
                m_consecutiveSilenceFrames = 0;
            }
        } else {
            m_consecutiveSpeechFrames = 0;
        }
    } else if (m_currentState == State::SPEECH) {
        if (!m_hasSpeechActivity) {
            m_consecutiveSilenceFrames++;
            if (m_consecutiveSilenceFrames >= m_config.hangoverFrames) {
                m_currentState = State::SILENCE;
                m_consecutiveSpeechFrames = 0;
            }
        } else {
            m_consecutiveSilenceFrames = 0;
            m_consecutiveSpeechFrames = 0; // Reset speech counter while in speech
        }
    }

    return m_currentState == State::SPEECH;
}

} // namespace magneto
