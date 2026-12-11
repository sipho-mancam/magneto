#include <QtTest>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlProperty>
#include <QJSValue>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QSignalSpy>
#include <QSGRendererInterface>
#include <QAbstractItemModelTester>
#include <QFontInfo>
#include "SttEngine.hpp"
#include "SpeechSegmenter.h"
#include "LiveTranscription.h"
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include <miniaudio.h>
#include <cmath>
#include <numbers>

static QQuickItem* visualChild(QQuickItem* parent, const QString& name) {
    if (parent->objectName() == name)
        return parent;
    for (QQuickItem* child : parent->childItems()) {
        if (auto* found = visualChild(child, name))
            return found;
    }
    return nullptr;
}

static QImage grabItem(QQuickItem* item) {
    auto result = item->grabToImage();
    if (!result)
        return {};
    QSignalSpy ready(result.data(), &QQuickItemGrabResult::ready);
    if (!ready.wait(3000))
        return {};
    return result->image();
}

class GuiStub : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString transcription MEMBER transcription NOTIFY transcriptionChanged)
    Q_PROPERTY(bool liveTranscript MEMBER liveTranscript NOTIFY liveTranscriptChanged)
    Q_PROPERTY(QString error MEMBER error NOTIFY errorChanged)
    Q_PROPERTY(bool processing MEMBER processing NOTIFY processingChanged)
    Q_PROPERTY(bool isRecording MEMBER isRecording NOTIFY recordingStatusChanged)
    Q_PROPERTY(bool isPlayingRecorded MEMBER isPlayingRecorded NOTIFY playbackStatusChanged)
    Q_PROPERTY(bool hasRecording MEMBER hasRecording NOTIFY recordingStatusChanged)
    Q_PROPERTY(bool listening MEMBER listening NOTIFY listeningChanged)
    Q_PROPERTY(bool commandActive MEMBER commandActive NOTIFY commandActiveChanged)
    Q_PROPERTY(bool active MEMBER active NOTIFY activeChanged)
    Q_PROPERTY(bool streaming MEMBER streaming NOTIFY streamingChanged)
    Q_PROPERTY(QString deviceName MEMBER deviceName NOTIFY deviceNameChanged)
    Q_PROPERTY(QString serviceStatus MEMBER serviceStatus NOTIFY serviceStatusChanged)
    Q_PROPERTY(QString serviceDetail MEMBER serviceDetail NOTIFY serviceStatusChanged)
    Q_PROPERTY(QString outputError MEMBER outputError NOTIFY outputErrorChanged)
    Q_PROPERTY(QString currentText MEMBER currentText NOTIFY currentTextChanged)
    Q_PROPERTY(QAbstractItemModel* commandModel MEMBER commandModel CONSTANT)
    Q_PROPERTY(int cpuPercent MEMBER cpuPercent NOTIFY metricsChanged)
    Q_PROPERTY(qulonglong memoryUsedKiB MEMBER memoryUsedKiB NOTIFY metricsChanged)
    Q_PROPERTY(qulonglong memoryTotalKiB MEMBER memoryTotalKiB NOTIFY metricsChanged)
    Q_PROPERTY(int gpuPercent MEMBER gpuPercent NOTIFY metricsChanged)
public:
    QString transcription;
    bool liveTranscript = false;
    QString error;
    bool processing = false;
    bool isRecording = false;
    bool isPlayingRecorded = false;
    bool hasRecording = false;
    bool listening = false;
    bool commandActive = false;
    bool active = false;
    bool streaming = false;
    QString deviceName;
    QString serviceStatus = "checking";
    QString serviceDetail = "Checking Chatterbox service.";
    QString outputError;
    QString currentText;
    QAbstractItemModel* commandModel = nullptr;
    int cpuPercent = -1;
    qulonglong memoryUsedKiB = 0;
    qulonglong memoryTotalKiB = 0;
    int gpuPercent = -1;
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
    void liveTranscriptChanged();
    void errorChanged();
    void processingChanged();
    void recordingStatusChanged();
    void playbackStatusChanged();
    void devicesChanged();
    void listeningChanged();
    void commandActiveChanged();
    void activeChanged();
    void streamingChanged();
    void deviceNameChanged();
    void serviceStatusChanged();
    void outputErrorChanged();
    void currentTextChanged();
    void speechSegmentStarted();
    void commandStarted();
    void commandEnded();
    void commandCancelled();
    void audioCaptured(const QList<float>& data);
    void errorOccurred(const QString& error);
    void metricsChanged();
};

class TranscriptionGuiTest : public QObject {
    Q_OBJECT
private slots:
    void displaysSystemMetricsAndUnavailableValues() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto* cpu = visualChild(window->contentItem(), "cpuMetric");
        auto* memory = visualChild(window->contentItem(), "memoryMetric");
        auto* gpu = visualChild(window->contentItem(), "gpuMetric");
        auto* settings = visualChild(window->contentItem(), "audioSettingsButton");
        QVERIFY(cpu && memory && gpu && settings);
        QCOMPARE(cpu->property("text").toString(), QString("CPU N/A"));
        QCOMPARE(memory->property("text").toString(), QString("RAM N/A"));
        QCOMPARE(gpu->property("text").toString(), QString("GPU N/A"));
        stub.cpuPercent = 23;
        stub.memoryUsedKiB = 4ULL * 1048576;
        stub.memoryTotalKiB = 16ULL * 1048576;
        stub.gpuPercent = 75;
        emit stub.metricsChanged();
        QCOMPARE(cpu->property("text").toString(), QString("CPU 23%"));
        QCOMPARE(memory->property("text").toString(), QString("RAM 4.0 / 16.0 GiB"));
        QCOMPARE(gpu->property("text").toString(), QString("GPU 75%"));
        window->resize(1360, 780);
        QTest::qWait(100);
        QVERIFY(cpu->mapRectToScene(cpu->boundingRect()).right()
                < memory->mapRectToScene(memory->boundingRect()).left());
        QVERIFY(memory->mapRectToScene(memory->boundingRect()).right()
                < gpu->mapRectToScene(gpu->boundingRect()).left());
        QVERIFY(gpu->mapRectToScene(gpu->boundingRect()).right()
                < settings->mapRectToScene(settings->boundingRect()).left());
        const QByteArray screenshot = qgetenv("MAGNETO_TEST_METRICS_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(window->grabWindow().save(QString::fromLocal8Bit(screenshot)));
        stub.cpuPercent = -1;
        stub.memoryTotalKiB = 0;
        stub.gpuPercent = -1;
        emit stub.metricsChanged();
        QCOMPARE(cpu->property("text").toString(), QString("CPU N/A"));
        QCOMPARE(memory->property("text").toString(), QString("RAM N/A"));
        QCOMPARE(gpu->property("text").toString(), QString("GPU N/A"));
    }

    void orbAnimatesFasterAndCanChangeColor() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto* orb = visualChild(window->contentItem(), "orb");
        QVERIFY(orb);
        QVERIFY(!visualChild(orb, "orbImage"));
        QVERIFY(orb->setProperty("phase", 0.0));
        QSignalSpy phaseChanges(orb, SIGNAL(phaseChanged()));
        QVERIFY(phaseChanges.isValid());
        QTest::qWait(300);
        QVERIFY(phaseChanges.count() >= 3);
        QVERIFY(orb->property("phase").toDouble() / phaseChanges.count() > 0.1);
        const QImage first = grabItem(orb);
        QVERIFY(!first.isNull());
        QTest::qWait(300);
        const QImage moving = grabItem(orb);
        QVERIFY(!moving.isNull());
        QVERIFY(first != moving);

        QVERIFY(orb->setProperty("orbColor", QColor(255, 24, 16)));
        QTest::qWait(100);
        const QImage red = grabItem(orb);
        QVERIFY(!red.isNull());
        quint64 redSum = 0, greenSum = 0, blueSum = 0;
        for (int y = 0; y < red.height(); ++y) {
            for (int x = 0; x < red.width(); ++x) {
                const QColor pixel = red.pixelColor(x, y);
                redSum += pixel.red() * pixel.alpha();
                greenSum += pixel.green() * pixel.alpha();
                blueSum += pixel.blue() * pixel.alpha();
            }
        }
        QVERIFY(redSum > 0);
        QVERIFY(redSum > greenSum * 3);
        QVERIFY(redSum > blueSum * 3);

        const QByteArray screenshot = qgetenv("MAGNETO_TEST_ORB_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(first.save(QString::fromLocal8Bit(screenshot)));
    }

    void streamingChangesOrbAndUsesSelectedDevice() {
        GuiStub stub;
        stub.devices = {
            QVariantMap{{"name", "Speakers A"}, {"type", 1}},
            QVariantMap{{"name", "Speakers B"}, {"type", 1}}
        };
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor",
                                 "audioCapture", "playback", "recordingManager", "sttEngine",
                                 "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto* orb = visualChild(window->contentItem(), "orb");
        auto* record = window->findChild<QObject*>("recordButton");
        auto* playback = window->findChild<QObject*>("playbackDeviceCombo");
        auto* status = window->findChild<QObject*>("statusText");
        QVERIFY(orb && record && playback && status);
        QCOMPARE(orb->property("orbColor").value<QColor>(), QColor("#1eeed7"));
        QCOMPARE(stub.deviceName, QString("Speakers A"));
        QVERIFY(playback->setProperty("currentIndex", 1));
        QCOMPARE(stub.deviceName, QString("Speakers B"));
        stub.streaming = true;
        emit stub.streamingChanged();
        QCOMPARE(orb->property("orbColor").value<QColor>(), QColor("#fba83c"));
        stub.active = true;
        emit stub.activeChanged();
        QVERIFY(!record->property("enabled").toBool());
        stub.streaming = false;
        emit stub.streamingChanged();
        QCOMPARE(orb->property("orbColor").value<QColor>(), QColor("#fba83c"));
        stub.active = false;
        emit stub.activeChanged();
        QCOMPARE(orb->property("orbColor").value<QColor>(), QColor("#1eeed7"));
        emit stub.errorOccurred("Service unavailable");
        QVERIFY(status->property("text").toString().contains("Service unavailable"));
    }

    void showsAndScrollsCurrentSpeechOverOrb() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor",
                                 "audioCapture", "playback", "recordingManager", "sttEngine",
                                 "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* orb = visualChild(window->contentItem(), "orb");
        auto* overlay = visualChild(window->contentItem(), "speechOverlay");
        auto* text = visualChild(window->contentItem(), "speechOverlayText");
        auto* caption = visualChild(window->contentItem(), "speechOverlayCaption");
        QVERIFY(orb && overlay && text && caption);
        QVERIFY(!overlay->isVisible());
        stub.currentText = QString("A calm spoken response with several words. ").repeated(80);
        emit stub.currentTextChanged();
        emit stub.speechSegmentStarted();
        QTRY_VERIFY(overlay->isVisible());
        QCOMPARE(text->property("text").toString(), stub.currentText);
        const QColor textColor = text->property("color").value<QColor>();
        QCOMPARE(textColor.red(), textColor.green());
        QCOMPARE(textColor.green(), textColor.blue());
        QCOMPARE(textColor.alpha(), 128);
        QCOMPARE(text->property("font").value<QFont>().pixelSize(), 10);
        QCOMPARE(QFontInfo(text->property("font").value<QFont>()).family(), QString("Roboto"));
        QCOMPARE(QFontInfo(caption->property("font").value<QFont>()).family(), QString("Roboto"));
        QCOMPARE(overlay->property("color").value<QColor>().alpha(), 128);
        QCOMPARE(overlay->property("radius").toReal(), 0.0);
        for (const QSize size : {QSize(1360, 780), QSize(1920, 1080)}) {
            window->resize(size);
            QTest::qWait(100);
            const QRectF orbRect = orb->mapRectToScene(orb->boundingRect());
            const QRectF overlayRect = overlay->mapRectToScene(overlay->boundingRect());
            QCOMPARE(overlayRect, orbRect);
        }
        const QByteArray screenshot = qgetenv("MAGNETO_TEST_SPEECH_OVERLAY_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(window->grabWindow().save(QString::fromLocal8Bit(screenshot)));
        QTRY_VERIFY_WITH_TIMEOUT(text->y() < -0.5, 3000);
        const qreal beforeRestart = text->y();
        emit stub.speechSegmentStarted();
        QTRY_VERIFY(text->y() > beforeRestart);
        stub.currentText = "Short response.";
        emit stub.currentTextChanged();
        emit stub.speechSegmentStarted();
        QTest::qWait(50);
        QCOMPARE(text->property("text").toString(), stub.currentText);
        QCOMPARE(text->y(), 0.0);
        stub.currentText.clear();
        emit stub.currentTextChanged();
        QTRY_VERIFY(!overlay->isVisible());
        QCOMPARE(text->y(), 0.0);
    }

    void showsSpeechServiceAvailabilityAndDeviceErrors() {
        GuiStub stub;
        stub.devices = {QVariantMap{{"name", "Speakers"}, {"type", 1}}};
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor",
                                 "audioCapture", "playback", "recordingManager", "sttEngine",
                                 "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* root = engine.rootObjects().first();
        QObject* status = root->findChild<QObject*>("speechAvailability");
        QObject* detail = root->findChild<QObject*>("speechAvailabilityDetail");
        QVERIFY(status && detail);
        QCOMPARE(status->property("text").toString(), QString("SPEECH SERVICE: CHECKING"));
        stub.serviceStatus = "loading";
        stub.serviceDetail = "Loading model";
        emit stub.serviceStatusChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH SERVICE: LOADING"));
        QCOMPARE(detail->property("text").toString(), QString("Loading model"));
        QVERIFY(detail->property("visible").toBool());
        stub.serviceStatus = "unavailable";
        stub.serviceDetail = "Model failed";
        emit stub.serviceStatusChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH SERVICE: UNAVAILABLE"));
        QCOMPARE(detail->property("text").toString(), QString("Model failed"));
        auto* window = qobject_cast<QQuickWindow*>(root);
        auto* statusItem = qobject_cast<QQuickItem*>(status);
        auto* detailItem = qobject_cast<QQuickItem*>(detail);
        QVERIFY(window && statusItem && detailItem);
        window->resize(1360, 780);
        stub.serviceDetail = QString(250, 'x');
        emit stub.serviceStatusChanged();
        QTest::qWait(100);
        auto* transcription = visualChild(window->contentItem(), "transcriptionText");
        QVERIFY(transcription);
        QVERIFY(statusItem->mapRectToScene(statusItem->boundingRect()).bottom()
                <= detailItem->mapRectToScene(detailItem->boundingRect()).top());
        QVERIFY(detailItem->mapRectToScene(detailItem->boundingRect()).bottom()
                <= transcription->mapRectToScene(transcription->boundingRect()).top());
        stub.serviceStatus = "ready";
        stub.serviceDetail = "Chatterbox model is ready.";
        emit stub.serviceStatusChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH SERVICE: READY"));
        QVERIFY(!detail->property("visible").toBool());
        stub.outputError = "Playback device failed";
        emit stub.outputErrorChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH OUTPUT: LAST ERROR"));
        QCOMPARE(detail->property("text").toString(), QString("Playback device failed"));
        stub.outputError.clear();
        emit stub.outputErrorChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH SERVICE: READY"));
        stub.devices.clear();
        emit stub.devicesChanged();
        QCOMPARE(status->property("text").toString(), QString("SPEECH OUTPUT: NO PLAYBACK DEVICE"));
        QVERIFY(detail->property("visible").toBool());
        QVERIFY(detail->property("text").toString().contains("Audio Settings"));
    }

    void speechPlaybackInterruptsAndSuppressesLiveCapture() {
        magneto::AudioDeviceManager devices;
        auto* context = devices.getContext();
        QVERIFY(context);
        ma_context_uninit(context);
        const ma_backend backend = ma_backend_null;
        QCOMPARE(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
        magneto::AudioCapture capture(&devices);
        magneto::Playback playback(&devices);
        SttEngine stt("/nonexistent/magneto-model.bin");
        magneto::LiveTranscription live(&capture, &playback, &stt);
        QSignalSpy starts(&live, &magneto::LiveTranscription::commandStarted);
        QSignalSpy cancelled(&live, &magneto::LiveTranscription::commandCancelled);
        QVERIFY(live.start("NULL Capture Device"));
        QList<float> voice(441 * 20);
        for (qsizetype i = 0; i < voice.size(); ++i)
            voice[i] = 0.2f * std::sin(2.0 * std::numbers::pi * 2000.0 * i / 44100.0);
        emit capture.audioCaptured(voice);
        QCOMPARE(starts.count(), 1);
        live.setSpeechPlaybackActive(true);
        QCOMPARE(cancelled.count(), 1);
        emit capture.audioCaptured(voice);
        QCOMPARE(starts.count(), 1);
        live.setSpeechPlaybackActive(false);
        QTest::qWait(100);
        emit capture.audioCaptured(voice);
        QCOMPARE(starts.count(), 1);
        QTest::qWait(750);
        emit capture.audioCaptured(voice);
        QCOMPARE(starts.count(), 2);
        live.setSpeechPlaybackActive(true);
    }

    void audioControlsRemainAvailable() {
        GuiStub stub;
        stub.devices = {
            QVariantMap{{"name", "Microphone A"}, {"type", 0}},
            QVariantMap{{"name", "Microphone B"}, {"type", 0}},
            QVariantMap{{"name", "Speakers"}, {"type", 1}}
        };
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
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

    void dashboardResizesAndShowsDemoModules() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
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
        auto* title = window->findChild<QObject*>("musicTrackTitle");
        QVERIFY(title);
        QCOMPARE(title->property("text").toString(), QString("Demo track one"));

        auto* quickActions = visualChild(window->contentItem(), "quickActionsLabel");
        auto* transcript = visualChild(window->contentItem(), "transcriptPanel");
        auto* modulePanel = visualChild(window->contentItem(), "modulePanel");
        auto* liveButton = visualChild(window->contentItem(), "liveButton");
        QVERIFY(quickActions && transcript && modulePanel && liveButton);
        for (const QSize size : {QSize(600, 360), QSize(980, 650), QSize(1360, 780), QSize(1920, 1080), QSize(900, 1000)}) {
            window->resize(size);
            QCoreApplication::processEvents();
            for (auto* item : {quickActions, transcript, modulePanel, liveButton}) {
                const QRectF bounds = item->mapRectToScene(item->boundingRect());
                QVERIFY2(bounds.left() >= -1 && bounds.top() >= -1 &&
                         bounds.right() <= window->width() + 1 && bounds.bottom() <= window->height() + 1,
                         qPrintable(item->objectName() + " outside window at " + QString::number(size.width()) + "x" + QString::number(size.height())));
            }
        }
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

    void servicesPanelStaysTenPixelsFromRightEdge() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto* panel = visualChild(window->contentItem(), "modulePanel");
        auto* transcript = visualChild(window->contentItem(), "transcriptPanel");
        QVERIFY(panel && transcript);
        for (const QSize size : {QSize(1360, 780), QSize(1600, 780), QSize(1751, 937),
                                 QSize(1920, 1080), QSize(2001, 803), QSize(2560, 1080),
                                 QSize(1360, 1600), QSize(3840, 2160)}) {
            window->resize(size);
            QTest::qWait(100);
            const QRectF bounds = panel->mapRectToScene(panel->boundingRect());
            const qreal margin = window->width() - bounds.right();
            QVERIFY2(qAbs(margin - 10.0) <= 0.01,
                     qPrintable(QString("Right margin %1 at %2x%3")
                                    .arg(margin).arg(window->width()).arg(window->height())));
            const QRectF transcriptBounds = transcript->mapRectToScene(transcript->boundingRect());
            QVERIFY(transcriptBounds.right() < bounds.left());
            QVERIFY(qAbs(transcriptBounds.top() - bounds.top()) <= 0.01);
            QVERIFY(qAbs(transcriptBounds.bottom() - bounds.bottom()) <= 0.01);
        }
    }

    void demoModulesSupportLocalInteractions() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto click = [window](const char* name) {
            auto* item = visualChild(window->contentItem(), name);
            if (!item || !item->isVisible())
                return false;
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
            return true;
        };
        QVERIFY(click("newsCategoryAI"));
        auto* news = window->findChild<QObject*>("newsList");
        QVERIFY(news);
        QTRY_COMPARE(news->property("count").toInt(), 2);
        QTRY_VERIFY(visualChild(window->contentItem(), "newsArticle0"));
        QVERIFY(click("newsArticle0"));
        auto* newsTitle = window->findChild<QObject*>("newsDetailTitle");
        QVERIFY(newsTitle);
        QVERIFY(!newsTitle->property("text").toString().isEmpty());
        QVERIFY(click("newsBack"));
        QVERIFY(news->property("visible").toBool());

        QVERIFY(click("moduleTab1"));
        QTest::qWait(100);
        if (const QByteArray path = qgetenv("MAGNETO_TEST_MAIL_SCREENSHOT"); !path.isEmpty()) {
            QTest::qWait(300);
            QVERIFY(window->grabWindow().save(QString::fromLocal8Bit(path)));
        }
        auto* mailRead = window->findChild<QObject*>("mailRead");
        auto* mailFlag = window->findChild<QObject*>("mailFlag");
        QVERIFY(mailRead && mailFlag);
        QCOMPARE(mailRead->property("text").toString(), QString("MARK READ"));
        QVERIFY(click("mailRead"));
        QCOMPARE(mailRead->property("text").toString(), QString("MARK UNREAD"));
        QCOMPARE(mailFlag->property("text").toString(), QString("UNFLAG"));
        QVERIFY(click("mailFlag"));
        QCOMPARE(mailFlag->property("text").toString(), QString("FLAG"));
        QVERIFY(click("mailArchive"));
        QCOMPARE(window->findChild<QObject*>("mailSubject")->property("text").toString(), QString("Select a demo message"));
        QVERIFY(click("mailMessage1"));
        QVERIFY(window->findChild<QObject*>("mailSubject")->property("text").toString().contains("review"));
        auto* services = window->findChild<QObject*>("demoServices");
        auto* draft = window->findChild<QObject*>("mailDraft");
        QVERIFY(services && draft);
        QVERIFY(click("mailDraft"));
        QTest::keyClick(window, Qt::Key_A);
        QCOMPARE(services->property("draft").toString(), QString("a"));
        QVERIFY(click("mailMessage2"));
        QCOMPARE(draft->property("text").toString(), QString());

        QVERIFY(click("moduleTab2"));
        if (const QByteArray path = qgetenv("MAGNETO_TEST_MUSIC_SCREENSHOT"); !path.isEmpty()) {
            QTest::qWait(300);
            QVERIFY(window->grabWindow().save(QString::fromLocal8Bit(path)));
        }
        auto* title = window->findChild<QObject*>("musicTrackTitle");
        auto* play = window->findChild<QObject*>("musicPlay");
        QVERIFY(title && play && services);
        QVERIFY(click("musicNext"));
        QCOMPARE(title->property("text").toString(), QString("Demo track two"));
        QVERIFY(click("musicSeek"));
        QVERIFY(services->property("position").toDouble() > 0);
        QVERIFY(click("musicVolume"));
        QVERIFY(services->property("volume").toDouble() < 0.65);
        QVERIFY(click("musicPlay"));
        QCOMPARE(play->property("text").toString(), QString("PAUSE"));
        QVERIFY(click("moduleTab0"));
        QVERIFY(click("moduleTab2"));
        QCOMPARE(title->property("text").toString(), QString("Demo track two"));
        QVERIFY(click("musicPlay"));
        QCOMPARE(play->property("text").toString(), QString("PLAY"));
    }

    void waveformAmplifiesDisplayOnly() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* root = engine.rootObjects().first();
        QObject* waveform = root->findChild<QObject*>("waveform");
        QVERIFY(waveform);
        for (const auto& [input, expected] : {std::pair{0.0, 0.0}, std::pair{-0.1, 0.4}, std::pair{0.5, 1.0}}) {
            QVariant output;
            QVERIFY(QMetaObject::invokeMethod(waveform, "displayAmplitude", Q_RETURN_ARG(QVariant, output), Q_ARG(QVariant, QVariant(input))));
            QCOMPARE(output.toDouble(), expected);
        }
        emit stub.audioCaptured(QList<float>{0.125f, -0.25f});
        const QJSValue samples = root->property("waveformData").value<QJSValue>();
        QCOMPARE(samples.property(0).toNumber(), 0.125);
        QCOMPARE(samples.property(1).toNumber(), -0.25);
    }

    void displaysTranscriptionAndErrors() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"}) {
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

    void showsLatestCommandAndPreservesManualTranscription() {
        GuiStub stub;
        magneto::CommandListModel commands;
        stub.commandModel = &commands;
        stub.liveTranscript = true;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor",
                                 "audioCapture", "playback", "recordingManager", "sttEngine",
                                 "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(100);
        auto* text = visualChild(window->contentItem(), "transcriptionText");
        QVERIFY(text);
        const int first = commands.startCommand();
        commands.segmentQueued(first);
        commands.segmentQueued(first);
        commands.segmentReady(first, "First command");
        stub.transcription = "First command";
        emit stub.transcriptionChanged();
        QTRY_COMPARE(text->property("text").toString(), QString("First command"));
        const int second = commands.startCommand();
        commands.segmentQueued(second);
        commands.segmentReady(second, "Second command");
        stub.transcription = "First command Second command";
        emit stub.transcriptionChanged();
        QTRY_COMPARE(text->property("text").toString(), QString("Second command"));
        commands.segmentReady(first, "late text");
        QCOMPARE(text->property("text").toString(), QString("Second command"));
        stub.listening = false;
        emit stub.listeningChanged();
        QCOMPARE(text->property("text").toString(), QString("Second command"));

        const QColor tint = text->property("color").value<QColor>();
        QVERIFY(tint.blue() > tint.red());
        const QImage rendered = grabItem(text);
        QVERIFY(!rendered.isNull());
        bool blueText = false;
        for (int y = 0; y < rendered.height() && !blueText; ++y) {
            for (int x = 0; x < rendered.width(); ++x) {
                const QColor pixel = rendered.pixelColor(x, y);
                if (pixel.alpha() > 100 && pixel.blue() > pixel.red() + 10) {
                    blueText = true;
                    break;
                }
            }
        }
        QVERIFY(blueText);
        if (window->rendererInterface()->graphicsApi() != QSGRendererInterface::Software) {
            QQmlProperty layerEnabled(text, "layer.enabled");
            QVERIFY(layerEnabled.isValid());
            QVERIFY(layerEnabled.read().toBool());
            const QRect region = text->mapRectToScene(text->boundingRect()).toAlignedRect();
            QVERIFY(region.isValid());
            const QImage withGlow = window->grabWindow().copy(region);
            QVERIFY(!withGlow.isNull());
            QVERIFY(layerEnabled.write(false));
            QTest::qWait(100);
            const QImage withoutGlow = window->grabWindow().copy(region);
            QVERIFY(!withoutGlow.isNull());
            QCOMPARE(withGlow.size(), withoutGlow.size());
            quint64 glowBlue = 0;
            quint64 plainBlue = 0;
            for (int y = 0; y < withGlow.height(); ++y) {
                for (int x = 0; x < withGlow.width(); ++x) {
                    glowBlue += withGlow.pixelColor(x, y).blue();
                    plainBlue += withoutGlow.pixelColor(x, y).blue();
                }
            }
            QVERIFY2(glowBlue > plainBlue,
                     qPrintable(QString("Glow blue %1, plain blue %2").arg(glowBlue).arg(plainBlue)));
        }

        stub.liveTranscript = false;
        stub.transcription = "Manual recording";
        emit stub.liveTranscriptChanged();
        emit stub.transcriptionChanged();
        QCOMPARE(text->property("text").toString(), QString("Manual recording"));
        stub.liveTranscript = true;
        stub.transcription.clear();
        emit stub.liveTranscriptChanged();
        emit stub.transcriptionChanged();
        QCOMPARE(text->property("text").toString(), QString());
        commands.clear();
    }

    void liveButtonRemainsAvailableWhileProcessing() {
        GuiStub stub;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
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
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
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
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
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
        commands.setResponsePending(first);
        commands.setResponse(first, "<b>First reply</b>");
        commands.setResponseError(second, "Connection refused");
        QTRY_VERIFY(visualChild(listItem, "responseText0"));
        QTRY_VERIFY(visualChild(listItem, "responseText1"));
        QTRY_COMPARE(visualChild(listItem, "responseText0")->property("text").toString(), QString("<b>First reply</b>"));
        QTRY_COMPARE(visualChild(listItem, "responseText1")->property("text").toString(), QString("Connection refused"));
    }

    void hidesNoiseOnlyCommandsFromList() {
        GuiStub stub;
        magneto::CommandListModel commands;
        QAbstractItemModelTester modelTester(&commands, QAbstractItemModelTester::FailureReportingMode::QtTest);
        stub.commandModel = &commands;
        QQmlApplicationEngine engine;
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "sttEngine", "liveTranscription"})
            engine.rootContext()->setContextProperty(name, &stub);
        engine.load(QUrl::fromLocalFile(QStringLiteral(MAGNETO_QML_FILE)));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* list = engine.rootObjects().first()->findChild<QQuickItem*>("commandList");
        QVERIFY(list);
        const int noise = commands.startCommand();
        commands.segmentQueued(noise);
        commands.endCommand(noise, false);
        const int speech = commands.startCommand();
        commands.segmentQueued(speech);
        commands.endCommand(speech, false);
        QPersistentModelIndex remaining(commands.index(1, 0));
        commands.segmentReady(noise, "[BLANK_AUDIO] (foot prints)");
        commands.segmentReady(speech, "(noise) Open settings");
        QCOMPARE(remaining.row(), 0);
        QTRY_COMPARE(list->property("count").toInt(), 1);
        QTRY_VERIFY(visualChild(list, "commandText0"));
        QTRY_COMPARE(visualChild(list, "commandText0")->property("text").toString(), QString("Open settings"));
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
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager"})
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
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager", "liveTranscription"})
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
        for (const char* name : {"deviceManager", "commandResponder", "speechOutput", "systemMonitor", "audioCapture", "playback", "recordingManager"})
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
