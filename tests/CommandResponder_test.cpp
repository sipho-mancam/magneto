#include <gtest/gtest.h>
#include "CommandListModel.h"
#include "CommandResponder.h"
#include "OllamaClient.h"
#include "ChatterboxClient.h"
#include "StreamPlayer.h"
#include "SpeechOutput.h"
#include "AudioDeviceManager.h"
#include "AudioCapture.h"
#include "Playback.h"
#include "RecordingManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QtEndian>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>
#include <map>
#include <sstream>
#include <vector>

namespace {

bool waitFor(const std::function<bool()>& condition, int timeoutMs = 3000) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeoutMs)
        QTest::qWait(5);
    return condition();
}

class TestServer : public QObject {
public:
    TestServer() {
        connect(&server, &QTcpServer::newConnection, this, [this]() {
            while (auto* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                    auto& data = buffers[socket];
                    data += socket->readAll();
                    const auto end = data.indexOf("\r\n\r\n");
                    if (end < 0)
                        return;
                    const auto headers = data.left(end).split('\n');
                    int length = data.startsWith("GET ") ? 0 : -1;
                    for (const auto& header : headers) {
                        if (header.toLower().startsWith("content-length:"))
                            length = header.mid(header.indexOf(':') + 1).trimmed().toInt();
                    }
                    if (length < 0 || data.size() < end + 4 + length)
                        return;
                    requests.push_back({socket, data.left(end), data.mid(end + 4, length)});
                    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
                });
            }
        });
    }

    struct Request {
        QTcpSocket* socket;
        QByteArray headers;
        QByteArray body;
    };

    bool listen() { return server.listen(QHostAddress::LocalHost); }
    std::string url() const {
        return "http://127.0.0.1:" + std::to_string(server.serverPort());
    }
    void respond(std::size_t request, const QByteArray& body, bool split = false) {
        auto* socket = requests.at(request).socket;
        const QByteArray headers = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n";
        const auto half = split ? body.size() / 2 : body.size();
        socket->write(headers + body.left(half));
        if (split) {
            QTimer::singleShot(30, socket, [socket, body, half]() {
                socket->write(body.mid(half));
                socket->disconnectFromHost();
            });
        } else {
            socket->disconnectFromHost();
        }
    }
    void begin(std::size_t request, qsizetype size, const QByteArray& type = "application/json") {
        requests.at(request).socket->write("HTTP/1.1 200 OK\r\nContent-Type: " + type
            + "\r\nContent-Length: " + QByteArray::number(size) + "\r\nConnection: close\r\n\r\n");
    }
    void send(std::size_t request, const QByteArray& data, bool finish = false) {
        auto* socket = requests.at(request).socket;
        socket->write(data);
        socket->flush();
        if (finish)
            socket->disconnectFromHost();
    }

    QTcpServer server;
    std::map<QTcpSocket*, QByteArray> buffers;
    std::vector<Request> requests;
};

int completed(magneto::CommandListModel& model, const QString& text) {
    const int id = model.startCommand();
    model.segmentQueued(id);
    model.endCommand(id, false);
    model.segmentReady(id, text);
    return id;
}

QString role(const magneto::CommandListModel& model, int row, int role) {
    return model.data(model.index(row, 0), role).toString();
}

class CommandResponderTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(directory.isValid());
        previousDirectory = QDir::currentPath();
        ASSERT_TRUE(QDir::setCurrent(directory.path()));
    }

    void TearDown() override {
        ASSERT_TRUE(QDir::setCurrent(previousDirectory));
    }

    int argc = 1;
    char name[23] = "command-responder-test";
    char* argv[2] = {name, nullptr};
    QCoreApplication app{argc, argv};
    QTemporaryDir directory;
    QString previousDirectory;
};

} // namespace

TEST_F(CommandResponderTest, SendsFinishedCommandsAndMatchesOutOfOrderReplies) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    const int first = commands.startCommand();
    commands.segmentQueued(first);
    commands.segmentQueued(first);
    commands.endCommand(first, false);
    commands.segmentReady(first, "Open");
    EXPECT_TRUE(server.requests.empty());
    commands.segmentReady(first, "settings [noise]");
    completed(commands, "What time?");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    EXPECT_TRUE(server.requests[0].headers.startsWith("POST /api/chat "));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["model"], "test-model");
    EXPECT_EQ(request["stream"], true);
    EXPECT_EQ(request["messages"][0]["role"], "user");
    EXPECT_EQ(request["messages"][0]["content"], "Open settings");
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseStateRole), "Waiting for Ollama...");
    server.respond(1, R"({"message":{"role":"assistant","content":"Second reply"},"done":false})" "\n"
                      R"({"done":true})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 1, magneto::CommandListModel::ResponseRole) == "Second reply"; }));
    server.respond(0, R"({"message":{"role":"assistant","content":"First reply"},"done":false})" "\n"
                      R"({"done":true})", true);
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseRole) == "First reply"; }));
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseStateRole), "Response");
}

TEST_F(CommandResponderTest, SkipsInterruptedFailedAndNoiseCommandsAndIgnoresOldReplies) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    int id = commands.startCommand();
    commands.segmentQueued(id);
    commands.endCommand(id, true);
    commands.segmentReady(id, "Interrupted");
    id = commands.startCommand();
    commands.segmentQueued(id);
    commands.segmentRejected(id, "Transcription error");
    commands.endCommand(id, false);
    completed(commands, "[noise]");
    QTest::qWait(50);
    EXPECT_TRUE(server.requests.empty());
    completed(commands, "Old command");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    commands.clear();
    completed(commands, "New command");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    server.respond(0, R"({"message":{"content":"Old reply"},"done":true})");
    QTest::qWait(50);
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole), "");
    server.respond(1, R"({"message":{"content":"New reply"},"done":true})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseRole) == "New reply"; }));
}

TEST_F(CommandResponderTest, ReportsMalformedResponsesAndConnectionErrors) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    completed(commands, "First");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    server.respond(0, R"({"message":{"content":42}})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_TRUE(role(commands, 0, magneto::CommandListModel::ResponseRole).contains("Invalid"));
    server.server.close();
    completed(commands, "Second");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 1, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_FALSE(role(commands, 1, magneto::CommandListModel::ResponseRole).isEmpty());
}

TEST_F(CommandResponderTest, PublishesFragmentedChunksBeforeCompletionAndReportsTruncation) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    QSignalSpy chunks(&responder, &magneto::CommandResponder::responseChunk);
    completed(commands, "Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray first = R"({"message":{"content":"Hello "},"done":false})" "\n";
    const QByteArray second = R"({"message":{"content":"world"},"done":true})";
    server.begin(0, first.size() + second.size());
    server.send(0, first.left(13));
    QTest::qWait(30);
    EXPECT_TRUE(role(commands, 0, magneto::CommandListModel::ResponseRole).isEmpty());
    server.send(0, first.mid(13));
    ASSERT_TRUE(waitFor([&]() { return chunks.size() == 1; }));
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole), "Hello ");
    EXPECT_TRUE(responder.streaming());
    server.send(0, second, true);
    ASSERT_TRUE(waitFor([&]() { return !responder.streaming(); }));
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole), "Hello world");
    EXPECT_EQ(chunks.size(), 2);

    completed(commands, "Truncated");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    server.respond(1, R"({"message":{"content":"Partial"},"done":false})");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 1, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_TRUE(role(commands, 1, magneto::CommandListModel::ResponseRole).contains("Partial"));
    EXPECT_TRUE(role(commands, 1, magneto::CommandListModel::ResponseRole).contains("before completion"));
}

TEST_F(CommandResponderTest, ReportsInvalidStreamJsonWithoutLosingPartialText) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::OllamaClient client(server.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    completed(commands, "Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    server.respond(0, R"({"message":{"content":"Partial"}})" "\n" "{broken}\n");
    ASSERT_TRUE(waitFor([&]() { return role(commands, 0, magneto::CommandListModel::ResponseStateRole) == "Ollama error"; }));
    EXPECT_TRUE(role(commands, 0, magneto::CommandListModel::ResponseRole).contains("Partial"));
    EXPECT_TRUE(role(commands, 0, magneto::CommandListModel::ResponseRole).contains("Invalid streamed JSON"));
}

TEST_F(CommandResponderTest, ChatterboxDecodesFragmentedEventsAndRequiresCompletion) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    QSignalSpy format(&client, &magneto::ChatterboxClient::audioFormat);
    QSignalSpy audio(&client, &magneto::ChatterboxClient::audioReceived);
    QSignalSpy complete(&client, &magneto::ChatterboxClient::completed);
    QSignalSpy errors(&client, &magneto::ChatterboxClient::errorOccurred);
    client.speak("Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    EXPECT_TRUE(server.requests[0].headers.startsWith("POST /v1/audio/speech "));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["stream_format"], "sse");
    EXPECT_EQ(request["input"], "Hello");
    const QByteArray info = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":24000,\"channels\":1,\"bits_per_sample\":16}\r\n\r\n";
    const QByteArray delta = "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAEC\"}\n\n";
    const QByteArray done = "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, info.size() + delta.size() + done.size(), "text/event-stream");
    server.send(0, info.left(17));
    QTest::qWait(30);
    EXPECT_TRUE(format.isEmpty());
    server.send(0, info.mid(17) + delta);
    ASSERT_TRUE(waitFor([&]() { return audio.size() == 1; }));
    EXPECT_EQ(format.size(), 1);
    EXPECT_EQ(audio[0][0].toByteArray(), QByteArray("\0\1\2", 3));
    EXPECT_TRUE(complete.isEmpty());
    server.send(0, done, true);
    ASSERT_TRUE(waitFor([&]() { return complete.size() == 1; }));
    EXPECT_TRUE(errors.isEmpty());

    client.speak("Truncated");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    const QByteArray incomplete = info + delta;
    server.begin(1, incomplete.size(), "text/event-stream");
    server.send(1, incomplete, true);
    ASSERT_TRUE(waitFor([&]() { return errors.size() == 1; }));
    EXPECT_TRUE(errors[0][0].toString().contains("completion"));
    EXPECT_EQ(complete.size(), 1);
}

TEST_F(CommandResponderTest, ChatterboxResumesBufferedEventsInOrderAfterPause) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    QSignalSpy audio(&client, &magneto::ChatterboxClient::audioReceived);
    QSignalSpy complete(&client, &magneto::ChatterboxClient::completed);
    QSignalSpy errors(&client, &magneto::ChatterboxClient::errorOccurred);
    QObject::connect(&client, &magneto::ChatterboxClient::audioReceived, &client,
                     [&client, &audio](const QByteArray&) {
        if (audio.size() == 1)
            client.setPaused(true);
    });
    client.speak("Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAE=\"}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AgM=\"}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"BAU=\"}\n\n"
        "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return audio.size() == 1 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    QTest::qWait(50);
    EXPECT_EQ(audio.size(), 1);
    EXPECT_TRUE(complete.isEmpty());
    client.setPaused(false);
    ASSERT_TRUE(waitFor([&]() { return complete.size() == 1 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    ASSERT_EQ(audio.size(), 3);
    EXPECT_EQ(audio[0][0].toByteArray(), QByteArray("\0\1", 2));
    EXPECT_EQ(audio[1][0].toByteArray(), QByteArray("\2\3", 2));
    EXPECT_EQ(audio[2][0].toByteArray(), QByteArray("\4\5", 2));
}

TEST_F(CommandResponderTest, DeliversBufferedEventsBeforeReportingNetworkFailure) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    QSignalSpy audio(&client, &magneto::ChatterboxClient::audioReceived);
    QSignalSpy errors(&client, &magneto::ChatterboxClient::errorOccurred);
    QObject::connect(&client, &magneto::ChatterboxClient::audioReceived, &client,
                     [&client, &audio](const QByteArray&) {
        if (audio.size() == 1)
            client.setPaused(true);
    });
    client.speak("Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray info = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n";
    const QByteArray first = "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAE=\"}\n\n";
    const QByteArray second = "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AgM=\"}\n\n";
    server.begin(0, info.size() + first.size() + second.size() + 100, "text/event-stream");
    server.send(0, info + first);
    ASSERT_TRUE(waitFor([&]() { return audio.size() == 1; }));
    server.send(0, second, true);
    QTest::qWait(50);
    EXPECT_TRUE(errors.isEmpty());
    client.setPaused(false);
    ASSERT_TRUE(waitFor([&]() { return !errors.isEmpty(); }));
    ASSERT_EQ(audio.size(), 2);
    EXPECT_EQ(audio[1][0].toByteArray(), QByteArray("\2\3", 2));
}

TEST_F(CommandResponderTest, ChatterboxRejectsBadFormatAndInvalidAudio) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    QSignalSpy errors(&client, &magneto::ChatterboxClient::errorOccurred);
    QSignalSpy complete(&client, &magneto::ChatterboxClient::completed);
    const QByteArray info = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":24000,\"channels\":1,\"bits_per_sample\":16}\n\n";
    const QByteArray invalid[] = {
        "data: {\"type\":\"speech.audio.info\",\"sample_rate\":24000,\"channels\":1,\"bits_per_sample\":8}\n\n",
        info + "data: {\"type\":\"speech.audio.delta\",\"audio\":\"%%%\"}\n\n"
    };
    for (int i = 0; i < 2; ++i) {
        client.speak("Hello");
        ASSERT_TRUE(waitFor([&]() { return server.requests.size() == static_cast<std::size_t>(i + 1); }));
        server.begin(i, invalid[i].size(), "text/event-stream");
        server.send(i, invalid[i], true);
        ASSERT_TRUE(waitFor([&]() { return errors.size() == i + 1; }));
    }
    EXPECT_TRUE(complete.isEmpty());
    server.server.close();
    client.speak("Unreachable");
    ASSERT_TRUE(waitFor([&]() { return errors.size() == 3; }));
    EXPECT_TRUE(errors[2][0].toString().contains("refused", Qt::CaseInsensitive));
}

TEST_F(CommandResponderTest, ChatterboxHealthShowsFailureAndRecoversAutomatically) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    using Status = magneto::ChatterboxClient::ServiceStatus;
    EXPECT_EQ(client.serviceStatus(), Status::Checking);
    QSignalSpy changes(&client, &magneto::ChatterboxClient::serviceStatusChanged);
    client.startHealthMonitoring();
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    EXPECT_TRUE(server.requests[0].headers.startsWith("GET /health "));
    server.respond(0, R"({"status":"initializing","model_loaded":false,"initialization_progress":"Loading model"})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceStatus() == Status::Loading; }));
    EXPECT_EQ(client.serviceDetail(), "Loading model");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }, 6500));
    server.respond(1, R"({"status":"healthy","model_loaded":true})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceStatus() == Status::Ready; }));
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 3; }));
    server.respond(2, R"({"status":"error","model_loaded":false,"initialization_error":"Model failed"})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceStatus() == Status::Unavailable; }));
    EXPECT_EQ(client.serviceDetail(), "Model failed");
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 4; }));
    server.respond(3, R"({"status":"healthy","model_loaded":false})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceDetail().contains("not loaded"); }));
    EXPECT_EQ(client.serviceStatus(), Status::Unavailable);
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 5; }));
    server.respond(4, R"({"status":"healthy"})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceDetail().contains("Invalid"); }));
    EXPECT_EQ(client.serviceStatus(), Status::Unavailable);
    server.server.close();
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return client.serviceDetail().contains("refused", Qt::CaseInsensitive); }));
    EXPECT_EQ(client.serviceStatus(), Status::Unavailable);
    EXPECT_GE(changes.size(), 6);
}

TEST_F(CommandResponderTest, HealthChecksDoNotInterruptSpeechStreaming) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::ChatterboxClient client(QUrl(QString::fromStdString(server.url())));
    QSignalSpy completed(&client, &magneto::ChatterboxClient::completed);
    QSignalSpy errors(&client, &magneto::ChatterboxClient::errorOccurred);
    client.speak("Hello");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    client.checkHealth();
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    EXPECT_TRUE(server.requests[1].headers.startsWith("GET /health "));
    server.respond(1, R"({"status":"healthy","model_loaded":true})");
    ASSERT_TRUE(waitFor([&]() { return client.serviceStatus() == magneto::ChatterboxClient::ServiceStatus::Ready; }));
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":24000,\"channels\":1,\"bits_per_sample\":16}\n\n"
                            "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAE=\"}\n\n"
                            "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return completed.size() == 1; }));
    EXPECT_TRUE(errors.isEmpty());
}

TEST_F(CommandResponderTest, SpeechOutputRetainsErrorsUntilPlaybackStarts) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy changes(&output, &magneto::SpeechOutput::outputErrorChanged);
    output.beginResponse(0);
    output.appendResponse(0, "First. ");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    EXPECT_TRUE(output.currentText().isEmpty());
    const QByteArray invalid = "data: {\"type\":\"unknown\"}\n\n";
    server.begin(0, invalid.size(), "text/event-stream");
    server.send(0, invalid, true);
    ASSERT_TRUE(waitFor([&]() { return !output.outputError().isEmpty(); }));
    EXPECT_TRUE(output.outputError().contains("Unknown"));
    EXPECT_TRUE(output.currentText().isEmpty());
    output.beginResponse(1);
    output.appendResponse(1, "Second. ");
    output.finishResponse(1);
    EXPECT_FALSE(output.outputError().isEmpty());
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2; }));
    const QByteArray valid = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
                             "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAE=\"}\n\n"
                             "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(1, valid.size(), "text/event-stream");
    server.send(1, valid, true);
    ASSERT_TRUE(waitFor([&]() { return output.outputError().isEmpty(); }));
    EXPECT_EQ(changes.size(), 2);
    output.reset();
}

TEST_F(CommandResponderTest, StreamPlayerHandlesPartialFramesAndDrains) {
    ma_context context{};
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, &context), MA_SUCCESS);
    ma_device_info* devices = nullptr;
    ma_uint32 count = 0;
    ASSERT_EQ(ma_context_get_devices(&context, &devices, &count, nullptr, nullptr), MA_SUCCESS);
    ASSERT_GT(count, 0u);
    {
        magneto::StreamPlayer player;
        QSignalSpy active(&player, &magneto::StreamPlayer::activeChanged);
        QSignalSpy drained(&player, &magneto::StreamPlayer::drained);
        QSignalSpy errors(&player, &magneto::StreamPlayer::errorOccurred);
        EXPECT_FALSE(player.beginSegment("invalid"));
        EXPECT_EQ(errors.size(), 1);
        errors.clear();
        ASSERT_TRUE(player.initialize(8000, 1, &context, devices[0].id));
        ASSERT_TRUE(player.append(QByteArray(1, '\0')));
        EXPECT_FALSE(player.active());
        ASSERT_TRUE(player.append(QByteArray(1599, '\0')));
        EXPECT_TRUE(player.active());
        ASSERT_TRUE(player.finishInput());
        ASSERT_TRUE(waitFor([&]() { return drained.size() == 1; }));
        EXPECT_FALSE(player.active());
        EXPECT_EQ(active.size(), 2);
        EXPECT_TRUE(errors.isEmpty());

        ASSERT_TRUE(player.initialize(8000, 1, &context, devices[0].id));
        ASSERT_TRUE(player.append(QByteArray(1, '\0')));
        EXPECT_FALSE(player.endSegment());
        EXPECT_FALSE(player.finishInput());
        EXPECT_EQ(errors.size(), 2);
        player.stop();

        ASSERT_TRUE(player.initialize(8000, 1, &context, devices[0].id));
        ASSERT_TRUE(player.append(QByteArray(6 * 8000 * 2, '\0')));
        ASSERT_TRUE(player.finishInput());
        ASSERT_TRUE(waitFor([&]() { return drained.size() == 2; }, 8000));
        EXPECT_EQ(errors.size(), 2);
    }
    ma_context_uninit(&context);
}

TEST_F(CommandResponderTest, LogsAndSavesReceivedAudioAsOrderedWavFiles) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    std::ostringstream logs;
    struct RestoreLogger {
        std::shared_ptr<spdlog::logger> original;
        ~RestoreLogger() { spdlog::set_default_logger(original); }
    } restore{spdlog::default_logger()};
    auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(logs);
    auto logger = std::make_shared<spdlog::logger>("audio-test", sink);
    logger->set_pattern("%v");
    spdlog::set_default_logger(logger);
    {
        magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
        output.setDeviceName("NULL Playback Device");
        QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
        output.beginResponse(0);
        output.appendResponse(0, "Hello.");
        output.finishResponse(0);
        ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
        const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
            "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AQID\"}\n\n"
            "data: {\"type\":\"speech.audio.delta\",\"audio\":\"BA==\"}\n\n"
            "data: {\"type\":\"speech.audio.delta\",\"audio\":\"BQY=\"}\n\n"
            "data: {\"type\":\"speech.audio.done\"}\n\n";
        server.begin(0, body.size(), "text/event-stream");
        server.send(0, body, true);
        ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
        ASSERT_TRUE(errors.isEmpty());
        ASSERT_TRUE(waitFor([&]() {
            return QDir("audio_chunks").entryList({"*.wav"}, QDir::Files).size() == 3 || !errors.isEmpty();
        }));
        ASSERT_TRUE(errors.isEmpty());
    }
    EXPECT_EQ(QString::fromStdString(logs.str()).count("Received Chatterbox audio chunk:"), 3);

    const auto files = QDir("audio_chunks").entryInfoList({"*.wav"}, QDir::Files, QDir::Name);
    ASSERT_EQ(files.size(), 3);
    QByteArray samples;
    for (const auto& info : files) {
        EXPECT_FALSE(info.permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup |
                                           QFileDevice::ReadOther | QFileDevice::WriteOther));
        QFile file(info.filePath());
        ASSERT_TRUE(file.open(QIODevice::ReadOnly));
        const QByteArray wav = file.readAll();
        ASSERT_EQ(wav.size(), 46);
        EXPECT_EQ(wav.mid(0, 4), "RIFF");
        EXPECT_EQ(wav.mid(8, 8), "WAVEfmt ");
        EXPECT_EQ(wav.mid(36, 4), "data");
        const auto* bytes = reinterpret_cast<const uchar*>(wav.constData());
        EXPECT_EQ(qFromLittleEndian<quint32>(bytes + 4), 38u);
        EXPECT_EQ(qFromLittleEndian<quint16>(bytes + 22), 1u);
        EXPECT_EQ(qFromLittleEndian<quint32>(bytes + 24), 8000u);
        EXPECT_EQ(qFromLittleEndian<quint16>(bytes + 34), 16u);
        EXPECT_EQ(qFromLittleEndian<quint32>(bytes + 40), 2u);
        samples += wav.mid(44);
    }
    EXPECT_EQ(samples, QByteArray("\1\2\3\4\5\6", 6));
}

TEST_F(CommandResponderTest, ReportsAudioSaveFailureWithoutStoppingPlayback) {
    QFile blocked("audio_chunks");
    ASSERT_TRUE(blocked.open(QIODevice::WriteOnly));
    blocked.close();
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    QSignalSpy played(&output, &magneto::SpeechOutput::playbackActiveChanged);
    output.beginResponse(0);
    output.appendResponse(0, "Hello.");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAE=\"}\n\n"
        "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return !errors.isEmpty(); }));
    ASSERT_TRUE(waitFor([&]() { return !output.active(); }));
    ASSERT_EQ(errors.size(), 1);
    EXPECT_TRUE(errors[0][0].toString().contains("audio chunk directory"));
    ASSERT_EQ(played.size(), 2);
    EXPECT_TRUE(played[0][0].toBool());
    EXPECT_FALSE(played[1][0].toBool());
}

TEST_F(CommandResponderTest, SavesStereoSplitFramesAndFlushesOnDestruction) {
    {
        magneto::AudioChunkWriter writer("stereo");
        writer.beginStream(44100, 2);
        writer.append(QByteArray("\1\2\3", 3));
        writer.append(QByteArray("\4\5\6\7\10", 5));
        writer.finishStream();
    }
    const auto files = QDir("stereo").entryList({"*.wav"}, QDir::Files);
    ASSERT_EQ(files.size(), 1);
    QFile file(QDir("stereo").filePath(files[0]));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const QByteArray wav = file.readAll();
    ASSERT_EQ(wav.size(), 52);
    const auto* bytes = reinterpret_cast<const uchar*>(wav.constData());
    EXPECT_EQ(qFromLittleEndian<quint16>(bytes + 22), 2u);
    EXPECT_EQ(qFromLittleEndian<quint32>(bytes + 24), 44100u);
    EXPECT_EQ(qFromLittleEndian<quint32>(bytes + 40), 8u);
    EXPECT_EQ(wav.mid(44), QByteArray("\1\2\3\4\5\6\7\10", 8));
}

TEST_F(CommandResponderTest, SavesManySmallChunksInOrder) {
    std::ostringstream logs;
    struct RestoreLogger {
        std::shared_ptr<spdlog::logger> original;
        ~RestoreLogger() { spdlog::set_default_logger(original); }
    } restore{spdlog::default_logger()};
    auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(logs);
    auto logger = std::make_shared<spdlog::logger>("audio-burst-test", sink);
    logger->set_level(spdlog::level::warn);
    spdlog::set_default_logger(logger);
    {
        magneto::AudioChunkWriter writer("burst");
        writer.beginStream(8000, 1);
        for (int i = 0; i < 300; ++i) {
            QByteArray sample;
            sample.append(static_cast<char>(i & 0xff));
            sample.append(static_cast<char>(i >> 8));
            writer.append(sample);
        }
        writer.finishStream();
    }
    const auto files = QDir("burst").entryList({"*.wav"}, QDir::Files, QDir::Name);
    ASSERT_EQ(files.size(), 300);
    for (qsizetype i = 0; i < files.size(); ++i) {
        QFile file(QDir("burst").filePath(files[i]));
        ASSERT_TRUE(file.open(QIODevice::ReadOnly));
        const QByteArray wav = file.readAll();
        ASSERT_EQ(wav.size(), 46);
        EXPECT_EQ(qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(wav.constData() + 44)), i);
    }
}

TEST_F(CommandResponderTest, SpeechRequestsStayInCommandOrder) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    QSignalSpy starts(&output, &magneto::SpeechOutput::speechSegmentStarted);
    output.beginResponse(0);
    output.beginResponse(1);
    output.setDeviceName("A different device");
    output.appendResponse(1, "Second.");
    output.finishResponse(1);
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.appendResponse(0, "First. ");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["input"], "First.");
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(1600, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty()) << errors[0][0].toString().toStdString();
    request = magneto::OllamaClient::JSON::parse(server.requests[1].body.toStdString());
    EXPECT_EQ(request["input"], "Second.");
    EXPECT_EQ(output.currentText(), "First.");
    EXPECT_EQ(starts.size(), 1);
    server.begin(1, body.size(), "text/event-stream");
    server.send(1, body, true);
    ASSERT_TRUE(waitFor([&]() { return starts.size() == 2 || !errors.isEmpty(); }));
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_EQ(output.currentText(), "Second.");
    output.reset();
    EXPECT_FALSE(output.active());
    EXPECT_TRUE(output.currentText().isEmpty());
    EXPECT_TRUE(errors.isEmpty());
}

TEST_F(CommandResponderTest, QueuesLargeAudioBurstsWithoutDroppingLaterChunks) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy starts(&output, &magneto::SpeechOutput::speechSegmentStarted);
    QSignalSpy playbackChanges(&output, &magneto::SpeechOutput::playbackActiveChanged);
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    QElapsedTimer playbackTime;
    QObject::connect(&output, &magneto::SpeechOutput::speechSegmentStarted, &output,
                     [&playbackTime]() {
        if (!playbackTime.isValid())
            playbackTime.start();
    });
    output.beginResponse(0);
    output.appendResponse(0, "First.");
    output.finishResponse(0);
    output.beginResponse(1);
    output.appendResponse(1, "Second.");
    output.finishResponse(1);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray audio(10 * 1024 * 1024, '\0');
    const QByteArray delta = "data: {\"type\":\"speech.audio.delta\",\"audio\":\""
                           + audio.toBase64() + "\"}\n\n";
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":192000,\"channels\":2,\"bits_per_sample\":16}\n\n"
                          + delta + delta + "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return starts.size() == 1 || !errors.isEmpty(); }, 10000));
    ASSERT_TRUE(errors.isEmpty());
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2 || !errors.isEmpty(); }, 30000));
    ASSERT_TRUE(errors.isEmpty());
    EXPECT_EQ(output.currentText(), "First.");
    EXPECT_EQ(playbackChanges.size(), 1);
    const QByteArray second = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":192000,\"channels\":2,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"AAAAAA==\"}\n\n"
        "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(1, second.size(), "text/event-stream");
    server.send(1, second, true);
    ASSERT_TRUE(waitFor([&]() { return starts.size() == 2 || !errors.isEmpty(); }, 30000));
    ASSERT_TRUE(errors.isEmpty());
    EXPECT_GE(playbackTime.elapsed(), 25000);
    EXPECT_EQ(output.currentText(), "Second.");
    EXPECT_EQ(playbackChanges.size(), 1);
    ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_EQ(playbackChanges.size(), 2);
    ASSERT_TRUE(waitFor([&]() {
        return QDir("audio_chunks").entryList({"*.wav"}, QDir::Files).size() == 3 || !errors.isEmpty();
    }, 8000));
    ASSERT_TRUE(errors.isEmpty());
    const auto files = QDir("audio_chunks").entryInfoList({"*.wav"}, QDir::Files, QDir::Name);
    ASSERT_EQ(files.size(), 3);
    EXPECT_EQ(files[0].size(), audio.size() + 44);
    EXPECT_EQ(files[1].size(), audio.size() + 44);
    EXPECT_EQ(files[2].size(), 48);
}

TEST_F(CommandResponderTest, FullSpeechPreservesUnicodeAcrossFragments) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.beginResponse(0);
    QString response(511, 'A');
    response += QChar(0xd801);
    output.appendResponse(0, response);
    output.appendResponse(0, QString(QChar(0xdc00)));
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    const QString segment = QString::fromStdString(request["input"].get<std::string>());
    EXPECT_EQ(segment.size(), 513);
    EXPECT_TRUE(segment.startsWith(QString(511, 'A')));
    EXPECT_TRUE(segment.endsWith(QString::fromUcs4(U"\U00010400")));
    EXPECT_TRUE(segment.isValidUtf16());
    output.reset();
}

TEST_F(CommandResponderTest, FullSpeechIsSentOnceAfterResponseFinishes) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    output.beginResponse(0);
    output.appendResponse(0, "Yes. I can help with your request.\n\nHere are the details for completing it safely. ");
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.appendResponse(0, "Please follow each step care");
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.appendResponse(0, "fully. One final note.");
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    EXPECT_TRUE(output.active());
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    EXPECT_TRUE(output.currentText().isEmpty());

    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(1600, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["input"],
              "Yes. I can help with your request. Here are the details for completing it safely. Please follow each step carefully. One final note.");
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_TRUE(output.currentText().isEmpty());
    EXPECT_EQ(server.requests.size(), 1u);
}

TEST_F(CommandResponderTest, SpeechRequestsContainUpTo300WordsInOrder) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(1600, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    std::size_t requestIndex = 0;
    for (const int count : {299, 300, 301, 600, 601}) {
        SCOPED_TRACE(count);
        QStringList words;
        for (int i = 0; i < count; ++i)
            words << (count == 600 ? QString("repeat") : QString("word%1").arg(i));
        const QString input = " \n" + words.join(" \r\n\t ") + "\n ";
        output.beginResponse(count);
        output.appendResponse(count, input.left(8));
        output.appendResponse(count, input.mid(8));
        if (count >= 300)
            ASSERT_TRUE(waitFor([&]() { return server.requests.size() > requestIndex; }));
        else
            EXPECT_EQ(server.requests.size(), requestIndex);
        output.finishResponse(count);
        for (int offset = 0; offset < count; offset += 300) {
            ASSERT_TRUE(waitFor([&]() { return server.requests.size() > requestIndex || !errors.isEmpty(); }));
            ASSERT_TRUE(errors.isEmpty());
            const auto request = magneto::OllamaClient::JSON::parse(server.requests[requestIndex].body.toStdString());
            const QString text = QString::fromStdString(request["input"].get<std::string>());
            EXPECT_EQ(text, words.mid(offset, 300).join(' '));
            server.begin(requestIndex, body.size(), "text/event-stream");
            server.send(requestIndex, body, true);
            ++requestIndex;
        }
        ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
        ASSERT_TRUE(errors.isEmpty());
        EXPECT_TRUE(output.currentText().isEmpty());
        EXPECT_EQ(server.requests.size(), requestIndex);
    }
}

TEST_F(CommandResponderTest, SpeechTextRemovesAnnotationsAndFlattensParagraphsAcrossChunks) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.beginResponse(0);
    output.appendResponse(0, "**Hello**\n\n [aside (quiet");
    output.appendResponse(0, ")] world[note]wide.\r\n*Here* \t is [");
    output.appendResponse(0, QString(600, 'x'));
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.appendResponse(0, "] (private) the answer , ready!");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["input"], "Hello world wide. Here is the answer, ready!");
    output.reset();

    output.beginResponse(1);
    output.appendResponse(1, "**[only an annotation]**\n(unfinished");
    output.finishResponse(1);
    EXPECT_FALSE(output.active());
    QTest::qWait(30);
    EXPECT_EQ(server.requests.size(), 1u);
}

TEST_F(CommandResponderTest, SpeechTextRemovesMarkdownAndEmojiAcrossFragments) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.beginResponse(0);
    output.appendResponse(0, "# Title \U0001f600\n- **First** item\n1");
    output.appendResponse(0, ". _Second_ ~~item~~\n> Quoted `text`\n```");
    output.appendResponse(0, "cpp\ncode block\n```\n");
    const QString emoji = QString::fromUcs4(U"\U0001f469\U0001f3fd\u200d\U0001f4bb");
    output.appendResponse(0, emoji.left(1));
    output.appendResponse(0, emoji.mid(1) + " Done <b>safe</b><br> C# [gui");
    output.appendResponse(0, "de](https://example.test) ![image](https://example.test) \U0001f1ff\U0001f1e6 1\ufe0f\u20e3\n");
    output.appendResponse(0, "---\n| Name | Value |\n| --- | --- |\n| one | two |\n~~~py\nmore code\n~~~\n");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["input"], "Title First item Second item Quoted text code block Done safe C# guide Name Value one two more code");
    output.reset();

    output.beginResponse(1);
    output.appendResponse(1, QString::fromUcs4(U"\U0001f600\u2764\ufe0f\U0001f3f4\U000e0067\U000e0062\U000e007f"));
    output.finishResponse(1);
    EXPECT_FALSE(output.active());
    QTest::qWait(30);
    EXPECT_EQ(server.requests.size(), 1u);
}

TEST_F(CommandResponderTest, SpeechWordChunkIsNotSplitAtCharacterLimit) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    const QString firstChunk = QString("lengthyword ").repeated(299) + "lengthyword";
    const QString text = firstChunk + " finalword";
    output.beginResponse(0);
    output.appendResponse(0, text);
    QTest::qWait(30);
    EXPECT_EQ(server.requests.size(), 1u);
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(QString::fromStdString(request["input"].get<std::string>()), firstChunk);
    server.requests[0].socket->write("HTTP/1.1 422 Unprocessable Entity\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    server.requests[0].socket->disconnectFromHost();
    ASSERT_TRUE(waitFor([&]() { return !errors.isEmpty(); }));
    EXPECT_FALSE(output.outputError().isEmpty());
    EXPECT_EQ(server.requests.size(), 1u);
}

TEST_F(CommandResponderTest, FailedResponseDoesNotSendPartialSpeech) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.beginResponse(0);
    output.appendResponse(0, "Partial response.");
    output.failResponse(0);
    EXPECT_FALSE(output.active());
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
}

TEST_F(CommandResponderTest, StreamingSpeechWaitsForCompleteSentenceWords) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.beginResponse(0);
    output.appendResponse(0, QString("word ").repeated(29) + "incom");
    output.appendResponse(0, "plete.");
    QTest::qWait(30);
    EXPECT_TRUE(server.requests.empty());
    output.appendResponse(0, " next");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(server.requests[0].body.toStdString());
    EXPECT_EQ(request["input"], (QString("word ").repeated(29) + "incomplete.").toStdString());
    output.reset();
}

TEST_F(CommandResponderTest, FailedStreamingResponseDiscardsUnsentSegments) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    output.beginResponse(0);
    output.appendResponse(0, QString("word ").repeated(29) + "done. ");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    output.appendResponse(0, QString("discard ").repeated(301));
    output.failResponse(0);
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(1600, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_EQ(server.requests.size(), 1u);
}

TEST_F(CommandResponderTest, RejectsFormatChangesBetweenPrefetchedSegments) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    output.beginResponse(0);
    output.appendResponse(0, QString("word ").repeated(29) + "done. ");
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    output.appendResponse(0, "Next.");
    output.finishResponse(0);
    const QByteArray first = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(16000, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    server.begin(0, first.size(), "text/event-stream");
    server.send(0, first, true);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 2 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    const QByteArray changed = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":16000,\"channels\":1,\"bits_per_sample\":16}\n\n";
    server.begin(1, changed.size(), "text/event-stream");
    server.send(1, changed, true);
    ASSERT_TRUE(waitFor([&]() { return !errors.isEmpty(); }));
    EXPECT_TRUE(output.outputError().contains("changed audio format"));
    EXPECT_TRUE(output.active());
    ASSERT_TRUE(waitFor([&]() { return !output.active(); }));
}

TEST_F(CommandResponderTest, PlaysBufferedAudioAfterInterruptedChatterboxStream) {
    TestServer server;
    ASSERT_TRUE(server.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(server.url())), &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    QSignalSpy played(&output, &magneto::SpeechOutput::playbackActiveChanged);
    output.beginResponse(0);
    output.appendResponse(0, "First.");
    output.finishResponse(0);
    ASSERT_TRUE(waitFor([&]() { return server.requests.size() == 1; }));
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(16001, '\0').toBase64()
        + "\"}\n\n";
    server.begin(0, body.size(), "text/event-stream");
    server.send(0, body, true);
    ASSERT_TRUE(waitFor([&]() { return !errors.isEmpty(); }));
    EXPECT_TRUE(output.outputError().contains("incomplete audio frame"));
    EXPECT_TRUE(output.active());
    EXPECT_EQ(played.size(), 1);
    ASSERT_TRUE(waitFor([&]() { return !output.active(); }));
    EXPECT_EQ(played.size(), 2);
}

TEST_F(CommandResponderTest, StreamsSpeechBeforeOllamaFinishesAndPrefetchesDuringPlayback) {
    TestServer ollamaServer;
    TestServer speechServer;
    ASSERT_TRUE(ollamaServer.listen());
    ASSERT_TRUE(speechServer.listen());
    magneto::AudioDeviceManager devices;
    auto* context = devices.getContext();
    ASSERT_NE(context, nullptr);
    ma_context_uninit(context);
    const ma_backend backend = ma_backend_null;
    ASSERT_EQ(ma_context_init(&backend, 1, nullptr, context), MA_SUCCESS);
    magneto::AudioCapture capture(&devices);
    magneto::Playback playback(&devices);
    magneto::RecordingManager recording(&capture, &playback, &devices);
    magneto::SpeechOutput output(QUrl(QString::fromStdString(speechServer.url())),
                                 &devices, &playback, &recording);
    output.setDeviceName("NULL Playback Device");
    magneto::OllamaClient client(ollamaServer.url());
    magneto::CommandListModel commands;
    magneto::CommandResponder responder(&commands, &client, "test-model");
    QObject::connect(&responder, &magneto::CommandResponder::responseStarted,
                     &output, &magneto::SpeechOutput::beginResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseChunk,
                     &output, &magneto::SpeechOutput::appendResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseFinished,
                     &output, &magneto::SpeechOutput::finishResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responseFailed,
                     &output, &magneto::SpeechOutput::failResponse);
    QObject::connect(&responder, &magneto::CommandResponder::responsesReset,
                     &output, &magneto::SpeechOutput::reset);
    QSignalSpy played(&output, &magneto::SpeechOutput::playbackActiveChanged);
    QSignalSpy starts(&output, &magneto::SpeechOutput::speechSegmentStarted);
    QSignalSpy errors(&output, &magneto::SpeechOutput::errorOccurred);
    completed(commands, "Hello");
    ASSERT_TRUE(waitFor([&]() { return ollamaServer.requests.size() == 1; }));
    const QByteArray first = R"({"message":{"content":"**Hello there.**\n\n[quiet] I can help with that request. Let me describe the steps you should take to complete it safely and explain each part so that you can follow along without any trouble. "},"done":false})" "\n";
    const QByteArray last = R"({"message":{"content":"Done."},"done":true})";
    ollamaServer.begin(0, first.size() + last.size());
    ollamaServer.send(0, first);
    ASSERT_TRUE(waitFor([&]() {
        return role(commands, 0, magneto::CommandListModel::ResponseRole).contains("Hello there.");
    }));
    EXPECT_TRUE(responder.streaming());
    ASSERT_TRUE(waitFor([&]() { return speechServer.requests.size() == 1; }));
    const auto request = magneto::OllamaClient::JSON::parse(speechServer.requests[0].body.toStdString());
    EXPECT_EQ(request["input"],
              "Hello there. I can help with that request. Let me describe the steps you should take to complete it safely and explain each part so that you can follow along without any trouble.");
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole),
              "**Hello there.**\n\n[quiet] I can help with that request. Let me describe the steps you should take to complete it safely and explain each part so that you can follow along without any trouble. ");
    const QByteArray firstBody = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(24000, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    speechServer.begin(0, firstBody.size(), "text/event-stream");
    speechServer.send(0, firstBody, true);
    ASSERT_TRUE(waitFor([&]() { return !played.isEmpty() || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    EXPECT_TRUE(played[0][0].toBool());
    ollamaServer.send(0, last, true);
    ASSERT_TRUE(waitFor([&]() { return !responder.streaming(); }));
    ASSERT_TRUE(waitFor([&]() { return speechServer.requests.size() == 2 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    EXPECT_EQ(played.size(), 1);
    EXPECT_EQ(starts.size(), 1);
    const auto next = magneto::OllamaClient::JSON::parse(speechServer.requests[1].body.toStdString());
    EXPECT_EQ(next["input"], "Done.");
    const QByteArray body = "data: {\"type\":\"speech.audio.info\",\"sample_rate\":8000,\"channels\":1,\"bits_per_sample\":16}\n\n"
        "data: {\"type\":\"speech.audio.delta\",\"audio\":\"" + QByteArray(1600, '\0').toBase64()
        + "\"}\n\n" "data: {\"type\":\"speech.audio.done\"}\n\n";
    speechServer.begin(1, body.size(), "text/event-stream");
    speechServer.send(1, body, true);
    ASSERT_TRUE(waitFor([&]() { return starts.size() == 2 || !errors.isEmpty(); }));
    ASSERT_TRUE(errors.isEmpty());
    EXPECT_EQ(output.currentText(), "Done.");
    EXPECT_EQ(played.size(), 1);
    ASSERT_TRUE(waitFor([&]() { return !output.active() || !errors.isEmpty(); }));
    EXPECT_TRUE(errors.isEmpty());
    EXPECT_EQ(played.size(), 2);
    EXPECT_EQ(role(commands, 0, magneto::CommandListModel::ResponseRole),
              "**Hello there.**\n\n[quiet] I can help with that request. Let me describe the steps you should take to complete it safely and explain each part so that you can follow along without any trouble. Done.");
    output.reset();
}
