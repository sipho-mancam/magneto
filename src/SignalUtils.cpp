#include "SignalUtils.h"
#include <random>
#include <cmath>
#include <algorithm>

namespace magneto {

std::vector<float> SignalSimulator::generateSineWave(float frequency, float amplitude, float sampleRate, size_t numSamples) {
    std::vector<float> signal(numSamples);
    for (size_t i = 0; i < numSamples; ++i) {
        signal[i] = amplitude * std::sin(2.0f * M_PI * frequency * i / sampleRate);
    }
    return signal;
}

std::vector<float> SignalSimulator::generateWhiteNoise(float amplitude, size_t numSamples) {
    std::vector<float> noise(numSamples);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, amplitude);
    for (size_t i = 0; i < numSamples; ++i) {
        noise[i] = dist(gen);
    }
    return noise;
}

std::vector<float> SignalSimulator::generateSpeechLikeSignal(float sampleRate, size_t numSamples) {
    std::vector<float> signal(numSamples, 0.0f);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    size_t currentSample = 0;
    while (currentSample < numSamples) {
        // Randomly decide how long the next "speech burst" lasts
        size_t burstDuration = static_cast<size_t>(dist(gen) * 0.5f * sampleRate) + (sampleRate * 0.05f); // 50ms to 550ms
        if (currentSample + burstDuration > numSamples) {
            burstDuration = numSamples - currentSample;
        }

        // Randomly decide the frequency of the burst
        float frequency = 300.0f + dist(gen) * 2000.0f; // 300Hz to 2300Hz
        float amplitude = 0.1f + dist(gen) * 0.3f; // 0.1 to 0.4

        std::vector<float> burst = generateSineWave(frequency, amplitude, sampleRate, burstDuration);
        
        for (size_t i = 0; i < burstDuration; ++i) {
            signal[currentSample + i] += burst[i];
        }

        // Move to next burst after some silence
        size_t silenceDuration = static_cast<size_t>(dist(gen) * 0.5f * sampleRate) + (sampleRate * 0.1f); // 100ms to 600ms
        currentSample += burstDuration + silenceDuration;
    }

    return signal;
}

NoiseReducer::NoiseReducer(size_t fftSize, float sampleRate)
    : m_fftSize(fftSize), m_sampleRate(sampleRate) {
    m_noisePowerSpectrum.resize(fftSize / 2 + 1, 0.0f);
}

void NoiseReducer::learnNoiseProfile(const std::vector<float>& noiseSamples) {
    // Use an average of multiple FFTs if possible, but for now, just one
    // Assume noiseSamples size is a multiple of m_fftSize or at least m_fftSize
    size_t numChunks = noiseSamples.size() / m_fftSize;
    if (numChunks == 0) return;

    std::vector<float> avgPowerSpectrum(m_fftSize / 2 + 1, 0.0f);

    for (size_t i = 0; i < numChunks; ++i) {
        std::vector<float> chunk(noiseSamples.begin() + i * m_fftSize, noiseSamples.begin() + (i + 1) * m_fftSize);
        
        // Pad chunk to fftSize if necessary (should be already)
        if (chunk.size() < m_fftSize) {
            chunk.resize(m_fftSize, 0.0f);
        }

        std::vector<std::complex<float>> freqDomain;
        m_fft.fwd(freqDomain, chunk);

        for (size_t j = 0; j <= m_fftSize / 2; ++j) {
            float magnitude = std::abs(freqDomain[j]);
            avgPowerSpectrum[j] += magnitude * magnitude;
        }
    }

    for (size_t j = 0; j <= m_fftSize / 2; ++j) {
        m_noisePowerSpectrum[j] = avgPowerSpectrum[j] / static_cast<float>(numChunks);
    }
}

void NoiseReducer::reduceNoise(std::vector<float>& audio) {
    size_t numChunks = audio.size() / m_fftSize;
    
    for (size_t i = 0; i < numChunks; ++i) {
        std::vector<float> chunk(audio.begin() + i * m_fftSize, audio.begin() + (i + 1) * m_fftSize);
        if (chunk.size() < m_fftSize) chunk.resize(m_fftSize, 0.0f);

        std::vector<std::complex<float>> freqDomain;
        m_fft.fwd(freqDomain, chunk);

        // Spectral Subtraction
        for (size_t j = 0; j <= m_fftSize / 2; ++j) {
            float magnitudeSq = std::norm(freqDomain[j]);
            float newMagnitudeSq = std::max(magnitudeSq - m_noisePowerSpectrum[j], 0.0f);
            
            // To avoid musical noise, we could use a small over-subtraction factor
            // but let's keep it simple for now.
            
            float phase = std::arg(freqDomain[j]);
            float newMagnitude = std::sqrt(newMagnitudeSq);
            
            freqDomain[j] = std::polar(newMagnitude, phase);
            
            // Mirror for real FFT
            if (j > 0 && j < m_fftSize / 2) {
                // Note: For a real-to-complex FFT, the spectrum is symmetric.
                // Eigen::FFT with std::complex<float> output will have the full spectrum.
                // We need to mirror it to get a real signal back.
                // Actually, Eigen::FFT::fwd with std::complex<float> returns N complex numbers.
                // For real input, freqDomain[j] and freqDomain[N-j] are conjugates.
                freqDomain[m_fftSize - j] = std::conj(freqDomain[j]);
            }
        }

        std::vector<float> processedChunk;
        m_fft.inv(processedChunk, freqDomain);
        
        for (size_t j = 0; j < m_fftSize; ++j) {
            audio[i * m_fftSize + j] = processedChunk[j];
        }
    }
}

} // namespace magneto
