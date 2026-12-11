#include <gtest/gtest.h>
#include "SttWorker.hpp"
#include <QFile>
#include <miniaudio.h>

TEST(SttWorkerTest, RejectsEmptyAudio) {
    QString text = "old";
    QString error;
    EXPECT_FALSE(SttWorker("missing.bin").transcribe({}, text, error));
    EXPECT_TRUE(text.isEmpty());
    EXPECT_FALSE(error.isEmpty());
}

TEST(SttWorkerTest, ReportsMissingModel) {
    QString text;
    QString error;
    EXPECT_FALSE(SttWorker("/nonexistent/magneto-model.bin").transcribe(std::vector<float>(44100), text, error));
    EXPECT_TRUE(error.contains("model"));
}

TEST(SttWorkerTest, TranscribesSampleWhenFixtureIsProvided) {
    const QByteArray model = qgetenv("MAGNETO_TEST_WHISPER_MODEL");
    const QByteArray sample = qgetenv("MAGNETO_TEST_SPEECH_WAV");
    if (model.isEmpty() || sample.isEmpty()) {
        GTEST_SKIP() << "Set MAGNETO_TEST_WHISPER_MODEL and MAGNETO_TEST_SPEECH_WAV for real inference.";
    }
    ma_decoder decoder;
    auto config = ma_decoder_config_init(ma_format_f32, 1, 44100);
    ASSERT_EQ(ma_decoder_init_file(sample.constData(), &config, &decoder), MA_SUCCESS);
    std::vector<float> audio;
    float buffer[4096];
    ma_uint64 count = 0;
    do {
        const ma_result result = ma_decoder_read_pcm_frames(&decoder, buffer, 4096, &count);
        ASSERT_TRUE(result == MA_SUCCESS || result == MA_AT_END);
        audio.insert(audio.end(), buffer, buffer + count);
    } while (count != 0);
    ma_decoder_uninit(&decoder);
    QString text;
    QString error;
    ASSERT_TRUE(SttWorker(QFile::decodeName(model)).transcribe(audio, text, error)) << error.toStdString();
    EXPECT_TRUE(text.contains("country", Qt::CaseInsensitive)) << text.toStdString();
}
