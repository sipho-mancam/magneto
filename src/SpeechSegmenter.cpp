#include "SpeechSegmenter.h"
#include "AudioCapture.h"
#include <algorithm>
#include <cmath>

namespace magneto {
namespace {
constexpr std::size_t frameSize = AudioCapture::sampleRate / 100;
constexpr std::size_t prerollSamples = AudioCapture::sampleRate / 5;
constexpr std::size_t chunkSamples = AudioCapture::sampleRate * 4;
constexpr std::size_t minChunkSamples = AudioCapture::sampleRate * 2;
constexpr std::size_t quietFramesForSplit = 15;
constexpr std::size_t commandSilenceSamples = AudioCapture::sampleRate * 2;
constexpr float energyThreshold = 0.005f;

VADManager::Config liveVadConfig() {
    VADManager::Config config;
    config.energyThreshold = energyThreshold;
    config.zcrThresholdLow = 0.003f;
    config.hangoverFrames = 70;
    return config;
}
}

SpeechSegmenter::SpeechSegmenter() : m_vad(liveVadConfig()) {}

std::vector<SpeechSegmenter::Event> SpeechSegmenter::process(const float* samples, std::size_t count) {
    std::vector<Event> ready;
    while (count > 0) {
        const std::size_t n = std::min(count, frameSize - m_frame.size());
        m_frame.insert(m_frame.end(), samples, samples + n);
        samples += n;
        count -= n;
        if (m_frame.size() == frameSize) {
            processFrame(m_frame.data(), m_frame.size(), ready);
            m_frame.clear();
        }
    }
    return ready;
}

void SpeechSegmenter::processFrame(const float* samples, std::size_t count,
                                   std::vector<Event>& ready) {
    float energy = 0.0f;
    for (std::size_t i = 0; i < count; ++i)
        energy += samples[i] * samples[i];
    const bool audible = std::sqrt(energy / static_cast<float>(count)) > energyThreshold;
    m_quietFrames = audible ? 0 : m_quietFrames + 1;
    const bool speech = m_vad.process(samples, count);
    if (!m_commandActive && speech) {
        m_commandActive = true;
        m_commandSilenceSamples = 0;
        ready.push_back({Event::Type::CommandStarted, {}});
    } else if (m_commandActive) {
        if (m_vad.hasSpeechActivity()) {
            m_commandSilenceSamples = 0;
        } else {
            m_commandSilenceSamples += count;
        }
    }
    if (!m_active) {
        m_preroll.insert(m_preroll.end(), samples, samples + count);
        while (m_preroll.size() > prerollSamples)
            m_preroll.pop_front();
        if (speech) {
            m_speech.assign(m_preroll.begin(), m_preroll.end());
            m_preroll.clear();
            m_active = true;
            m_chunkHasVoice = true;
        }
    } else {
        m_speech.insert(m_speech.end(), samples, samples + count);
        m_chunkHasVoice = m_chunkHasVoice || audible;
        if (!speech) {
            if (m_chunkHasVoice)
                ready.push_back({Event::Type::Audio, std::move(m_speech)});
            m_speech.clear();
            m_active = false;
            m_chunkHasVoice = false;
        }
    }
    if (m_active && m_chunkHasVoice &&
        (m_speech.size() >= chunkSamples ||
         (m_speech.size() >= minChunkSamples && m_quietFrames >= quietFramesForSplit))) {
        ready.push_back({Event::Type::Audio, std::move(m_speech)});
        m_speech.clear();
        m_chunkHasVoice = false;
    }
    if (m_commandActive && m_commandSilenceSamples >= commandSilenceSamples) {
        m_commandActive = false;
        m_commandSilenceSamples = 0;
        ready.push_back({Event::Type::CommandEnded, {}});
    }
}

std::vector<SpeechSegmenter::Event> SpeechSegmenter::finish() {
    std::vector<Event> ready;
    if (!m_frame.empty())
        processFrame(m_frame.data(), m_frame.size(), ready);
    if (m_active && m_chunkHasVoice)
        ready.push_back({Event::Type::Audio, std::move(m_speech)});
    reset();
    return ready;
}

void SpeechSegmenter::reset() {
    m_vad.reset();
    m_frame.clear();
    m_preroll.clear();
    m_speech.clear();
    m_active = false;
    m_commandActive = false;
    m_chunkHasVoice = false;
    m_quietFrames = 0;
    m_commandSilenceSamples = 0;
}

} // namespace magneto
