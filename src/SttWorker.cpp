#include "SttWorker.hpp"
#include "AudioCapture.h"
#include <QFile>
#include <QThread>
#include <algorithm>
#include <limits>
#include <memory>
#include <miniaudio.h>
#include <whisper.h>

SttWorker::SttWorker(const QString& modelPath)
    : m_modelPath(modelPath), m_context(nullptr, whisper_free) {}

bool SttWorker::transcribe(const std::vector<float>& audio, QString& text, QString& error) {
    text.clear();
    error.clear();
    if (audio.empty()) {
        error = "No audio was recorded.";
        return false;
    }

    ma_resampler resampler;
    auto config = ma_resampler_config_init(ma_format_f32, 1, magneto::AudioCapture::sampleRate,
                                            WHISPER_SAMPLE_RATE, ma_resample_algorithm_linear);
    if (ma_resampler_init(&config, nullptr, &resampler) != MA_SUCCESS) {
        error = "Failed to initialize the audio resampler.";
        return false;
    }
    ma_uint64 inputFrames = audio.size();
    ma_uint64 outputFrames = 0;
    ma_result result = ma_resampler_get_expected_output_frame_count(&resampler, inputFrames, &outputFrames);
    if (result != MA_SUCCESS || outputFrames == 0 || outputFrames > std::numeric_limits<int>::max()) {
        ma_resampler_uninit(&resampler, nullptr);
        error = "Recording is too short or too long to transcribe.";
        return false;
    }
    std::vector<float> samples(outputFrames);
    result = ma_resampler_process_pcm_frames(&resampler, audio.data(), &inputFrames, samples.data(), &outputFrames);
    ma_resampler_uninit(&resampler, nullptr);
    if (result != MA_SUCCESS || outputFrames == 0) {
        error = "Failed to resample the recording.";
        return false;
    }
    samples.resize(outputFrames);

    if (!m_context) {
        const QByteArray path = QFile::encodeName(m_modelPath);
        m_context.reset(whisper_init_from_file_with_params(path.constData(), whisper_context_default_params()));
        if (!m_context) {
            error = "Failed to load Whisper model: " + m_modelPath;
            return false;
        }
    }

    auto params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    params.n_threads = std::max(1, std::min(4, QThread::idealThreadCount()));
    params.print_progress = false;
    params.print_realtime = false;
    params.print_timestamps = false;
    params.no_context = true;
    params.abort_callback = [](void*) { return QThread::currentThread()->isInterruptionRequested(); };
    if (whisper_full(m_context.get(), params, samples.data(), static_cast<int>(samples.size())) != 0) {
        error = "Whisper transcription failed.";
        return false;
    }
    for (int i = 0; i < whisper_full_n_segments(m_context.get()); ++i) {
        text += QString::fromUtf8(whisper_full_get_segment_text(m_context.get(), i));
    }
    text = text.trimmed();
    return true;
}
