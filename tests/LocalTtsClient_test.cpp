#include "LocalTtsClient.h"
#include "SpeechOutput.h"
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "RecordingManager.h"
#include "SttWorker.hpp"
#include <gtest/gtest.h>
#include <QCoreApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QDir>

namespace {
class LocalTtsClientTest : public ::testing::Test {
protected:
    int argc = 1;
    char name[15] = "local-tts-test";
    char* argv[2] = {name, nullptr};
    QCoreApplication app{argc, argv};
};
}

TEST_F(LocalTtsClientTest, ReportsMissingModelAndFailedRequest) {
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    magneto::LocalTtsClient client(directory.filePath("missing.gguf"));
    QSignalSpy errors(&client, &magneto::LocalTtsClient::errorOccurred);
    client.startHealthMonitoring();
    QTRY_COMPARE_WITH_TIMEOUT(client.serviceStatus(),
                              magneto::SpeechSynthesizer::ServiceStatus::Unavailable, 5000);
    EXPECT_TRUE(client.serviceDetail().contains("not found"));
    client.speak("Hello.");
    QTRY_COMPARE_WITH_TIMEOUT(errors.size(), 1, 5000);
    EXPECT_TRUE(errors.at(0).at(0).toString().contains("not found"));
}

TEST_F(LocalTtsClientTest, CancelsQueuedRequestWithoutDeliveringAudio) {
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    magneto::LocalTtsClient client(directory.filePath("missing.gguf"));
    QSignalSpy errors(&client, &magneto::LocalTtsClient::errorOccurred);
    QSignalSpy audio(&client, &magneto::LocalTtsClient::audioReceived);
    client.speak("Hello.");
    client.cancel();
    QTRY_COMPARE_WITH_TIMEOUT(client.serviceStatus(),
                              magneto::SpeechSynthesizer::ServiceStatus::Unavailable, 5000);
    QTest::qWait(50);
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_TRUE(audio.isEmpty());
}

TEST_F(LocalTtsClientTest, SynthesizesAndPlaysLocalModelOutput) {
    const QString model = qEnvironmentVariable("MAGNETO_TEST_TTS_MODEL");
    if (model.isEmpty())
        GTEST_SKIP() << "Set MAGNETO_TEST_TTS_MODEL to a Kokoro GGUF model.";
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString previous = QDir::currentPath();
    ASSERT_TRUE(QDir::setCurrent(directory.path()));
    struct RestoreDirectory {
        QString path;
        ~RestoreDirectory() { QDir::setCurrent(path); }
    } restore{previous};
    const QString whisperModel = qEnvironmentVariable("MAGNETO_TEST_WHISPER_MODEL");
    std::unique_ptr<SttWorker> stt;
    if (!whisperModel.isEmpty()) {
        stt = std::make_unique<SttWorker>(whisperModel);
        QString text;
        QString error;
        ASSERT_TRUE(stt->transcribe(std::vector<float>(magneto::AudioCapture::sampleRate, 0.0f), text, error))
            << error.toStdString();
    }
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    auto* client = new magneto::LocalTtsClient(model);
    bool paused = false;
    bool nonzero = false;
    QObject::connect(client, &magneto::LocalTtsClient::audioReceived, client,
                     [client, &paused, &nonzero](const QByteArray& data) {
        for (char byte : data)
            nonzero = nonzero || byte != 0;
        if (!paused) {
            paused = true;
            client->setPaused(true);
            QTimer::singleShot(100, client, [client]() { client->setPaused(false); });
        }
    });
    magneto::SpeechOutput output(client, &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    QSignalSpy played(&output, &magneto::SpeechOutput::playbackActiveChanged);
    output.beginResponse(1);
    output.appendResponse(1, "Hello from Magneto.");
    output.finishResponse(1);
    QTRY_VERIFY_WITH_TIMEOUT(!output.active(), 120000);
    ASSERT_TRUE(errors.isEmpty()) << output.outputError().toStdString();
    ASSERT_GE(played.size(), 2);
    EXPECT_TRUE(played.at(0).at(0).toBool());
    EXPECT_FALSE(played.last().at(0).toBool());
    EXPECT_TRUE(paused);
    EXPECT_TRUE(nonzero);
    EXPECT_FALSE(QDir("audio_chunks").exists());
}
