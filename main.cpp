#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "RecordingManager.h"
#include "OllamaClient.h"
#include "MagnetoEngine.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    magneto::AudioDeviceManager deviceManager;
    magneto::AudioCapture audioCapture(&deviceManager);
    magneto::Playback playback(&deviceManager);
    magneto::RecordingManager recordingManager(&audioCapture, &playback, &deviceManager);
    magneto::OllamaClient ollamaClient("http://localhost:11434");
    magneto::MagnetoEngine engine(&deviceManager, &audioCapture, &recordingManager, &playback, &ollamaClient);

    QQmlApplicationEngine engine_qml;

    // Expose objects to QML
    engine_qml.rootContext()->setContextProperty("deviceManager", &deviceManager);
    engine_qml.rootContext()->setContextProperty("audioCapture", &audioCapture);
    engine_qml.rootContext()->setContextProperty("playback", &playback);
    engine_qml.rootContext()->setContextProperty("recordingManager", &recordingManager);
    engine_qml.rootContext()->setContextProperty("magnetoEngine", &engine);

    // Load the main QML view
    const QUrl url(QStringLiteral("qml/main.qml"));

    QObject::connect(&engine_qml, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QGuiApplication::exit(-1); }, Qt::QueuedConnection);

    engine_qml.load(url);

    return app.exec();
}
