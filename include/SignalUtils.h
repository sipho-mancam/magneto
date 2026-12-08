#pragma once

#include <vector>
#include <complex>
#include <Eigen/Dense>
#include <unsupported/Eigen/FFT>

namespace magneto {

class SignalSimulator {
public:
    /**
     * @brief Generates a sine wave.
     * @param frequency Frequency in Hz.
     * @param amplitude Amplitude of the sine wave.
     * @param sampleRate Sample rate in Hz.
     * @param numSamples Number of samples to generate.
     * @return A vector of float samples.
     */
    static std::vector<float> generateSineWave(float frequency, float amplitude, float sampleRate, size_t numSamples);

    /**
     * @brief Generates white noise.
     * @param amplitude Amplitude (standard deviation) of the noise.
     * @param numSamples Number of samples to generate.
     * @return A vector of float samples.
     */
    static std::vector<float> generateWhiteNoise(float amplitude, size_t numSamples);

    /**
     * @brief Generates a simulated speech signal consisting of bursts of sine waves.
     * @param sampleRate Sample rate in Hz.
     * @param numSamples Total number of samples.
     * @return A vector of float samples.
     */
    static std::vector<float> generateSpeechLikeSignal(float sampleRate, size_t numSamples);
};

class NoiseReducer {
public:
    /**
     * @brief Constructs a NoiseReducer.
     * @param fftSize The size of the FFT window.
     * @param sampleRate The sample rate.
     */
    NoiseReducer(size_t fftSize, float sampleRate);
    
    /**
     * @brief Learns the noise profile from a segment of audio.
     * @param noiseSamples A segment of audio containing only noise.
     */
    void learnNoiseProfile(const std::vector<float>& noiseSamples);

    /**
     * @brief Applies spectral subtraction to reduce noise.
     * @param audio The audio buffer to process (in-place).
     */
    void reduceNoise(std::vector<float>& audio);

private:
    size_t m_fftSize;
    float m_sampleRate;
    Eigen::FFT<float> m_fft;
    std::vector<float> m_noisePowerSpectrum;
};

} // namespace magneto
