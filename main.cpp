#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "RecordingManager.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    AudioDeviceManager deviceManager;
    AudioCapture audioCapture(&deviceManager);
    Playback playback(&deviceManager);
    RecordingManager recordingManager(&audioCapture, &playback, &deviceManager);

    QQmlApplicationEngine engine;

    // Expose objects to QML
    engine.rootContext()->setContextProperty("deviceManager", &deviceManager);
    engine.rootContext()->setContextProperty("audioCapture", &audioCapture);
    engine.rootContext()->setContextProperty("playback", &playback);
    engine.rootContext()->setContextProperty("recordingManager", &recordingManager);

    // Load the main QML view
    const QUrl url(QStringLiteral("qml/main.qml"));

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QGuiApplication::exit(-1); }, Qt::QueuedConnection);

    engine.load(url);

    return app.exec();
}
