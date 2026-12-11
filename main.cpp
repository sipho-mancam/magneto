#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "RecordingManager.h"
#include "OllamaClient.h"
#include "MagnetoEngine.h"
#include "SttEngine.hpp"
#include "LiveTranscription.h"
#include "CommandResponder.h"
#include "SpeechOutput.h"
#include "LocalTtsClient.h"
#include "SystemMonitor.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    magneto::SystemMonitor systemMonitor;
    magneto::AudioDeviceManager deviceManager;
    magneto::AudioCapture audioCapture(&deviceManager);
    magneto::Playback playback(&deviceManager);
    magneto::RecordingManager recordingManager(&audioCapture, &playback, &deviceManager);
    magneto::OllamaClient ollamaClient("http://192.168.1.104:11434");
    magneto::MagnetoEngine engine(&deviceManager, &audioCapture, &recordingManager, &playback, &ollamaClient);
    const QString modelPath = qEnvironmentVariable("MAGNETO_WHISPER_MODEL", MAGNETO_DEFAULT_WHISPER_MODEL);
    SttEngine sttEngine(modelPath);
    magneto::LiveTranscription liveTranscription(&audioCapture, &playback, &sttEngine);
    magneto::CommandResponder responder(liveTranscription.commandListModel(), &ollamaClient,
        qEnvironmentVariable("MAGNETO_OLLAMA_MODEL", "gemma4:26b"));
    magneto::SpeechOutput speechOutput(new magneto::LocalTtsClient(
                                         qEnvironmentVariable("MAGNETO_TTS_MODEL", MAGNETO_DEFAULT_TTS_MODEL)),
                                        &deviceManager, &playback, &recordingManager);
    speechOutput.startHealthMonitoring();
    QObject::connect(&responder, &magneto::CommandResponder::responseStarted,
                     &speechOutput, &magneto::SpeechOutput::beginResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseChunk,
                     &speechOutput, &magneto::SpeechOutput::appendResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseFinished,
                     &speechOutput, &magneto::SpeechOutput::finishResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseFailed,
                     &speechOutput, &magneto::SpeechOutput::failResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responsesReset,
                     &speechOutput, &magneto::SpeechOutput::reset);
    QObject::connect(&speechOutput, &magneto::SpeechOutput::playbackActiveChanged,
                     &liveTranscription, &magneto::LiveTranscription::setSpeechPlaybackActive);
    QObject::connect(&recordingManager, &magneto::RecordingManager::manualRecordingFinished,
                     &sttEngine, &SttEngine::transcribe);

    QQmlApplicationEngine engine_qml;

    // Expose objects to QML
    engine_qml.rootContext()->setContextProperty("deviceManager", &deviceManager);
    engine_qml.rootContext()->setContextProperty("systemMonitor", &systemMonitor);
    engine_qml.rootContext()->setContextProperty("audioCapture", &audioCapture);
    engine_qml.rootContext()->setContextProperty("playback", &playback);
    engine_qml.rootContext()->setContextProperty("recordingManager", &recordingManager);
    engine_qml.rootContext()->setContextProperty("magnetoEngine", &engine);
    engine_qml.rootContext()->setContextProperty("sttEngine", &sttEngine);
    engine_qml.rootContext()->setContextProperty("liveTranscription", &liveTranscription);
    engine_qml.rootContext()->setContextProperty("commandResponder", &responder);
    engine_qml.rootContext()->setContextProperty("speechOutput", &speechOutput);

    // Load the main QML view
    const QUrl url(QStringLiteral("qml/main.qml"));

    QObject::connect(&engine_qml, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QGuiApplication::exit(-1); }, Qt::QueuedConnection);

    engine_qml.load(url);

    return app.exec();
}
