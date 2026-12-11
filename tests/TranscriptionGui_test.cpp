#include <QtTest>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QJSValue>
#include <QQuickWindow>
#include <QQuickItem>
#include <QSignalSpy>
#include "SttEngine.hpp"
#include "SpeechSegmenter.h"
#include "LiveTranscription.h"
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include <miniaudio.h>

static QQuickItem* visualChild(QQuickItem* parent, const QString& name) {
    if (parent->objectName() == name)
        return parent;
    for (QQuickItem* child : parent->childItems()) {
        if (auto* found = visualChild(child, name))
            return found;
    }
    return nullptr;
}

class GuiStub : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString transcription MEMBER transcription NOTIFY transcriptionChanged)
    Q_PROPERTY(QString error MEMBER error NOTIFY errorChanged)
    Q_PROPERTY(bool processing MEMBER processing NOTIFY processingChanged)
    Q_PROPERTY(bool isRecording MEMBER isRecording NOTIFY recordingStatusChanged)
    Q_PROPERTY(bool isPlayingRecorded MEMBER isPlayingRecorded NOTIFY playbackStatusChanged)
    Q_PROPERTY(bool hasRecording MEMBER hasRecording NOTIFY recordingStatusChanged)
    Q_PROPERTY(bool listening MEMBER listening NOTIFY listeningChanged)
    Q_PROPERTY(bool commandActive MEMBER commandActive NOTIFY commandActiveChanged)
    Q_PROPERTY(QAbstractItemModel* commandModel MEMBER commandModel CONSTANT)
public:
    QString transcription;
    QString error;
    bool processing = false;
    bool isRecording = false;
    bool isPlayingRecorded = false;
    bool hasRecording = false;
    bool listening = false;
    bool commandActive = false;
    QAbstractItemModel* commandModel = nullptr;
    int startCalls = 0;
    int stopCalls = 0;
    QString lastCaptureDevice;
    QString lastPlaybackDevice;
    QVariantList devices;
    Q_INVOKABLE bool isPlaying() const { return false; }
    Q_INVOKABLE QVariantList listDevicesForQml() const { return devices; }
    Q_INVOKABLE bool start(const QString& device) { lastCaptureDevice = device; ++startCalls; listening = true; emit listeningChanged(); return true; }
    Q_INVOKABLE void stop() { ++stopCalls; listening = false; emit listeningChanged(); }
    Q_INVOKABLE bool startRecording(const QString& device) {
        lastCaptureDevice = device;
        isRecording = true;
        emit recordingStatusChanged();
        return true;
    }
    Q_INVOKABLE void stopRecording() {
        isRecording = false;
        hasRecording = true;
        emit recordingStatusChanged();
    }
    Q_INVOKABLE bool playRecorded(const QString& device) {
        lastPlaybackDevice = device;
        isPlayingRecorded = true;
        emit playbackStatusChanged();
        return true;
    }
    Q_INVOKABLE void stopPlayback() { isPlayingRecorded = false; emit playbackStatusChanged(); }
signals:
    void transcriptionChanged();
    void errorChanged();
    void processingChanged();
    void recordingStatusChanged();
    void playbackStatusChanged();
    void devicesChanged();
    void listeningChanged();
    void commandActiveChanged();
    void commandStarted();
    void commandEnded();
    void commandCancelled();
    void audioCaptured(const QList<float>& data);
    void errorOccurred(const QString& error);
};

class TranscriptionGuiTest : public QObject {
    Q_OBJECT
private slots:
    void audioControlsRemainAvailable() {
        GuiStub stub;
        stub.devices = {
            QVariantMap{{"name", "Microphone A"}, {"type", 0}},
            QVariantMap{{"name", "Microphone B"}, {"type", 0}},
            QVariantMap{{"name", "Speakers"}, {"type", 1}}
        };
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* root = engine.rootObjects().first();
        QObject* settings = root->findChild<QObject*>("audioSettings");
        QObject* settingsButton = root->findChild<QObject*>("audioSettingsButton");
        QObject* capture = root->findChild<QObject*>("captureDeviceCombo");
        QObject* record = root->findChild<QObject*>("recordButton");
        QObject* playbackButton = root->findChild<QObject*>("playbackButton");
        QObject* liveButton = root->findChild<QObject*>("liveButton");
        QVERIFY(settings && settingsButton && capture && record && playbackButton && liveButton);
        QVERIFY(QMetaObject::invokeMethod(settingsButton, "clicked"));
        QTRY_VERIFY(settings->property("visible").toBool());
        const QByteArray screenshot = qgetenv("MAGNETO_TEST_AUDIO_SCREENSHOT");
        if (!screenshot.isEmpty()) {
            auto* window = qobject_cast<QQuickWindow*>(root);
            QVERIFY(window);
            QTest::qWait(300);
            const QImage image = window->grabWindow();
            QVERIFY(!image.isNull());
            QVERIFY(image.save(QString::fromLocal8Bit(screenshot)));
        }
        QVERIFY(capture->setProperty("currentIndex", 1));
        emit stub.devicesChanged();
        QCOMPARE(capture->property("currentText").toString(), QString("Microphone B"));
        QVERIFY(QMetaObject::invokeMethod(record, "clicked"));
        QCOMPARE(stub.lastCaptureDevice, QString("Microphone B"));
        QVERIFY(stub.isRecording);
        QVERIFY(!liveButton->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(record, "clicked"));
        QVERIFY(stub.hasRecording);
        QVERIFY(QMetaObject::invokeMethod(playbackButton, "clicked"));
        QCOMPARE(stub.lastPlaybackDevice, QString("Speakers"));
        QVERIFY(stub.isPlayingRecorded);
        QVERIFY(playbackButton->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(playbackButton, "clicked"));
        QVERIFY(!stub.isPlayingRecorded);
        QVERIFY(QMetaObject::invokeMethod(liveButton, "clicked"));
        QCOMPARE(stub.lastCaptureDevice, QString("Microphone B"));
        QVERIFY(!capture->property("enabled").toBool());
    }

    void dashboardShowsPlaceholderModules() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QObject* modules = window->findChild<QObject*>("modulePanel");
        QVERIFY(modules);
        QCOMPARE(modules->property("activeModule").toInt(), 0);
        auto* tab = visualChild(window->contentItem(), "moduleTab2");
        QVERIFY(tab);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          tab->mapToScene(QPointF(tab->width() / 2, tab->height() / 2)).toPoint());
        QCOMPARE(modules->property("activeModule").toInt(), 2);
        QObject* heading = window->findChild<QObject*>("moduleHeading");
        QVERIFY(heading);
        QCOMPARE(heading->property("text").toString(), QString("FOCUS PLAYLIST"));

        window->resize(980, 650);
        auto* quickActions = visualChild(window->contentItem(), "quickActionsLabel");
        QVERIFY(quickActions);
        QTRY_VERIFY(quickActions->mapToScene(QPointF(0, quickActions->height())).y() <= window->height());
        window->resize(1360, 780);

        const QByteArray screenshot = qgetenv("MAGNETO_TEST_SCREENSHOT");
        if (!screenshot.isEmpty()) {
            auto* browser = visualChild(window->contentItem(), "moduleTab0");
            QVERIFY(browser);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              browser->mapToScene(QPointF(browser->width() / 2, browser->height() / 2)).toPoint());
            QTest::qWait(500);
            const QImage image = window->grabWindow();
            QVERIFY(!image.isNull());
            QVERIFY(image.save(QString::fromLocal8Bit(screenshot)));
        }
    }

    void displaysTranscriptionAndErrors() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"}) {
            engine.rootContext()->setContextProperty(name, &stub);
        }
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* root = engine.rootObjects().first();
        QObject* text = root->findChild<QObject*>("transcriptionText");
        QObject* status = root->findChild<QObject*>("statusText");
        QVERIFY(text);
        QVERIFY(status);
        emit stub.audioCaptured(QList<float>{0.2f, -0.3f});
        QCOMPARE(root->property("waveformData").value<QJSValue>().property("length").toInt(), 2);
        stub.transcription = "Recognized speech";
        emit stub.transcriptionChanged();
        QTRY_COMPARE(text->property("text").toString(), stub.transcription);
        stub.error = "Model unavailable";
        emit stub.errorOccurred(stub.error);
        emit stub.processingChanged();
        QTRY_VERIFY(status->property("text").toString().contains(stub.error));
    }

    void liveButtonRemainsAvailableWhileProcessing() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* button = engine.rootObjects().first()->findChild<QObject*>("liveButton");
        QVERIFY(button);
        QVERIFY(button->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
        QCOMPARE(stub.startCalls, 1);
        stub.processing = true;
        emit stub.processingChanged();
        QVERIFY(button->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
        QCOMPARE(stub.stopCalls, 1);
        QVERIFY(!button->property("enabled").toBool());
    }

    void displaysCommandBoundaries() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* root = engine.rootObjects().first();
        QObject* commandStatus = root->findChild<QObject*>("commandStatus");
        QObject* status = root->findChild<QObject*>("statusText");
        QVERIFY(commandStatus);
        QVERIFY(status);
        stub.listening = true;
        emit stub.listeningChanged();
        stub.commandActive = true;
        emit stub.commandActiveChanged();
        emit stub.commandStarted();
        QVERIFY(commandStatus->property("text").toString().contains("speech detected"));
        QVERIFY(status->property("text").toString().contains("started"));
        stub.commandActive = false;
        emit stub.commandActiveChanged();
        emit stub.commandEnded();
        QVERIFY(commandStatus->property("text").toString().contains("waiting"));
        QVERIFY(status->property("text").toString().contains("2 seconds"));
        stub.commandActive = true;
        emit stub.commandActiveChanged();
        emit stub.commandStarted();
        stub.commandActive = false;
        emit stub.commandActiveChanged();
        emit stub.commandCancelled();
        QVERIFY(status->property("text").toString().contains("interrupted"));
    }

    void displaysCommandListAndUpdates() {
        GuiStub stub;
        magneto::CommandListModel commands;
        stub.commandModel = &commands;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        engine.rootObjects().first()->setProperty("height", 1200);
        QObject* list = engine.rootObjects().first()->findChild<QObject*>("commandList");
        QVERIFY(list);
        auto* listItem = qobject_cast<QQuickItem*>(list);
        QVERIFY(listItem);
        const int first = commands.startCommand();
        commands.segmentQueued(first);
        commands.endCommand(first, false);
        const int second = commands.startCommand();
        commands.segmentQueued(second);
        QTRY_COMPARE(list->property("count").toInt(), 2);
        commands.segmentReady(second, "Second command");
        commands.segmentReady(first, "First command");
        QTRY_VERIFY(visualChild(listItem, "commandText0"));
        QTRY_VERIFY(visualChild(listItem, "commandText1"));
        QTRY_COMPARE(visualChild(listItem, "commandText0")->property("text").toString(), QString("First command"));
        QTRY_COMPARE(visualChild(listItem, "commandText1")->property("text").toString(), QString("Second command"));
    }

    void invalidDeviceDoesNotStartListening() {
        magneto::AudioDeviceManager devices;
        magneto::AudioCapture capture(&devices);
        magneto::Playback playback(&devices);
        SttEngine stt("/nonexistent/magneto-model.bin");
        magneto::LiveTranscription live(&capture, &playback, &stt);
        QSignalSpy errors(&capture, &magneto::AudioCapture::errorOccurred);
        QVERIFY(!live.start("NonExistentDevice"));
        QVERIFY(!live.listening());
        QCOMPARE(errors.count(), 1);
        QVERIFY(stt.beginLive());
        stt.endLive();
    }

    void reportsBacklogInsteadOfDroppingAudio() {
        SttEngine stt("/nonexistent/magneto-model.bin");
        QSignalSpy errors(&stt, &SttEngine::errorOccurred);
        QVERIFY(stt.beginLive());
        bool rejected = false;
        for (int i = 0; i < 40 && !rejected; ++i)
            rejected = !stt.transcribeLive(std::vector<float>(44100, 0.1f));
        QVERIFY(rejected);
        QVERIFY(stt.error().contains("cannot keep up"));
        QVERIFY(errors.count() >= 1);
        stt.endLive();
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 10000);
    }

    void reportsWorkerErrorsAndCanRetry() {
        SttEngine stt("/nonexistent/magneto-model.bin");
        QSignalSpy errors(&stt, &SttEngine::errorOccurred);
        stt.transcribe(std::vector<float>(44100));
        QVERIFY(stt.processing());
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 10000);
        QCOMPARE(errors.count(), 1);
        QVERIFY(stt.error().contains("model"));
        stt.transcribe(std::vector<float>(44100));
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 10000);
        QCOMPARE(errors.count(), 2);
        stt.transcribe({});
        QCOMPARE(errors.count(), 3);
        QCOMPARE(stt.error(), QString("No audio was recorded."));
        QVERIFY(!stt.processing());
    }

    void workerFailureMarksQueuedCommands() {
        magneto::CommandListModel commands;
        SttEngine stt("/nonexistent/magneto-model.bin");
        connect(&stt, &SttEngine::liveSegmentReady, &commands, &magneto::CommandListModel::segmentReady);
        connect(&stt, &SttEngine::liveQueueFailed, &commands, &magneto::CommandListModel::failPending);
        QVERIFY(stt.beginLive());
        for (int i = 0; i < 2; ++i) {
            const int command = commands.startCommand();
            commands.segmentQueued(command);
            QVERIFY(stt.transcribeLive(std::vector<float>(44100, 0.1f), command));
            commands.endCommand(command, false);
        }
        stt.endLive();
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 10000);
        for (int i = 0; i < 2; ++i)
            QVERIFY(commands.data(commands.index(i, 0), magneto::CommandListModel::StatusRole).toString().contains("Failed"));
    }

    void realTranscriptionReachesGui() {
        const QByteArray model = qgetenv("MAGNETO_TEST_WHISPER_MODEL");
        const QByteArray sample = qgetenv("MAGNETO_TEST_SPEECH_WAV");
        if (model.isEmpty() || sample.isEmpty())
            QSKIP("Set MAGNETO_TEST_WHISPER_MODEL and MAGNETO_TEST_SPEECH_WAV for real inference.");

        ma_decoder decoder;
        auto config = ma_decoder_config_init(ma_format_f32, 1, 44100);
        QCOMPARE(ma_decoder_init_file(sample.constData(), &config, &decoder), MA_SUCCESS);
        std::vector<float> audio;
        float buffer[4096];
        ma_uint64 count = 0;
        do {
            const ma_result result = ma_decoder_read_pcm_frames(&decoder, buffer, 4096, &count);
            QVERIFY(result == MA_SUCCESS || result == MA_AT_END);
            audio.insert(audio.end(), buffer, buffer + count);
        } while (count != 0);
        ma_decoder_uninit(&decoder);

        GuiStub stub;
        SttEngine stt(QString::fromLocal8Bit(model));
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.rootContext()->setContextProperty("sttEngine", &stt);
        engine.rootContext()->setContextProperty("liveTranscription", &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* text = engine.rootObjects().first()->findChild<QObject*>("transcriptionText");
        QVERIFY(text);
        stt.transcribe(audio);
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 120000);
        QVERIFY2(stt.error().isEmpty(), qPrintable(stt.error()));
        QVERIFY2(text->property("text").toString().contains("country", Qt::CaseInsensitive),
                 qPrintable(text->property("text").toString()));
    }

    void realVadChunksReachGui() {
        const QByteArray model = qgetenv("MAGNETO_TEST_WHISPER_MODEL");
        const QByteArray sample = qgetenv("MAGNETO_TEST_SPEECH_WAV");
        if (model.isEmpty() || sample.isEmpty())
            QSKIP("Set MAGNETO_TEST_WHISPER_MODEL and MAGNETO_TEST_SPEECH_WAV for real inference.");

        ma_decoder decoder;
        auto config = ma_decoder_config_init(ma_format_f32, 1, 44100);
        QCOMPARE(ma_decoder_init_file(sample.constData(), &config, &decoder), MA_SUCCESS);
        GuiStub stub;
        SttEngine stt(QString::fromLocal8Bit(model));
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.rootContext()->setContextProperty("sttEngine", &stt);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* text = engine.rootObjects().first()->findChild<QObject*>("transcriptionText");
        QVERIFY(text);
        magneto::SpeechSegmenter segmenter;
        QVERIFY(stt.beginLive());
        float buffer[1024];
        ma_uint64 count = 0;
        int chunks = 0;
        bool updatedBeforeEnd = false;
        do {
            const auto result = ma_decoder_read_pcm_frames(&decoder, buffer, 1024, &count);
            QVERIFY(result == MA_SUCCESS || result == MA_AT_END);
            for (auto& event : segmenter.process(buffer, count)) {
                if (event.type != magneto::SpeechSegmenter::Event::Type::Audio)
                    continue;
                QVERIFY(stt.transcribeLive(std::move(event.audio)));
                ++chunks;
                if (!updatedBeforeEnd) {
                    QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 120000);
                    QVERIFY2(stt.error().isEmpty(), qPrintable(stt.error()));
                    updatedBeforeEnd = !text->property("text").toString().isEmpty();
                }
            }
        } while (count != 0);
        ma_decoder_uninit(&decoder);
        for (auto& event : segmenter.finish()) {
            if (event.type != magneto::SpeechSegmenter::Event::Type::Audio)
                continue;
            QVERIFY(stt.transcribeLive(std::move(event.audio)));
            ++chunks;
        }
        stt.endLive();
        QVERIFY(chunks >= 2);
        QVERIFY(updatedBeforeEnd);
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 120000);
        QVERIFY2(stt.error().isEmpty(), qPrintable(stt.error()));
        QVERIFY2(text->property("text").toString().count("country", Qt::CaseInsensitive) >= 2,
                 qPrintable(text->property("text").toString()));
        QVERIFY2(text->property("text").toString().count("ask", Qt::CaseInsensitive) >= 2,
                 qPrintable(text->property("text").toString()));
    }

    void realCommandSegmentsStayGrouped() {
        const QByteArray modelPath = qgetenv("MAGNETO_TEST_WHISPER_MODEL");
        const QByteArray sample = qgetenv("MAGNETO_TEST_SPEECH_WAV");
        if (modelPath.isEmpty() || sample.isEmpty())
            QSKIP("Set MAGNETO_TEST_WHISPER_MODEL and MAGNETO_TEST_SPEECH_WAV for real inference.");

        ma_decoder decoder;
        auto config = ma_decoder_config_init(ma_format_f32, 1, 44100);
        QCOMPARE(ma_decoder_init_file(sample.constData(), &config, &decoder), MA_SUCCESS);
        std::vector<float> audio;
        float buffer[4096];
        ma_uint64 count = 0;
        do {
            const auto result = ma_decoder_read_pcm_frames(&decoder, buffer, 4096, &count);
            QVERIFY(result == MA_SUCCESS || result == MA_AT_END);
            audio.insert(audio.end(), buffer, buffer + count);
        } while (count != 0);
        ma_decoder_uninit(&decoder);

        magneto::AudioDeviceManager devices;
        ma_context* context = devices.getContext();
        QVERIFY(context);
        ma_context_uninit(context);
        const ma_backend backend = ma_backend_null;
        const ma_result initialized = ma_context_init(&backend, 1, nullptr, context);
        if (initialized != MA_SUCCESS) {
            if (ma_context_init(nullptr, 0, nullptr, context) != MA_SUCCESS)
                qFatal("Could not restore the audio context");
            QFAIL("Could not initialize the null audio backend");
        }
        magneto::AudioCapture capture(&devices);
        magneto::Playback playback(&devices);
        GuiStub stub;
        SttEngine stt(QString::fromLocal8Bit(modelPath));
        magneto::LiveTranscription live(&capture, &playback, &stt);
        QSignalSpy starts(&live, &magneto::LiveTranscription::commandStarted);
        QSignalSpy ends(&live, &magneto::LiveTranscription::commandEnded);
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "audioCapture", "playback", "recordingManager"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.rootContext()->setContextProperty("sttEngine", &stt);
        engine.rootContext()->setContextProperty("liveTranscription", &live);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        engine.rootObjects().first()->setProperty("height", 1200);
        auto* list = engine.rootObjects().first()->findChild<QQuickItem*>("commandList");
        QVERIFY(list);

        QVERIFY(live.start("NULL Capture Device"));
        const QList<float> recorded(audio.begin(), audio.end());
        const QList<float> silence(2 * 44100 + 441, 0.0f);
        emit capture.audioCaptured(recorded);
        emit capture.audioCaptured(silence);
        emit capture.audioCaptured(recorded);
        emit capture.audioCaptured(silence);
        QCOMPARE(starts.count(), 2);
        QCOMPARE(ends.count(), 2);
        QCOMPARE(live.commandModel()->rowCount(), 2);
        live.stop();
        QTRY_VERIFY_WITH_TIMEOUT(!live.listening(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!stt.processing(), 120000);
        QVERIFY2(stt.error().isEmpty(), qPrintable(stt.error()));
        QTRY_VERIFY(visualChild(list, "commandText0"));
        QTRY_VERIFY(visualChild(list, "commandText1"));
        QVERIFY(visualChild(list, "commandText0")->property("text").toString().contains("country", Qt::CaseInsensitive));
        QVERIFY(visualChild(list, "commandText1")->property("text").toString().contains("country", Qt::CaseInsensitive));
    }
};

QTEST_MAIN(TranscriptionGuiTest)
#include "TranscriptionGui_test.moc"
